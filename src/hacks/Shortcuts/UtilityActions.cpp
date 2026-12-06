#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/button.hpp>
#include <modules/hack/hack.hpp>
#include <utils.hpp>

#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>

namespace reverb::hacks::Shortcuts {
    class $hack(UtilityActions) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.shortcuts");
            tab->addButton("shortcuts.crashgame")->callback([] {
                std::abort();
            })->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Utility Actions"; }
    };

    REGISTER_HACK(UtilityActions)
}
