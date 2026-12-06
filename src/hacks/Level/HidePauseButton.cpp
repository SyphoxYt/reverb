#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/modify/UILayer.hpp>

namespace reverb::hacks::Level {
    class $hack(HidePauseButton) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.hidepausebtn")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Hide Pause Button"; }
    };

    REGISTER_HACK(HidePauseButton)

    class $modify(HidePauseButtonHook, UILayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.hidepausebtn")

        bool init(GJBaseGameLayer* layer) {
            if (!UILayer::init(layer)) return false;
            if (m_pauseBtn) m_pauseBtn->setVisible(false);
            return true;
        }
    };
}
