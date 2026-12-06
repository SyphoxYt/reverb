#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/CCTransitionFade.hpp>

namespace reverb::hacks::Global {
    class $hack(NoTransition) {
        void init() override {
            reverb::ui::MenuTab::find("tab.global")
                ->addToggle("global.notransition")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "No Transition"; }
    };

    REGISTER_HACK(NoTransition)

    class $modify(NoTransitionHook, cocos2d::CCTransitionFade) {
        ADD_HOOKS_DELEGATE("global.notransition")

        static cocos2d::CCTransitionFade* create(float duration, cocos2d::CCScene* scene) {
            return cocos2d::CCTransitionFade::create(0.f, scene);
        }

        static cocos2d::CCTransitionFade* create(float duration, cocos2d::CCScene* scene, cocos2d::ccColor3B const& color) {
            return cocos2d::CCTransitionFade::create(0.f, scene, color);
        }
    };
}
