#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GameManager.hpp>
#include <string_view>

namespace reverb::hacks::Creator {
    class $hack(ToolboxButtonBypass) {
        void init() override {
            reverb::ui::MenuTab::find("tab.creator")
                ->addToggle("creator.toolboxbypass")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Toolbox Button Bypass"; }
    };

    REGISTER_HACK(ToolboxButtonBypass)

    class $modify(ToolboxButtonBypassGMHook, GameManager) {
        ADD_HOOKS_DELEGATE("creator.toolboxbypass")

        int getIntGameVariable(const char* key) {
            int val = GameManager::getIntGameVariable(key);
            if (key && std::string_view(key) == "0049") {
                return std::max(val, 12);
            }
            if (key && std::string_view(key) == "0050") {
                return std::max(val, 4);
            }
            return val;
        }
    };
}
