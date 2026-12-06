#include <cmath>
#include <algorithm>
#include <chrono>
#include <numbers>
#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/CCDrawNode.hpp>

using namespace geode::prelude;

namespace reverb::hacks::Player {

    static cocos2d::CCDrawNode* s_currentStreak = nullptr;
    static cocos2d::CCDrawNode* s_currentStreak2 = nullptr;

    static reverb::ui::Color getWaveTrailFadeColor() {
        auto const first = config::get<"player.customwavetrail.fade.color-a", reverb::ui::Color>(
            reverb::ui::Color{0.25f, 0.65f, 1.f}
        );
        auto const second = config::get<"player.customwavetrail.fade.color-b", reverb::ui::Color>(
            reverb::ui::Color{1.f, 0.35f, 0.7f}
        );
        auto const speed = std::clamp(
            config::get<"player.customwavetrail.fade.speed", double>(0.5), 0.05, 4.0
        );
        auto const seconds = std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count();
        float const mix = static_cast<float>((std::sin(seconds * speed * 2.0 * std::numbers::pi) + 1.0) * 0.5);
        return {
            std::lerp(first.r, second.r, mix),
            std::lerp(first.g, second.g, mix),
            std::lerp(first.b, second.b, mix),
            std::lerp(first.a, second.a, mix)
        };
    }

    class $hack(CustomWaveTrail) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.player");

            config::setIfEmpty("player.customwavetrail.pulse", true);
            config::setIfEmpty("player.customwavetrail.scale", 1.f);
            config::setIfEmpty("player.customwavetrail.speed", 0.5f);
            config::setIfEmpty("player.customwavetrail.saturation", 100.f);
            config::setIfEmpty("player.customwavetrail.value", 100.f);
            config::setIfEmpty("player.customwavetrail.color", reverb::ui::Colors::WHITE);
            config::setIfEmpty("player.customwavetrail.fade.color-a", reverb::ui::Color{0.25f, 0.65f, 1.f});
            config::setIfEmpty("player.customwavetrail.fade.color-b", reverb::ui::Color{1.f, 0.35f, 0.7f});
            config::setIfEmpty("player.customwavetrail.fade.speed", 0.5f);
            config::setIfEmpty("player.customwavetrail.outline.color", reverb::ui::Colors::BLACK);
            config::setIfEmpty("player.customwavetrail.outline.stroke", 2.f);
            config::setIfEmpty("player.customwavetrail.outline.blur", 0);
            config::setIfEmpty("player.customwavetrail.dual-color", false);
            config::setIfEmpty("player.customwavetrail.p2.rainbow", false);
            config::setIfEmpty("player.customwavetrail.p2.speed", 0.5f);
            config::setIfEmpty("player.customwavetrail.p2.saturation", 100.f);
            config::setIfEmpty("player.customwavetrail.p2.value", 100.f);
            config::setIfEmpty("player.customwavetrail.p2.color", reverb::ui::Color{0.25f, 0.75f, 1.f, 1.f});

