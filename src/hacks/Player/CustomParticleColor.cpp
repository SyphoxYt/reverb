#include <array>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <numbers>
#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/hack/hack.hpp>
#include <utils.hpp>

#include <Geode/modify/PlayerObject.hpp>

using namespace geode::prelude;

namespace reverb::hacks::Player {
    class $hack(CustomParticleColor) {
        void init() override {
            config::setIfEmpty("player.customparticlecolor.rainbow", false);
            config::setIfEmpty("player.customparticlecolor.speed", 0.5f);
            config::setIfEmpty("player.customparticlecolor.color", reverb::ui::Color{1.f, 0.45f, 0.72f, 1.f});
            config::setIfEmpty("player.customparticlecolor.mode", config::get<bool>("player.customparticlecolor.rainbow", false) ? 2 : 0);
            config::setIfEmpty("player.customparticlecolor.fade.color-a", reverb::ui::Color{0.25f, 0.65f, 1.f, 1.f});
            config::setIfEmpty("player.customparticlecolor.fade.color-b", reverb::ui::Color{1.f, 0.35f, 0.7f, 1.f});
            config::setIfEmpty("player.customparticlecolor.fade.speed", 0.5f);

            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.customparticlecolor")
                ->handleKeybinds()
                ->setDescription()
                ->addOptions([](auto options) {
                    options->addCombo("player.customparticlecolor.mode", {"Solid", "Two-Color Fade", "Rainbow"}, 0)
                        ->callback([](int mode) {
                            config::set("player.customparticlecolor.rainbow", mode == 2);
                        });
                    options->addColorComponent("player.customparticlecolor.color");
                    options->addColorComponent("player.customparticlecolor.fade.color-a");
                    options->addColorComponent("player.customparticlecolor.fade.color-b");
                    options->addInputFloat("player.customparticlecolor.fade.speed", 0.05f, 4.f, "%.2f Hz");
                    options->addInputFloat("player.customparticlecolor.speed", 0.05f, 4.f, "%.2f Hz");
                });
        }

        [[nodiscard]] const char* getId() const override { return "Custom Particle Color"; }
    };

    REGISTER_HACK(CustomParticleColor)

    class $modify(CustomParticleColorPlayerHook, PlayerObject) {
        ENABLE_SAFE_HOOKS_ALL()

        struct Fields {
            struct EmitterColors {
                cocos2d::CCParticleSystemQuad* emitter = nullptr;
                cocos2d::ccColor4F start{};
                cocos2d::ccColor4F end{};
                cocos2d::ccColor4F startVariance{};
                cocos2d::ccColor4F endVariance{};
                cocos2d::ccColor4F appliedColor{};
                bool captured = false;
                bool customized = false;
                bool hasAppliedColor = false;
            };
            std::array<EmitterColors, 4> emitters{};
            float rainbowTimer = 0.f;
            float fadeTimer = 0.f;
        };

        void update(float dt) override {
            PlayerObject::update(dt);

            bool const enabled = config::get<bool>("player.customparticlecolor", false);
            auto fields = m_fields.self();
            if (!enabled) {
                bool anyCustomized = false;
                for (auto const& e : fields->emitters) {
                    if (e.customized) { anyCustomized = true; break; }
                }
                if (!anyCustomized) return;
            }
            std::array<cocos2d::CCParticleSystemQuad*, 4> const current = {
                m_trailingParticles,
                m_dashParticles,
                m_swingBurstParticles1,
                m_swingBurstParticles2,
            };
            int mode = config::get<int>("player.customparticlecolor.mode", config::get<bool>("player.customparticlecolor.rainbow", false) ? 2 : 0);
            mode = std::clamp(mode, 0, 2);
            bool const rainbow = mode == 2;
            auto const customColor = config::get<reverb::ui::Color>(
                "player.customparticlecolor.color", {1.f, 0.45f, 0.72f, 1.f});
            bool rainbowFrame = false;
            bool animatedFrame = false;
            auto chosen = customColor;
            if (enabled && mode == 1) {
                auto const speed = std::clamp(config::get<double>("player.customparticlecolor.fade.speed", 0.5), 0.05, 4.0);
                fields->fadeTimer = std::fmod(fields->fadeTimer + std::clamp(dt, 0.f, 0.1f) * static_cast<float>(speed), 2.f);
                animatedFrame = true;
                float const blend = 0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * fields->fadeTimer);
                auto const a = config::get<reverb::ui::Color>("player.customparticlecolor.fade.color-a", {0.25f, 0.65f, 1.f, 1.f});
                auto const b = config::get<reverb::ui::Color>("player.customparticlecolor.fade.color-b", {1.f, 0.35f, 0.7f, 1.f});
                chosen = reverb::ui::Color{
                    a.r + (b.r - a.r) * blend,
                    a.g + (b.g - a.g) * blend,
                    a.b + (b.b - a.b) * blend,
                    a.a + (b.a - a.a) * blend
                };
            }
            if (enabled && rainbow) {
                fields->rainbowTimer += std::clamp(dt, 0.f, 0.1f);
                rainbowFrame = fields->rainbowTimer >= (1.f / 30.f);
                if (rainbowFrame) {
                    fields->rainbowTimer = std::fmod(fields->rainbowTimer, 1.f / 30.f);
                    chosen = utils::getRainbowColor(
                        config::get<double>("player.customparticlecolor.speed", 0.5) / 10.f, 1.f, 1.f);
                }
            }

            for (size_t i = 0; i < current.size(); ++i) {
                auto& state = fields->emitters[i];
                auto* emitter = current[i];
                if (state.emitter != emitter) {
                    state = {};
                    state.emitter = emitter;
                }
                if (!emitter) continue;

                if (enabled) {
                    if (!state.captured) {
                        state.start = emitter->getStartColor();
                        state.end = emitter->getEndColor();
                        state.startVariance = emitter->getStartColorVar();
                        state.endVariance = emitter->getEndColorVar();
                        state.captured = true;
                    }
                    auto start = static_cast<cocos2d::ccColor4F>(chosen);
                    auto end = start;
                    start.a = state.start.a;
                    end.a = state.end.a;
                    bool const changed = !state.hasAppliedColor ||
                        std::abs(state.appliedColor.r - start.r) > 0.002f ||
                        std::abs(state.appliedColor.g - start.g) > 0.002f ||
                        std::abs(state.appliedColor.b - start.b) > 0.002f;
                    if (changed && (!rainbow || rainbowFrame || !state.hasAppliedColor) &&
                        (mode != 1 || animatedFrame || !state.hasAppliedColor)) {
                        emitter->setStartColor(start);
                        emitter->setEndColor(end);
                        emitter->setStartColorVar({0.f, 0.f, 0.f, state.startVariance.a});
                        emitter->setEndColorVar({0.f, 0.f, 0.f, state.endVariance.a});
                        state.appliedColor = start;
                        state.hasAppliedColor = true;
                        state.customized = true;
                    }
                } else if (state.captured && state.customized) {
                    emitter->setStartColor(state.start);
                    emitter->setEndColor(state.end);
                    emitter->setStartColorVar(state.startVariance);
                    emitter->setEndColorVar(state.endVariance);
                    state.customized = false;
                    state.hasAppliedColor = false;
                }
            }
        }
    };
}
