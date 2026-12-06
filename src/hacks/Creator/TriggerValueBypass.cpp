#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/CCTextInputNode.hpp>
#include <Geode/modify/SetupTriggerPopup.hpp>
#include <charconv>

namespace reverb::hacks::Creator {
    class $hack(TriggerValueBypass) {
        void init() override {
            reverb::ui::MenuTab::find("tab.creator")
                ->addToggle("creator.triggervaluebypass")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Trigger Value Bypass"; }
    };

    REGISTER_HACK(TriggerValueBypass)

    class $modify(TriggerValueBypassHook, SetupTriggerPopup) {
        ADD_HOOKS_DELEGATE("creator.triggervaluebypass")

        void textChanged(CCTextInputNode* node) override {
            SetupTriggerPopup::textChanged(node);
            if (!node) return;
            std::string str = node->getString();
            float parsed = 0.f;
            auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), parsed);
            if (ec == std::errc() && ptr == str.data() + str.size()) {
                this->updateValue(node->getTag(), parsed);
            }
        }
    };
}
