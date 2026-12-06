#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/modify/PlayLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(ShowTotalAttempts) {
        void init() override {
            reverb::ui::MenuTab::find("tab.labels")
                ->addToggle("level.showtotalattempts")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Show Total Attempts"; }
    };

    REGISTER_HACK(ShowTotalAttempts)

    class $modify(ShowTotalAttemptsPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.showtotalattempts")

        void updateAttempts() {
            PlayLayer::updateAttempts();
            if (m_attemptLabel && m_level) {
                m_attemptLabel->setString(fmt::format("Attempt {}", m_level->m_attempts.value()).c_str());
            }
        }
    };
}
