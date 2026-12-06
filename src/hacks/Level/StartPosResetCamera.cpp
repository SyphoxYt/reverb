#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(StartPosResetCamera) {
        void init() override {
            reverb::ui::MenuTab::find("tab.level")
                ->addToggle("level.startposresetcam")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "StartPos Reset Camera"; }
    };

    REGISTER_HACK(StartPosResetCamera)

    class $modify(StartPosResetCamPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.startposresetcam")

        void resetLevel() override {
            PlayLayer::resetLevel();
            if (m_isTestMode && m_player1) {
                m_gameState.m_cameraZoom = 1.f;
                m_gameState.m_cameraOffset = cocos2d::CCPoint{0.f, 0.f};
            }
        }
    };
}
