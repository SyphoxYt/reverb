#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/HardStreak.hpp>

namespace reverb::hacks::Player {
    class $hack(NoWavePulse) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.nowavepulse")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Wave Pulse"; }
    };

    REGISTER_HACK(NoWavePulse)

    class $hack(NoWaveTrail) {
        void init() override {
            config::setIfEmpty("player.nowavetrail", false);
            reverb::ui::MenuTab::find("tab.player")->addToggle("player.nowavetrail")
                ->handleKeybinds()->setDescription();
        }
        [[nodiscard]] const char* getId() const override { return "No Wave Trail"; }
    };
    REGISTER_HACK(NoWaveTrail)

    class $hack(LegacyWaveTrail) {
        void init() override {
            config::setIfEmpty("player.legacywavetrail", false);
            // Keep the legacy trail options together in the Level tab; the
            // rendering hook still targets the player's HardStreak.
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.legacywavetrail")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Legacy Wave Trail"; }
    };
    REGISTER_HACK(LegacyWaveTrail)

    class $hack(TrailCutting) {
        void init() override {
            config::setIfEmpty("player.trailcutting", false);
            reverb::ui::MenuTab::find("tab.player")->addToggle("player.trailcutting")
                ->handleKeybinds()->setDescription();
        }
        [[nodiscard]] const char* getId() const override { return "Trail Cutting"; }
    };
    REGISTER_HACK(TrailCutting)

    class $modify(NoWavePulseHook, HardStreak) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.nowavepulse")

        void updateStroke(float dt) {
            m_pulseSize = 1.0f;
            HardStreak::updateStroke(dt);
        }
    };

    class $modify(NoWaveTrailHook, HardStreak) {
        ENABLE_SAFE_HOOKS_ALL()
        struct Fields { bool originalVisible = true; bool hiddenByFeature = false; };

        void updateStroke(float dt) {
            HardStreak::updateStroke(dt);
            auto fields = m_fields.self();
            // No Wave Trail hides the HardStreak overlay. Legacy Wave Trail has
            // its own draw hook and must remain visible for its custom geometry.
            auto enabled = config::get<bool>("player.nowavetrail", false);
            if (enabled && !fields->hiddenByFeature) {
                fields->originalVisible = isVisible();
                fields->hiddenByFeature = true;
            } else if (!enabled && fields->hiddenByFeature) {
                fields->hiddenByFeature = false;
                setVisible(fields->originalVisible);
            }
            if (enabled) setVisible(false);
        }
    };

    class $modify(TrailCuttingHook, HardStreak) {
        ADD_HOOKS_DELEGATE("player.trailcutting")
        struct Fields { bool hasPolarity = false; bool lastFlipped = false; };

        void updateStroke(float dt) {
            HardStreak::updateStroke(dt);
            auto* layer = utils::get<PlayLayer>();
            if (!layer || !config::get<bool>("player.trailcutting", false)) return;
            bool isPlayerTrail = (layer->m_player1 && layer->m_player1->m_waveTrail == this) ||
                (layer->m_player2 && layer->m_player2->m_waveTrail == this);
            if (!isPlayerTrail) return;

            auto fields = m_fields.self();
            if (!fields->hasPolarity) {
                fields->hasPolarity = true;
                fields->lastFlipped = m_isFlipped;
                return;
            }
            // Legacy trail cutting starts a fresh segment at a gravity change,
            // avoiding the long diagonal join between the two wave directions.
            if (fields->lastFlipped != m_isFlipped) {
                clearBehindXPos(m_currentPoint.x);
                fields->lastFlipped = m_isFlipped;
            }
        }
    };
}
