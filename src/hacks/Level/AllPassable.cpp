#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/PlayLayer.hpp>

namespace reverb::hacks::Player {
    namespace {
        bool categoryEnabled(GameObject* object) {
            if (!object) return false;
            switch (object->m_objectType) {
                case GameObjectType::Solid:
                    return config::get<bool>("level.allpassable.solids", true);
                case GameObjectType::Hazard:
                case GameObjectType::AnimatedHazard:
                    return config::get<bool>("level.allpassable.hazards", true);
                case GameObjectType::Slope:
                    return config::get<bool>("level.allpassable.slopes", true);
                default:
                    return config::get<bool>("level.allpassable.other", true);
            }
        }

    }

    class $modify(AllPassGOHook, GameObject) {
        struct Fields {
            bool m_isPassable = false;
            bool m_checked = false;
        };
    };

    namespace {
        void refreshPassableObjects(PlayLayer* layer) {
            if (!layer) return;
            for (auto object : geode::cocos::CCArrayExt<AllPassGOHook*>(layer->m_objects)) {
                auto fields = object->m_fields.self();
                if (!fields->m_checked) {
                    fields->m_isPassable = object->m_isPassable;
                    fields->m_checked = true;
                }
                object->m_isPassable = config::get<bool>("level.allpassable", false) && categoryEnabled(object)
                    ? true
                    : fields->m_isPassable;
            }
        }
    }

    class $modify(AllPassPLHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("level.allpassable")

        void setupHasCompleted() {
            PlayLayer::setupHasCompleted();
            for (auto obj : geode::cocos::CCArrayExt<AllPassGOHook*>(m_objects)) {
                auto fields = obj->m_fields.self();
                fields->m_isPassable = obj->m_isPassable;
                fields->m_checked = true;
                obj->m_isPassable = config::get<bool>("level.allpassable", false) && categoryEnabled(obj);
            }
        }
    };

    class $hack(AllPassable) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.level");

            config::setIfEmpty("level.allpassable.solids", true);
            config::setIfEmpty("level.allpassable.hazards", true);
            config::setIfEmpty("level.allpassable.slopes", true);
            config::setIfEmpty("level.allpassable.other", true);

            tab->addToggle("level.allpassable")
               ->setDescription()
               ->handleKeybinds()
               ->callback([](bool) { refreshPassableObjects(utils::get<PlayLayer>()); })
               ->addOptions([](auto options) {
                   options->addToggle("level.allpassable.solids")->setDescription()
                       ->callback([](bool) { refreshPassableObjects(utils::get<PlayLayer>()); });
                   options->addToggle("level.allpassable.hazards")->setDescription()
                       ->callback([](bool) { refreshPassableObjects(utils::get<PlayLayer>()); });
                   options->addToggle("level.allpassable.slopes")->setDescription()
                       ->callback([](bool) { refreshPassableObjects(utils::get<PlayLayer>()); });
                   options->addToggle("level.allpassable.other")->setDescription()
                       ->callback([](bool) { refreshPassableObjects(utils::get<PlayLayer>()); });
               });
        }

        [[nodiscard]] bool isCheating() const override { return config::get<"level.allpassable", bool>(); }
        [[nodiscard]] const char* getId() const override { return "All Passable"; }
    };

    REGISTER_HACK(AllPassable)
}
