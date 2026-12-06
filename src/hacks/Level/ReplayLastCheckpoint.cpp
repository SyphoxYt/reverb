#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(ReplayLastCheckpoint) {
        void init() override {
            reverb::ui::MenuTab::find("tab.level")
                ->addToggle("level.replaylastcheckpoint")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Replay Last Checkpoint"; }
    };

    REGISTER_HACK(ReplayLastCheckpoint)

    class $modify(ReplayLastCheckpointPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.replaylastcheckpoint")

        void levelComplete() {
            if (m_isPracticeMode && m_checkpointArray && m_checkpointArray->count() > 0) {
                this->resetLevel();
                return;
            }
            PlayLayer::levelComplete();
        }
    };
}
