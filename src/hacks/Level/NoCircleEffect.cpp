#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Level {
    class $hack(NoCircleEffect) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.nocircleeffect")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Circle Effect"; }
    };

    REGISTER_HACK(NoCircleEffect)

    class $modify(NoCircleEffectPOHook, PlayerObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.nocircleeffect")

        void spawnCircle() {}
    };
}
