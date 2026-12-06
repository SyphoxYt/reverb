#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/LevelEditorLayer.hpp>

namespace reverb::hacks::Creator {
    class $hack(MultipleEditorTrails) {
        void init() override {
            reverb::ui::MenuTab::find("tab.creator")
                ->addToggle("creator.multipletrails")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Multiple Editor Trails"; }
    };

    REGISTER_HACK(MultipleEditorTrails)

    class $modify(MultipleEditorTrailsLELHook, LevelEditorLayer) {
        ADD_HOOKS_DELEGATE("creator.multipletrails")

        void onStopPlaytest() {
            auto prevTimer = m_trailTimer;
            LevelEditorLayer::onStopPlaytest();
            m_trailTimer = prevTimer;
        }
    };
}
