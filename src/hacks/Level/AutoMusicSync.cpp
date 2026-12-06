#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/input-int.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace reverb::hacks::Level {
    class $hack(AutoMusicSync) {
        void init() override {
            config::setIfEmpty("level.automusicsync.threshold", 200);
            reverb::ui::MenuTab::find("tab.level")
                ->addToggle("level.automusicsync")
                ->setDescription()
                ->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addInputInt("level.automusicsync.threshold", 50, 2000);
                });
        }

        [[nodiscard]] const char* getId() const override { return "Auto Music Sync"; }
    };

    REGISTER_HACK(AutoMusicSync)

    class $modify(AutoMusicSyncPLHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("level.automusicsync")

        struct Fields { float checkTimer = 0.f; };

        void postUpdate(float dt) override {
            PlayLayer::postUpdate(dt);
            auto fields = m_fields.self();
            fields->checkTimer += std::clamp(dt, 0.f, 1.f);
            if (fields->checkTimer < 0.25f) return;
            fields->checkTimer = 0.f;

            if (!m_level || m_hasCompletedLevel || m_levelEndAnimationStarted ||
                !FMODAudioEngine::get()->isMusicPlaying(0)) return;

            // Seeking to the level clock is only reliable for linear, single-song
            // levels. A song trigger changes the active timeline/channel, so leave
            // those levels entirely to Geometry Dash.
            if (!m_gameState.m_songTriggerStateVectors.empty()) return;

            if (!std::isfinite(m_currentTime) || m_currentTime < 0.0) return;
            auto* audio = FMODAudioEngine::get();
            unsigned int const audioTime = audio->getMusicTimeMS(0);
            unsigned int const targetTime = static_cast<unsigned int>(std::min(
                m_currentTime * 1000.0,
                static_cast<double>(std::numeric_limits<unsigned int>::max())
            ));
            int const threshold = std::clamp(config::get<int>("level.automusicsync.threshold", 200), 50, 2000);
            auto const drift = audioTime > targetTime ? audioTime - targetTime : targetTime - audioTime;
            if (drift > static_cast<unsigned int>(threshold))
                audio->setMusicTimeMS(targetTime, true, 0);
        }
    };
}
