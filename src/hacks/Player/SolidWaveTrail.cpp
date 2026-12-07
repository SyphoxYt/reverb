#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Player {
    class $modify(SolidWaveTrailPOHook, PlayerObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.solidwavetrail")

        struct Fields {
            std::optional<bool> m_wasSolidOriginally = std::nullopt;
            HardStreak* m_trail = nullptr;
        };

        void toggle(bool enable) {
            auto* fields = m_fields.self();
            if (!m_waveTrail) return;
            if (fields->m_trail != m_waveTrail) {
                fields->m_trail = m_waveTrail;
                fields->m_wasSolidOriginally.reset();
            }
            if (!fields->m_wasSolidOriginally.has_value()) {
                fields->m_wasSolidOriginally = m_waveTrail->m_isSolid;
            }

            m_waveTrail->m_isSolid = enable || *fields->m_wasSolidOriginally;
            m_waveTrail->setBlendFunc(
                enable ? cocos2d::ccBlendFunc{GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA}
                       : cocos2d::ccBlendFunc{GL_SRC_ALPHA, GL_ONE}
            );
        }

        void setupStreak() {
            PlayerObject::setupStreak();
            this->toggle(config::get<bool>("player.solidwavetrail", false));
        }

        void updateStreakBlend(bool blend) {
            PlayerObject::updateStreakBlend(blend);
            this->toggle(config::get<bool>("player.solidwavetrail", false));
        }

        void update(float dt) override {
            PlayerObject::update(dt);
            // Some game-mode transitions recreate or restyle HardStreak while
            // the level is running; enforce the selected appearance on the
            // active trail instead of waiting for a death reset.
            this->toggle(config::get<bool>("player.solidwavetrail", false));
        }
    };

    class $hack(SolidWaveTrail) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.player");
            tab->addToggle("player.solidwavetrail")->setDescription()->handleKeybinds();
            config::addDelegate("player.solidwavetrail", []() {
                auto enabled = config::get<"player.solidwavetrail", bool>(false);
                if (auto* gjbgl = utils::get<GJBaseGameLayer>()) {
                    if (gjbgl->m_player1)
                        static_cast<SolidWaveTrailPOHook*>(gjbgl->m_player1)->toggle(enabled);
                    if (gjbgl->m_player2)
                        static_cast<SolidWaveTrailPOHook*>(gjbgl->m_player2)->toggle(enabled);
                } else if (auto* ml = utils::get<MenuLayer>()) {
                    using namespace geode::prelude;
                    for (auto node : CCArrayExt<CCNode*>(ml->m_menuGameLayer->getChildren())) {
                        if (auto player = typeinfo_cast<PlayerObject*>(node)) {
                            static_cast<SolidWaveTrailPOHook*>(player)->toggle(enabled);
                        }
                    }
                }
            });
        }

        [[nodiscard]] const char* getId() const override { return "Solid Wave Trail"; }
    };

    REGISTER_HACK(SolidWaveTrail)
}
