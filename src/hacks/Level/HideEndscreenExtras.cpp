#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/EndLevelLayer.hpp>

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

    REGISTER_HACK(HideEndscreenExtras)

    class $modify(HideEndscreenExtrasHook, EndLevelLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.hideendscreenextras")

        void customSetup() override {
            EndLevelLayer::customSetup();
            if (!m_mainLayer) return;
            if (auto* n = m_mainLayer->getChildByID("noclip-deaths-label"_spr)) n->setVisible(false);
            if (auto* n = m_mainLayer->getChildByID("noclip-stats-menu"_spr)) n->setVisible(false);
        }
    };
}
