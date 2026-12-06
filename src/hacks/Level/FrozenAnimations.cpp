#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/AnimatedGameObject.hpp>

namespace reverb::hacks::Level {
    class $hack(FrozenAnimations) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.frozenanimations")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Frozen Animations"; }
    };

    REGISTER_HACK(FrozenAnimations)

    class $modify(FrozenAnimationsHook, AnimatedGameObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.frozenanimations")

        void updateSyncedAnimation(float totalTime, int frameIndex) {}
    };
}
