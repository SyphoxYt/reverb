#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Player {
    class $hack(NoDashFire) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.nodashfire")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Dash Fire"; }
    };

    REGISTER_HACK(NoDashFire)

    class $modify(NoDashFirePOHook, PlayerObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.nodashfire")

        void update(float dt) override {
            PlayerObject::update(dt);
            if (m_dashParticles) m_dashParticles->setVisible(false);
        }
    };
}
