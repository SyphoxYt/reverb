#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/PlayLayer.hpp>

namespace reverb::hacks::Cosmetic {
    class $hack(PracticeMusic) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.level");

            tab->addToggle("bypass.practicemusic")
                ->handleKeybinds()
                ->setDescription()
                ->callback([](bool v) {
                    utils::get<GameStatsManager>()->toggleEnableItem(UnlockType::GJItem, 17, v);
                });
        }

        [[nodiscard]] const char* getId() const override { return "Practice Music Sync"; }
    };

    class $hack(MusicCustomizer) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.bypass");

            tab->addToggle("bypass.musiccustomizer")
                ->handleKeybinds()
                ->setDescription()
                ->callback([](bool v) {
                    utils::get<GameStatsManager>()->toggleEnableItem(UnlockType::GJItem, 16, v);
                });
        }

        [[nodiscard]] const char* getId() const override { return "Music Customizer"; }
    };

    REGISTER_HACK(PracticeMusic)
    REGISTER_HACK(MusicCustomizer)

    class $modify(PracticeMusicAttemptHook, PlayLayer) {
        void resetLevel() {
            // Geometry Dash caches this flag on PlayLayer. Refresh before the
            // retry rebuilds its music state so in-level changes apply next run.
            toggleMusicInPractice();
            PlayLayer::resetLevel();
        }
    };

    class $modify(MusicCustomizerGSMHook, GameStatsManager) {
        ENABLE_SAFE_HOOKS_ALL()

        bool isItemUnlocked(UnlockType type, int key) {
            if (GameStatsManager::isItemUnlocked(type, key)) return true;

            if (type == UnlockType::GJItem && key == 17)
                return config::get<"bypass.practicemusic", bool>(false);

            if (type == UnlockType::GJItem && key == 16)
                return config::get<"bypass.musiccustomizer", bool>(false);

            return false;
        }
    };
}
