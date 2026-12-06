#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(ForceIce) {
        void init() override {
            reverb::ui::MenuTab::find("tab.level")
                ->addToggle("level.forceice")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Force Ice"; }
    };

    REGISTER_HACK(ForceIce)

    class $modify(ForceIceGJBGLHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.forceice")

        void update(float dt) override {
            if (m_player1) m_player1->m_isOnIce = true;
            if (m_player2) m_player2->m_isOnIce = true;
            GJBaseGameLayer::update(dt);
        }
    };
}
