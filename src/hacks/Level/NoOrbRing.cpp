#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/RingObject.hpp>

namespace reverb::hacks::Level {
    class $hack(NoOrbRing) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.noorbring")
                ->setDescription()
                ->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "No Orb Ring"; }
    };

    REGISTER_HACK(NoOrbRing)

    class $modify(NoOrbRingHook, RingObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.noorbring")

        void spawnCircle() {
            // Suppress orb ring circle effect when enabled.
        }
    };
}
