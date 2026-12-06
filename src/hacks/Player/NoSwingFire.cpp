#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Player {
    class $hack(NoSwingFire) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.noswingfire")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Swing Fire"; }
    };

    REGISTER_HACK(NoSwingFire)

    class $modify(NoSwingFirePOHook, PlayerObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.noswingfire")

        void update(float dt) override {
            PlayerObject::update(dt);
            if (m_swingBurstParticles1) m_swingBurstParticles1->setVisible(false);
            if (m_swingBurstParticles2) m_swingBurstParticles2->setVisible(false);
        }
    };
}
