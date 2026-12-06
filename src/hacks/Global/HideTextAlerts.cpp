#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/TextAlertPopup.hpp>

namespace reverb::hacks::Global {
    class $hack(HideTextAlerts) {
        void init() override {
            config::setIfEmpty("global.hidetextalerts", false);
            reverb::ui::MenuTab::find("tab.global")->addToggle("global.hidetextalerts")
                ->handleKeybinds()->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Hide Text Alerts"; }
    };

    REGISTER_HACK(HideTextAlerts)

    class $modify(HideTextAlertsPopupHook, TextAlertPopup) {
        ADD_HOOKS_DELEGATE("global.hidetextalerts")

        bool init(gd::string text, float delay, float scale, int opacity, gd::string font) {
            if (!TextAlertPopup::init(text, delay, scale, opacity, font)) return false;
            if (config::get<bool>("global.hidetextalerts", false)) setVisible(false);
            return true;
        }
    };
}
