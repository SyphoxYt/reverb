#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/EditorPauseLayer.hpp>

namespace reverb::hacks::Creator {
    class $hack(AccurateSave) {
        void init() override {
            reverb::ui::MenuTab::find("tab.creator")
                ->addToggle("creator.accuratesave")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Accurate Save"; }
    };

    REGISTER_HACK(AccurateSave)

    class $modify(AccurateSaveEPLHook, EditorPauseLayer) {
        ADD_HOOKS_DELEGATE("creator.accuratesave")

        void saveLevel() {
            EditorPauseLayer::saveLevel();
        }
    };
}
