#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/modify/RingObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <algorithm>

namespace reverb::hacks::Level {
    class $hack(NoPulse) {
        void init() override {
            config::setIfEmpty("level.nopulse.orb-size", 1.f);
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.nopulse")
                ->setDescription()
                ->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addInputFloat("level.nopulse.orb-size", "level.nopulse.orb-size", 0.25f, 3.f, "%.2fx")
                        ->setDescription();
                });
        }

        void update() override {
            if (!config::get<bool>("level.nopulse", false)) return;
            if (auto* fmod = FMODAudioEngine::sharedEngine()) {
                fmod->m_pulse1 = 1.f;
                fmod->m_pulse2 = 1.f;
                fmod->m_pulse3 = 1.f;
            }
        }

        [[nodiscard]] const char* getId() const override { return "No Pulse"; }
    };

    REGISTER_HACK(NoPulse)

    class $modify(NoPulseOrbSizeHook, RingObject) {
        ADD_HOOKS_DELEGATE("level.nopulse")

        void setScale(float scale) {
            auto const multiplier = std::clamp(
                config::get<double>("level.nopulse.orb-size", 1.0), 0.25, 3.0);
            RingObject::setScale(scale * static_cast<float>(multiplier));
        }
    };

    class $modify(NoPulseGJBGLHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.nopulse")

        void update(float dt) override {
            if (auto* fmod = FMODAudioEngine::sharedEngine()) {
                fmod->m_pulse1 = 1.f;
                fmod->m_pulse2 = 1.f;
                fmod->m_pulse3 = 1.f;
            }
            GJBaseGameLayer::update(dt);
            if (auto* fmod = FMODAudioEngine::sharedEngine()) {
                fmod->m_pulse1 = 1.f;
                fmod->m_pulse2 = 1.f;
                fmod->m_pulse3 = 1.f;
            }
        }

        void updateAudioVisualizer() {
            if (auto* fmod = FMODAudioEngine::sharedEngine()) {
                fmod->m_pulse1 = 1.f;
                fmod->m_pulse2 = 1.f;
                fmod->m_pulse3 = 1.f;
            }
        }
    };
}
