#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

namespace reverb::hacks::Level {
    class $hack(HideEndscreenExtras) {
        void init() override {
            reverb::ui::MenuTab::find("tab.interface")
                ->addToggle("level.hideendscreenextras")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Hide Endscreen Extras"; }
    };

    // Noclip.cpp reads the setting when it builds its end screen lines.
    REGISTER_HACK(HideEndscreenExtras)
}
