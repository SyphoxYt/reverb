#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/components/color.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/MenuGameLayer.hpp>

namespace reverb::hacks::Global {
    class $hack(CustomBackground) {
        void init() override {
            config::setIfEmpty("global.custombackground.color", reverb::ui::Colors::BLACK);
            reverb::ui::MenuTab::find("tab.global")
                ->addToggle("global.custombackground")
                ->setDescription()
                ->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addColorComponent("global.custombackground.color")
                        ->setDescription("Background color used on Geometry Dash menus.");
                });
        }

        [[nodiscard]] const char* getId() const override { return "Custom Background"; }
    };

    REGISTER_HACK(CustomBackground)

    class $modify(CustomBackgroundMenuHook, MenuGameLayer) {
        ENABLE_SAFE_HOOKS_ALL()

        void updateColor(float dt) {
            MenuGameLayer::updateColor(dt);
            if (!config::get<bool>("global.custombackground", false) || !m_backgroundSprite) return;

            auto color = config::get<reverb::ui::Color>("global.custombackground.color", reverb::ui::Colors::BLACK);
            m_backgroundSprite->setColor(color.toCCColor3B());
        }
    };
}
