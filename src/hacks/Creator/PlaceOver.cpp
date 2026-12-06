#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/GameObject.hpp>
#include <Geode/modify/EditorUI.hpp>

namespace reverb::hacks::Creator {
    class $hack(PlaceOver) {
        void init() override {
            reverb::ui::MenuTab::find("tab.creator")
                ->addToggle("creator.placeover")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Place Over"; }
    };

    REGISTER_HACK(PlaceOver)

    class $modify(PlaceOverUIHook, EditorUI) {
        ADD_HOOKS_DELEGATE("creator.placeover")

        GameObject* createObject(int objectID, cocos2d::CCPoint position) {
            auto* obj = EditorUI::createObject(objectID, position);
            if (!obj && m_editorLayer) {
                if (auto* created = m_editorLayer->createObject(objectID, position, false)) {
                    return created;
                }
            }
            return obj;
        }
    };
}
