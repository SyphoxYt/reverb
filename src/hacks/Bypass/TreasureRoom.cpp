#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/GameStatsManager.hpp>

namespace reverb::hacks::Bypass {
    class $hack(TreasureRoom) {
        void init() override {
            reverb::ui::MenuTab::find("tab.bypass")
                ->addToggle("bypass.treasureroom")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Treasure Room"; }
    };

    REGISTER_HACK(TreasureRoom)

    static bool s_inTreasureRoom = false;

    class $modify(TreasureRoomCLHook, CreatorLayer) {
        ADD_HOOKS_DELEGATE("bypass.treasureroom")

        void onTreasureRoom(cocos2d::CCObject* sender) {
            s_inTreasureRoom = true;
            CreatorLayer::onTreasureRoom(sender);
            s_inTreasureRoom = false;
        }
    };

    class $modify(TreasureRoomGSMHook, GameStatsManager) {
        ADD_HOOKS_DELEGATE("bypass.treasureroom")

        int getStat(const char* key) {
            int val = GameStatsManager::getStat(key);
            if (s_inTreasureRoom && key && std::string_view(key) == "21") {
                return std::max(val, 5);
            }
            return val;
        }
    };
}
