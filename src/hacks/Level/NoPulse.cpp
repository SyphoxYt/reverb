#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(NoPulse) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.nopulse")
                ->setDescription()
                ->handleKeybinds();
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
