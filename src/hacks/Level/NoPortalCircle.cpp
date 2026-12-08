#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

namespace reverb::hacks::Level {
    class $hack(NoPortalCircle) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.noportalcircle")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Portal Circle"; }
    };

    REGISTER_HACK(NoPortalCircle)

    class $modify(NoPortalCirclePlayerHook, PlayerObject) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.noportalcircle")

        void spawnPortalCircle(cocos2d::ccColor3B color, float radius) {
            if (config::get<bool>("level.noportalcircle", false)) return;
            PlayerObject::spawnPortalCircle(color, radius);
        }
    };

    class $modify(NoPortalCirclePadHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.noportalcircle")

        void bumpPlayer(PlayerObject* player, EffectGameObject* object) {
            if (!object) {
                GJBaseGameLayer::bumpPlayer(player, object);
                return;
            }

            // Pad IDs use the same no-effects flag Geometry Dash checks before
            // spawning activation visuals; only the VFX flag is temporary.
            auto const id = object->m_objectID;
            bool const isPad = id == 35 || id == 36 || id == 67 || id == 84 || id == 1408;
            if (!isPad || !config::get<bool>("level.noportalcircle", false)) {
                GJBaseGameLayer::bumpPlayer(player, object);
                return;
            }

            auto const hadNoEffects = object->m_hasNoEffects;
            object->m_hasNoEffects = true;
            GJBaseGameLayer::bumpPlayer(player, object);
            object->m_hasNoEffects = hadNoEffects;
        }
    };
}
