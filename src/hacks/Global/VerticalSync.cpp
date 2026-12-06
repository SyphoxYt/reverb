#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#ifdef GEODE_IS_DESKTOP

namespace reverb::hacks::Global {

    class $hack(VerticalSync) {
        #ifdef GEODE_IS_MACOS
        static void toggleSDLVSync(bool enabled) {
            static auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");
            if (!sdl || !sdl->isLoaded()) return;

            sdl->setSettingValue("disable-vsync", !enabled);
        }

        void lateInit() override {
            auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");
            if (!sdl || !sdl->isLoaded()) return;

            config::setTemp("global.vsync", !sdl->getSettingValue<bool>("disable-vsync"));
            geode::listenForSettingChanges<bool>("disable-vsync", [](bool enabled) {
                config::setTemp("global.vsync", !enabled);
            }, sdl);
        }
        #endif

        void init() override {
            #ifdef GEODE_IS_MACOS
            auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");
            if (!sdl || !sdl->shouldLoad()) return;
            #endif

            auto tab = reverb::ui::MenuTab::find("tab.display");

            tab->addToggle("global.vsync")
               ->handleKeybinds()
               ->setDescription()
               ->callback([](bool v) {
                #ifdef GEODE_IS_WINDOWS
                   utils::get<GameManager>()->setGameVariable(GameVar::VerticalSync, v);
                   if (auto* appDelegate = utils::get<AppDelegate>())
                       appDelegate->toggleVerticalSync(v);
                #else
                   toggleSDLVSync(v);
                #endif
               })
               ->disableSaving();
        }

        [[nodiscard]] const char* getId() const override { return "Vertical Sync"; }
        [[nodiscard]] int32_t getPriority() const override { return -11; }
    };
    REGISTER_HACK(VerticalSync)
}
#endif
