#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Player {
    class $hack(ClassicParticles) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("player.classicparticles")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Classic Particles"; }
    };

    REGISTER_HACK(ClassicParticles)

    class $modify(ClassicParticlesPOHook, PlayerObject) {
        ENABLE_SAFE_HOOKS_ALL()

        struct Fields {
            cocos2d::CCParticleSystemQuad* dash = nullptr;
            cocos2d::CCParticleSystemQuad* swing1 = nullptr;
            cocos2d::CCParticleSystemQuad* swing2 = nullptr;
            cocos2d::CCParticleSystemQuad* trailing = nullptr;
            bool dashVisible = true;
            bool swing1Visible = true;
            bool swing2Visible = true;
            bool trailingVisible = true;
        };

        void update(float dt) override {
            PlayerObject::update(dt);
            bool const classic = config::get<bool>("player.classicparticles", false);
            bool const hideBursts = classic || (config::get<bool>("level.noparticles", false) &&
                config::get<bool>("level.noparticles.noplayerbursts", false));
            auto fields = m_fields.self();
            if (!hideBursts && !fields->dash && !fields->swing1 && !fields->swing2 && !fields->trailing)
                return;

            // 2.2 added short-lived dash/swing burst emitters. Hide only these
            // emitters to restore the older visual style, while preserving
            // their running state so the game can reuse them on later frames.
            auto apply = [hideBursts](auto* current, auto*& cached, bool& originalVisible) {
                if (!current) return;
                if (current != cached) {
                    cached = current;
                    originalVisible = current->isVisible();
                }
                current->setVisible(hideBursts ? false : originalVisible);
            };
            apply(m_dashParticles, fields->dash, fields->dashVisible);
            apply(m_swingBurstParticles1, fields->swing1, fields->swing1Visible);
            apply(m_swingBurstParticles2, fields->swing2, fields->swing2Visible);

            // Version 2.2 moved the player-following mini particles into a
            // separate trailing emitter. Re-enable that emitter for the
            // classic style, without stopping any particle system.
            auto* trailing = m_trailingParticles;
            if (trailing) {
                if (trailing != fields->trailing) {
                    fields->trailing = trailing;
                    fields->trailingVisible = trailing->isVisible();
                }
                trailing->setVisible(classic || fields->trailingVisible);
            }
        }
    };
}
