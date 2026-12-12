#include <cmath>
#include <algorithm>
#include <chrono>
#include <numbers>
#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/components/button.hpp>
#include <modules/hack/hack.hpp>

#include "IconKit/Kit.hpp"

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/PlayerObject.hpp>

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

    // Put back the color GD gives the trail: the player's primary color, or the
    // secondary one with GD's own "Switch Wave Trail Color" option.
    static void restoreWaveTrailColor(PlayerObject* player) {
        if (player && player->m_waveTrail)
            player->m_waveTrail->setColor(iconkit::plainWaveColor(player));
    }

    class $hack(CustomWaveTrail) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.player");

            config::setIfEmpty("player.customwavetrail.pulse", true);
            // "No Wave Trail Pulse" replaces the old inverted "Wave Trail
            // Pulse" switch. Carry over anyone who had already turned it off.
            config::setIfEmpty("player.customwavetrail.nopulse",
                !config::get<bool>("player.customwavetrail.pulse", true));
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

            config::addDelegate("player.customwavetrail", [] {
                auto* layer = utils::get<PlayLayer>();
                if (!layer || config::get<bool>("player.customwavetrail", false)) return;
                restoreWaveTrailColor(layer->m_player1);
                restoreWaveTrailColor(layer->m_player2);
            });

            tab->addToggle("player.customwavetrail")->handleKeybinds()->setDescription()
               ->addOptions([](auto options) {
                   options->addToggle("player.customwavetrail.nopulse")->setDescription();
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
               });
        }

        [[nodiscard]] const char* getId() const override { return "Custom Wave Trail"; }
    };

    REGISTER_HACK(CustomWaveTrail)

    static reverb::ui::Color getCustomGlowColor(bool playerTwo) {
        bool const usePlayerTwo = playerTwo && !config::get<"player.customglow.sync", bool>(false);
        std::string const prefix = usePlayerTwo ? "player.customglow.p2" : "player.customglow.p1";
        if (config::get<bool>(prefix + ".rainbow", false)) {
            auto speed = config::get<double>(prefix + ".rainbow.speed", 0.5);
            auto saturation = config::get<double>(prefix + ".rainbow.saturation", 100.0);
            auto value = config::get<double>(prefix + ".rainbow.value", 100.0);
            return utils::getRainbowColor(speed / 10.0, saturation / 100.0, value / 100.0);
        }

        if (config::get<bool>(prefix + ".fade", false)) {
            auto first = config::get<reverb::ui::Color>(prefix + ".fade.color-a", {0.25f, 0.65f, 1.f});
            auto second = config::get<reverb::ui::Color>(prefix + ".fade.color-b", {1.f, 0.35f, 0.7f});
            auto speed = std::clamp(config::get<double>(prefix + ".fade.speed", 0.5), 0.05, 4.0);
            auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            float const mix = static_cast<float>((std::sin(seconds * speed * 2.0 * std::numbers::pi) + 1.0) * 0.5);
            return {
                std::lerp(first.r, second.r, mix),
                std::lerp(first.g, second.g, mix),
                std::lerp(first.b, second.b, mix),
                std::lerp(first.a, second.a, mix)
            };
        }

        if (usePlayerTwo)
            return config::get<reverb::ui::Color>("player.customglow.p2.color", {0.25f, 0.75f, 1.f});
        return config::get<reverb::ui::Color>("player.customglow.p1.color", reverb::ui::Colors::WHITE);
    }

    class $hack(CustomGlow) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.player");
            config::setIfEmpty("player.customglow", false);
            config::setIfEmpty("player.customglow.sync", false);
            config::setIfEmpty("player.customglow.p1.color", config::get<reverb::ui::Color>("player.customwavetrail.color", reverb::ui::Colors::WHITE));
            config::setIfEmpty("player.customglow.p1.fade", false);
            config::setIfEmpty("player.customglow.p1.fade.color-a", config::get<reverb::ui::Color>("player.customwavetrail.fade.color-a", {0.25f, 0.65f, 1.f}));
            config::setIfEmpty("player.customglow.p1.fade.color-b", config::get<reverb::ui::Color>("player.customwavetrail.fade.color-b", {1.f, 0.35f, 0.7f}));
            config::setIfEmpty("player.customglow.p1.fade.speed", config::get<double>("player.customwavetrail.fade.speed", 0.5));
            config::setIfEmpty("player.customglow.p1.rainbow", false);
            config::setIfEmpty("player.customglow.p1.rainbow.speed", config::get<double>("player.customwavetrail.speed", 0.5));
            config::setIfEmpty("player.customglow.p1.rainbow.saturation", config::get<double>("player.customwavetrail.saturation", 100.0));
            config::setIfEmpty("player.customglow.p1.rainbow.value", config::get<double>("player.customwavetrail.value", 100.0));
            config::setIfEmpty("player.customglow.p2.color", config::get<reverb::ui::Color>("player.customwavetrail.p2.color", {0.25f, 0.75f, 1.f, 1.f}));
            config::setIfEmpty("player.customglow.p2.fade", false);
            config::setIfEmpty("player.customglow.p2.fade.color-a", config::get<reverb::ui::Color>("player.customwavetrail.fade.color-a", {0.25f, 0.65f, 1.f}));
            config::setIfEmpty("player.customglow.p2.fade.color-b", config::get<reverb::ui::Color>("player.customwavetrail.fade.color-b", {1.f, 0.35f, 0.7f}));
            config::setIfEmpty("player.customglow.p2.fade.speed", config::get<double>("player.customwavetrail.fade.speed", 0.5));
            config::setIfEmpty("player.customglow.p2.rainbow", false);
            config::setIfEmpty("player.customglow.p2.rainbow.speed", config::get<double>("player.customwavetrail.p2.speed", 0.5));
            config::setIfEmpty("player.customglow.p2.rainbow.saturation", config::get<double>("player.customwavetrail.p2.saturation", 100.0));
            config::setIfEmpty("player.customglow.p2.rainbow.value", config::get<double>("player.customwavetrail.p2.value", 100.0));

            tab->addToggle("player.customglow")->handleKeybinds()->setDescription()
                ->addOptions([](auto options) {
                    options->addToggle("player.customglow.sync")->setDescription();
                    options->addButton("player.customglow.p1.settings")->addOptions([](auto playerOne) {
                        playerOne->addToggle("player.customglow.p1.rainbow")->addOptions([](auto rainbow) {
                            rainbow->addInputFloat("player.customglow.p1.rainbow.speed", 0.05f, 4.f, "%.2f");
                            rainbow->addInputFloat("player.customglow.p1.rainbow.saturation", 0.f, 100.f, "%.0f%%");
                            rainbow->addInputFloat("player.customglow.p1.rainbow.value", 0.f, 100.f, "%.0f%%");
                        });
                        playerOne->addToggle("player.customglow.p1.fade")->addOptions([](auto fade) {
                            fade->addColorComponent("player.customglow.p1.fade.color-a");
                            fade->addColorComponent("player.customglow.p1.fade.color-b");
                            fade->addInputFloat("player.customglow.p1.fade.speed", 0.05f, 4.f, "%.2f Hz");
                        });
                        playerOne->addColorComponent("player.customglow.p1.color");
                    });
                    options->addButton("player.customglow.p2.settings")->addOptions([](auto playerTwo) {
                        playerTwo->addToggle("player.customglow.p2.rainbow")->addOptions([](auto rainbow) {
                            rainbow->addInputFloat("player.customglow.p2.rainbow.speed", 0.05f, 4.f, "%.2f");
                            rainbow->addInputFloat("player.customglow.p2.rainbow.saturation", 0.f, 100.f, "%.0f%%");
                            rainbow->addInputFloat("player.customglow.p2.rainbow.value", 0.f, 100.f, "%.0f%%");
                        });
                        playerTwo->addToggle("player.customglow.p2.fade")->addOptions([](auto fade) {
                            fade->addColorComponent("player.customglow.p2.fade.color-a");
                            fade->addColorComponent("player.customglow.p2.fade.color-b");
                            fade->addInputFloat("player.customglow.p2.fade.speed", 0.05f, 4.f, "%.2f Hz");
                        });
                        playerTwo->addColorComponent("player.customglow.p2.color");
                    });
                });
        }

        [[nodiscard]] const char* getId() const override { return "Custom Glow"; }
    };

    REGISTER_HACK(CustomGlow)

    class $modify(WaveTrailSizePLHook, PlayLayer) {
        ENABLE_SAFE_HOOKS_ALL()

        void update(float dt) override {
            PlayLayer::update(dt);
            auto* playerOneTrail = m_player1 ? m_player1->m_waveTrail : nullptr;
            auto* playerTwoTrail = m_player2 ? m_player2->m_waveTrail : nullptr;
            if (s_currentStreak != playerOneTrail) s_currentStreak = playerOneTrail;
            if (s_currentStreak2 != playerTwoTrail) s_currentStreak2 = playerTwoTrail;
        }

        void resetLevel() override {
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
            // The PlayLayer hook tracks both nodes for Custom Glow. This local
            // check also handles the first frame when only Wave Trail is on.
            if (s_currentStreak == nullptr || s_currentStreak2 == nullptr) {
                if (auto PL = utils::get<PlayLayer>()) {
                    if (PL->m_player1 && s_currentStreak == nullptr && this == PL->m_player1->m_waveTrail)
                        s_currentStreak = this;
                    if (PL->m_player2 && s_currentStreak2 == nullptr && this == PL->m_player2->m_waveTrail)
                        s_currentStreak2 = this;
                }
            }
            if (!config::get<"player.customwavetrail", bool>(false)) {
                HardStreak::updateStroke(dt);
                return;
            }

            bool const isPlayerTwo = this == s_currentStreak2;
            bool const separateDualColor = isPlayerTwo &&
                config::get<"player.customwavetrail.dual-color", bool>(false);
            if (auto const color = iconkit::waveTrailColor(this)) {
                // Picked in the pause-screen icon kit, which is the more
                // specific choice. Size and pulse below still apply.
                this->setColor(*color);
            } else if (separateDualColor && config::get<"player.customwavetrail.p2.rainbow", bool>(false)) {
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
            } else if (auto* layer = utils::get<PlayLayer>()) {
                // GD only colors the trail when the icon colors change, so the
                // last custom color would stay on it.
                for (auto* player : {layer->m_player1, layer->m_player2})
                    if (player && player->m_waveTrail == this) restoreWaveTrailColor(player);
            }

            // With No Wave Trail Pulse the width ignores the music completely.
            // It overrides the audio value before GD builds the stroke, so it
            // also holds for Legacy Wave Trail and for Level > No Pulse, which
            // would otherwise shrink the trail to the orb size.
            auto const pulse = !config::get<"player.customwavetrail.nopulse", bool>(false);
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

            HardStreak::updateStroke(dt);
        }
    };

    class $modify(CustomGlowPlayerHook, PlayerObject) {
        ENABLE_SAFE_HOOKS_ALL()

        struct Fields {
            bool savedOriginal = false;
            bool customGlowApplied = false;
            bool originalHasGlow = false;
            bool originalHasCustomGlowColor = false;
            cocos2d::ccColor3B originalGlowColor{};
            cocos2d::ccColor3B lastGlowColor{};
            float elapsedSinceGlowRefresh = 0.f;
        };

        void update(float dt) override {
            PlayerObject::update(dt);

            auto& state = *m_fields.self();
            auto* playLayer = PlayLayer::get();
            bool const isPlayerOne = playLayer && playLayer->m_player1 == this;
            bool const isPlayerTwo = playLayer && playLayer->m_player2 == this;
            bool const shouldApply = config::get<bool>("player.customglow", false) && (isPlayerOne || isPlayerTwo);

            if (!shouldApply) {
                if (state.customGlowApplied) {
                    m_hasGlow = state.originalHasGlow;
                    m_hasCustomGlowColor = state.originalHasCustomGlowColor;
                    m_glowColor = state.originalGlowColor;
                    setGlowColor(state.originalGlowColor);
                    updatePlayerGlow();
                    state.customGlowApplied = false;
                    state.savedOriginal = false;
                }
                return;
            }

            if (!state.savedOriginal) {
                state.originalHasGlow = m_hasGlow;
                state.originalHasCustomGlowColor = m_hasCustomGlowColor;
                state.originalGlowColor = m_glowColor;
                state.savedOriginal = true;
            }

            state.elapsedSinceGlowRefresh += std::clamp(dt, 0.f, 0.1f);
            auto const color = getCustomGlowColor(isPlayerTwo).toCCColor3B();
            bool const colorChanged = !state.customGlowApplied ||
                state.lastGlowColor.r != color.r ||
                state.lastGlowColor.g != color.g ||
                state.lastGlowColor.b != color.b;
            bool const glowWasDisabled = !m_hasGlow || !m_hasCustomGlowColor;
            m_hasGlow = true;
            m_hasCustomGlowColor = true;
            m_glowColor = color;

            if (!state.customGlowApplied || glowWasDisabled) {
                setGlowColor(color);
                updatePlayerGlow();
            } else if (colorChanged && state.elapsedSinceGlowRefresh >= (1.f / 30.f)) {
                setGlowColor(color);
                updateGlowColor();
                state.lastGlowColor = color;
                state.elapsedSinceGlowRefresh = 0.f;
            }

            if (!state.customGlowApplied || glowWasDisabled) {
                state.lastGlowColor = color;
                state.elapsedSinceGlowRefresh = 0.f;
            }
            state.customGlowApplied = true;
        }
    };
}
