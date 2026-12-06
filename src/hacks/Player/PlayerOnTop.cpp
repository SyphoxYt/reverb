#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

namespace reverb::hacks::Player {
    class $hack(PlayerOnTop) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.ontop")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Player on Top"; }
    };

    REGISTER_HACK(PlayerOnTop)

    class $modify(PlayerOnTopGJBGLHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.ontop")

        void update(float dt) override {
            GJBaseGameLayer::update(dt);
            if (m_player1) m_player1->setZOrder(1000);
            if (m_player2) m_player2->setZOrder(999);
        }
    };
}
