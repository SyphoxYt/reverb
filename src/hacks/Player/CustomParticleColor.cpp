#include <array>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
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

            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.customparticlecolor")
                ->handleKeybinds()
                ->setDescription()
                ->addOptions([](auto options) {
                    options->addToggle("player.customparticlecolor.rainbow")
                        ->addOptions([](auto rainbow) {
                            rainbow->addInputFloat("player.customparticlecolor.speed", 0.f, FLT_MAX, "%.2f");
                        });
                    options->addColorComponent("player.customparticlecolor.color");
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
        };

        void update(float dt) override {
            PlayerObject::update(dt);

            auto fields = m_fields.self();
            std::array<cocos2d::CCParticleSystemQuad*, 4> const current = {
                m_trailingParticles,
                m_dashParticles,
                m_swingBurstParticles1,
                m_swingBurstParticles2,
            };
            bool const enabled = config::get<bool>("player.customparticlecolor", false);
            bool const rainbow = config::get<bool>("player.customparticlecolor.rainbow", false);
            auto const customColor = config::get<reverb::ui::Color>(
                "player.customparticlecolor.color", {1.f, 0.45f, 0.72f, 1.f});
            bool rainbowFrame = false;
            auto chosen = customColor;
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
                    if (changed && (!rainbow || rainbowFrame || !state.hasAppliedColor)) {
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
