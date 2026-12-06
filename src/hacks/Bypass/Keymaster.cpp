#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/LevelPage.hpp>

namespace reverb::hacks::Bypass {
    class $hack(Keymaster) {
        void init() override {
            reverb::ui::MenuTab::find("tab.bypass")
                ->addToggle("bypass.keymaster")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Keymaster"; }
    };

    REGISTER_HACK(Keymaster)

    static bool s_inSecretDoor = false;

    class $modify(KeymasterLPHook, LevelPage) {
        ADD_HOOKS_DELEGATE("bypass.keymaster")

        void onSecretDoor(cocos2d::CCObject* sender) {
            s_inSecretDoor = true;
            LevelPage::onSecretDoor(sender);
            s_inSecretDoor = false;
        }
    };

    class $modify(KeymasterGMHook, GameManager) {
        ADD_HOOKS_DELEGATE("bypass.keymaster")

        bool getUGV(const char* key) {
            if (s_inSecretDoor && key && (std::string_view(key) == "8" || std::string_view(key) == "7")) {
                return true;
            }
            return GameManager::getUGV(key);
        }
    };
}
