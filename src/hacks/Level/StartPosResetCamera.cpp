#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/StartPosObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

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

    class $modify(StartPosResetCamGJBGLHook, GJBaseGameLayer) {
        // Not tied to one toggle: StartPos Switcher > Reset Camera uses it too.
        ENABLE_SAFE_HOOKS_ALL()

        void setupLevelStart(LevelSettingsObject* settings) {
            // To reach a StartPos, GD runs every camera trigger before it. This
            // is called after that and before the camera is placed, so the
            // attempt starts with the same clean camera as the level itself.
            // Resetting zoom and offset after the level reset was too late: the
            // camera had been placed, and running camera moves carried on.
            bool const wanted = config::get<bool>("level.startposresetcam", false) ||
                (config::get<bool>("level.startpos_switcher", false) &&
                 config::get<bool>("level.startpos_switcher.reset_camera", false));
            if (wanted && m_startPosObject && settings == m_startPosObject->m_startSettings &&
                static_cast<GJBaseGameLayer*>(utils::get<PlayLayer>()) == this)
                this->resetCamera();
            GJBaseGameLayer::setupLevelStart(settings);
        }
    };
}