            tab->addToggle("player.customwavetrail")->handleKeybinds()->setDescription()
               ->addOptions([](auto options) {
                   options->addToggle("player.customwavetrail.pulse");
                   options->addInputFloat("player.customwavetrail.scale", 0.f, 25.f, "%.2f");
                   options->addToggle("player.customwavetrail.rainbow")->addOptions([](auto opt) {
                       opt->addInputFloat("player.customwavetrail.speed", 0.f, FLT_MAX, "%.2f");
                       opt->addInputFloat("player.customwavetrail.saturation", 0.f, 100.f, "%.2f");
                       opt->addInputFloat("player.customwavetrail.value", 0.f, 100.f, "%.2f");
                   });
                   options->addToggle("player.customwavetrail.fade")->addOptions([](auto opt) {
                       opt->addColorComponent("player.customwavetrail.fade.color-a");
                       opt->addColorComponent("player.customwavetrail.fade.color-b");
                       opt->addInputFloat("player.customwavetrail.fade.speed", 0.05f, 4.f, "%.2f Hz");
                   });
                   options->addToggle("player.customwavetrail.customcolor")->addOptions([](auto opt) {
                       opt->addColorComponent("player.customwavetrail.color");
                   });
                   options->addToggle("player.customwavetrail.dual-color")->addOptions([](auto opt) {
                       opt->addToggle("player.customwavetrail.p2.rainbow")->addOptions([](auto rainbow) {
                           rainbow->addInputFloat("player.customwavetrail.p2.speed", 0.f, FLT_MAX, "%.2f");
                           rainbow->addInputFloat("player.customwavetrail.p2.saturation", 0.f, 100.f, "%.2f");
                           rainbow->addInputFloat("player.customwavetrail.p2.value", 0.f, 100.f, "%.2f");
                       });
                       opt->addColorComponent("player.customwavetrail.p2.color");
                   });
                   options->addToggle("player.customwavetrail.outline")->addOptions([](auto opt) {
                       opt->addInputFloat("player.customwavetrail.outline.stroke", 0.f, 10.f, "%.2f");
                       opt->addInputInt("player.customwavetrail.outline.blur", 0, 32);
                       opt->addColorComponent("player.customwavetrail.outline.color");
                   });
               });
        }

        [[nodiscard]] const char* getId() const override { return "Custom Wave Trail"; }
    };

    REGISTER_HACK(CustomWaveTrail)

    class $modify(WaveTrailSizePLHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("player.customwavetrail.outline")
        void resetLevel() {
            s_currentStreak = nullptr;
            s_currentStreak2 = nullptr;
            PlayLayer::resetLevel();
        }
    };

    class $modify(WaveTrailSizeHSHook, HardStreak) {
        ADD_HOOKS_DELEGATE("player.customwavetrail")

        struct Fields {
            float m_unscaledPulseSize = 0.f;
            float m_lastAppliedPulseSize = 0.f;
            bool m_hasAppliedScale = false;
        };

        void updateStroke(float dt) {
            bool const isPlayerTwo = this == s_currentStreak2;
            bool const separateDualColor = isPlayerTwo &&
                config::get<"player.customwavetrail.dual-color", bool>(false);
            if (separateDualColor && config::get<"player.customwavetrail.p2.rainbow", bool>(false)) {
                auto speed = config::get<"player.customwavetrail.p2.speed", double>(0.5f);
                auto saturation = config::get<"player.customwavetrail.p2.saturation", double>(100.f);
                auto value = config::get<"player.customwavetrail.p2.value", double>(100.f);
                this->setColor(utils::getRainbowColor(speed / 10.f, saturation / 100.f, value / 100.f).toCCColor3B());
            } else if (separateDualColor) {
                auto color = config::get<"player.customwavetrail.p2.color", reverb::ui::Color>({0.25f, 0.75f, 1.f, 1.f});
                this->setColor(color.toCCColor3B());
            } else if (config::get<"player.customwavetrail.rainbow", bool>(false)) {
                auto speed = config::get<"player.customwavetrail.speed", double>(0.5f);
                auto saturation = config::get<"player.customwavetrail.saturation", double>(100.f);
                auto value = config::get<"player.customwavetrail.value", double>(100.f);
                this->setColor(utils::getRainbowColor(speed / 10.f, saturation / 100.f, value / 100.f).toCCColor3B());
            } else if (config::get<"player.customwavetrail.fade", bool>(false)) {
                this->setColor(getWaveTrailFadeColor().toCCColor3B());
            } else if (config::get<"player.customwavetrail.customcolor", bool>(false)) {
                auto color = config::get<"player.customwavetrail.color", reverb::ui::Color>(reverb::ui::Colors::WHITE);
                this->setColor(color.toCCColor3B());
            }

            auto const pulse = config::get<"player.customwavetrail.pulse", bool>(true);
            auto const scale = static_cast<float>(std::clamp(
                config::get<"player.customwavetrail.scale", double>(1.f), 0.0, 25.0
            ));

            auto& state = *m_fields.self();
            // HardStreak updates m_pulseSize itself. Remember the pre-scale
            // value so user edits apply on the next stroke without multiplying
            // the already-scaled value again on each frame.
            if (!state.m_hasAppliedScale || m_pulseSize != state.m_lastAppliedPulseSize)
                state.m_unscaledPulseSize = m_pulseSize;

            m_pulseSize = pulse ? state.m_unscaledPulseSize * scale : scale;
            state.m_lastAppliedPulseSize = m_pulseSize;
            state.m_hasAppliedScale = true;

            if (s_currentStreak == nullptr || s_currentStreak2 == nullptr) {
                if (auto PL = utils::get<PlayLayer>()) {
                    if (PL->m_player1 && s_currentStreak == nullptr) {
                        if (this == PL->m_player1->m_waveTrail) {
                            s_currentStreak = this;
                        }
                    }
                    if (PL->m_player2 && s_currentStreak2 == nullptr) {
                        if (this == PL->m_player2->m_waveTrail) {
                            s_currentStreak2 = this;
                        }
                    }
                }
            }

            HardStreak::updateStroke(dt);
        }
    };

    class $modify(WaveTrailStrokeHSHook, cocos2d::CCDrawNode) {
        ADD_HOOKS_DELEGATE("player.customwavetrail.outline")
        bool drawPolygon(cocos2d::CCPoint *verts, unsigned int count, const cocos2d::ccColor4F &fillColor, float borderWidth, const cocos2d::ccColor4F &borderColor, cocos2d::BorderAlignment alignment) {
            if (!verts || count < 4)
                return CCDrawNode::drawPolygon(verts, count, fillColor, borderWidth, borderColor, alignment);
            if ((fillColor.r == 1.F && fillColor.g == 1.F && fillColor.b == 1.F && fillColor.a != 1.F) || ((s_currentStreak != this) && (s_currentStreak2 != this)))
                return CCDrawNode::drawPolygon(verts, count, fillColor, borderWidth, borderColor, alignment);

            auto color = config::get<"player.customwavetrail.outline.color", reverb::ui::Color>(reverb::ui::Colors::BLACK);
            auto width = config::get<"player.customwavetrail.outline.stroke", double>(2.F);

            this->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            this->setZOrder(-1);

            const int glowLayers = config::get<"player.customwavetrail.outline.blur", int>(0);
            if (glowLayers == 0) {
                std::vector<CCPoint> newVerts(count);
                for (unsigned int i = 0; i < count; i++) {
                    newVerts[i] = verts[i];
                }
                float offset = width + (width / count);
                newVerts[0].y -= offset;
                newVerts[3].y -= offset;
                newVerts[1].y += offset;
                newVerts[2].y += offset;
                this->drawSegment(newVerts[0], newVerts[3], width, color);
                this->drawSegment(newVerts[1], newVerts[2], width, color);
                return CCDrawNode::drawPolygon(verts, count, fillColor, borderWidth, borderColor, alignment);
            }
            //width = width / glowLayers;
            for (int i = 0; i < glowLayers; i++) {
                float layerWidth = width * (1.0f + (i * 0.8f));
                float opacity = std::max({0.05f, 0.8f * (float)std::pow(0.7f, i)});
                auto glowColor = color;
                glowColor.a *= opacity;

                std::vector<CCPoint> newVerts(count);
                for (unsigned int j = 0; j < count; j++) {
                    newVerts[j] = verts[j];
                }

                float offset = layerWidth + (layerWidth / count);
                newVerts[0].y -= offset;
                newVerts[3].y -= offset;
                newVerts[1].y += offset;
                newVerts[2].y += offset;

                this->drawSegment(newVerts[0], newVerts[3], layerWidth, glowColor);
                this->drawSegment(newVerts[1], newVerts[2], layerWidth, glowColor);
            }
            return CCDrawNode::drawPolygon(verts, count, fillColor, borderWidth, borderColor, alignment);
        }
    };
}
