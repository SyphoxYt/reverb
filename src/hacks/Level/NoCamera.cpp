#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(NoCamera) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.nocamera")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Camera"; }
    };

    REGISTER_HACK(NoCamera)

    class $modify(NoCameraGJBGLHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.nocamera")

        void updateCamera(float dt) {
            m_gameState.m_cameraOffset = cocos2d::CCPoint{0.f, 0.f};
            m_gameState.m_cameraZoom = 1.f;
            GJBaseGameLayer::updateCamera(dt);
        }
    };
}
