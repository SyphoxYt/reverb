#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/SecretLayer2.hpp>

namespace reverb::hacks::Bypass {
    class $hack(ChallengeLevel) {
        void init() override {
            reverb::ui::MenuTab::find("tab.bypass")
                ->addToggle("bypass.challengelevel")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Challenge Level"; }
    };

    REGISTER_HACK(ChallengeLevel)

    static bool s_inSecretDoor = false;

    class $modify(ChallengeLevelSL2Hook, SecretLayer2) {
        ADD_HOOKS_DELEGATE("bypass.challengelevel")

        void onDoor(cocos2d::CCObject* sender) {
            s_inSecretDoor = true;
            SecretLayer2::onDoor(sender);
            s_inSecretDoor = false;
        }
    };

    class $modify(ChallengeLevelGSMHook, GameStatsManager) {
        ADD_HOOKS_DELEGATE("bypass.challengelevel")

        int getStat(const char* key) {
            int val = GameStatsManager::getStat(key);
            if (s_inSecretDoor && key && std::string_view(key) == "13") {
                return std::max(val, 200);
            }
            return val;
        }
    };
}
