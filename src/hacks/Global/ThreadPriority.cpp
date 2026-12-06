#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#ifdef GEODE_IS_WINDOWS
#include <windows.h>
#endif

namespace reverb::hacks::Global {
    static void applyPriority(bool high) {
        #ifdef GEODE_IS_WINDOWS
        SetPriorityClass(GetCurrentProcess(), high ? HIGH_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
        #endif
    }

    class $hack(ThreadPriority) {
        void init() override {
            reverb::ui::MenuTab::find("tab.global")
                ->addToggle("global.threadpriority")
                ->callback([](bool val) { applyPriority(val); })
                ->handleKeybinds()
                ->setDescription();
        }

        void lateInit() override {
            if (config::get<bool>("global.threadpriority", false)) {
                applyPriority(true);
            }
        }

        [[nodiscard]] const char* getId() const override { return "Thread Priority"; }
    };

    REGISTER_HACK(ThreadPriority)
}
