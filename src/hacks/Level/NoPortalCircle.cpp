#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Level {
    class $hack(NoPortalCircle) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.noportalcircle")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Portal Circle"; }
    };

    REGISTER_HACK(NoPortalCircle)

    class $modify(NoPortalCirclePlayerHook, PlayerObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.noportalcircle")

        void spawnPortalCircle(cocos2d::ccColor3B color, float radius) {
            if (config::get<bool>("level.noportalcircle", false)) return;
            PlayerObject::spawnPortalCircle(color, radius);
        }
    };
}
