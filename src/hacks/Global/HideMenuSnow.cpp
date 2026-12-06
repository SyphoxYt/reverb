#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/MenuLayer.hpp>

namespace reverb::hacks::Global {
    class $hack(HideMenuSnow) {
        void init() override {
            reverb::ui::MenuTab::find("tab.interface")
                ->addToggle("global.hidemenusnow")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Hide Menu Snow"; }
    };

    REGISTER_HACK(HideMenuSnow)

    class $modify(HideMenuSnowHook, MenuLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("global.hidemenusnow")

        bool init() override {
            if (!MenuLayer::init()) return false;
            for (auto* child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(this->getChildren())) {
                if (geode::cast::typeinfo_cast<cocos2d::CCParticleSnow*>(child)) {
                    child->setVisible(false);
                }
            }
            return true;
        }
    };
}
