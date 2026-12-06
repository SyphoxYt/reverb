#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(NoShake) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.noshake")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Shake"; }
    };

    REGISTER_HACK(NoShake)

    class $modify(NoShakeGJBGLHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.noshake")

        void shakeCamera(float duration, float strength, float interval) {}
    };
}
