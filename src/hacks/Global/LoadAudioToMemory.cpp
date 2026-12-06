#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/FMODAudioEngine.hpp>

namespace reverb::hacks::Global {
    class $hack(LoadAudioToMemory) {
        void init() override {
            reverb::ui::MenuTab::find("tab.global")->addToggle("global.loadaudiotomemory")
                ->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Load Audio to Memory"; }
    };

    REGISTER_HACK(LoadAudioToMemory)

    class $modify(LoadAudioToMemoryHook, FMODAudioEngine) {
        ENABLE_SAFE_HOOKS_ALL()

        void loadMusic(gd::string path, float speed, float unknown, float volume, bool shouldLoop,
            int musicID, int channelID, bool dontReset) {
            if (config::get<bool>("global.loadaudiotomemory", false) && !path.empty()) {
                // Keep the decoded sound associated with this channel available
                // in memory so playback and subsequent seeks do not have to
                // reopen and stream the asset from disk.
                (void)FMODAudioEngine::preloadMusic(path, true, musicID);
            }
            FMODAudioEngine::loadMusic(path, speed, unknown, volume, shouldLoop, musicID, channelID, dontReset);
        }
    };
}
