#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Player {
    class $hack(NoTrailBehindWave) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.notrailbehindwave")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Trail Behind Wave"; }
    };

    REGISTER_HACK(NoTrailBehindWave)

    class $modify(NoTrailBehindWavePOHook, PlayerObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.notrailbehindwave")

        void update(float dt) override {
            PlayerObject::update(dt);
            if (m_isDart && m_regularTrail) {
                m_regularTrail->setVisible(false);
            }
        }
    };
}
