#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/float-toggle.hpp>
#include <modules/hack/hack.hpp>

#ifdef GEODE_IS_DESKTOP
constexpr float MIN_FPS = 10.f;
constexpr float MAX_FPS = 100000.f;

#ifdef GEODE_IS_WINDOWS
#include <Geode/modify/GameManager.hpp>
#include <immintrin.h>
#endif

namespace reverb::hacks::Global {
    #ifdef GEODE_IS_WINDOWS
    namespace {
        // Frame pacer
        // -----------
        // GD's main loop waits until "now - last >= interval" and then sets
        // "last = now". Whatever a frame overshoots by is simply lost, so the
        // real rate always sits a little under the cap and moves around with
        // the length of each frame.
        //
        // This keeps an absolute schedule instead: frame N is due at
        // start + N * period. A frame that ends late is followed by a slightly
        // shorter wait, so the average lands exactly on the chosen value.
        //
        // The wait sits in CCEGLView::windowShouldClose, which GD calls once
        // per loop right before it reads the clock for the next frame. GD's own
        // interval is shortened so that its check always passes.
        class FramePacer {
        public:
            void beforeFrame() {
                auto* app = cocos2d::CCApplication::sharedApplication();
                if (!app) return;

                if (!config::get<bool>("global.fpsbypass.toggle", false) || app->m_bVerticalSyncEnabled) {
                    this->release(app);
                    return;
                }

                // GD loops here many times while it waits. Only pace once per
                // frame that was really drawn.
                auto const frames = utils::get<cocos2d::CCDirector>()->getTotalFrames();
                if (frames == m_lastFrame) return;
                m_lastFrame = frames;

                this->adoptInterval(app);

                double now = ticks();
                m_next += m_period;
                if (now - m_next > m_period || m_next - now > m_period) {
                    // Lagged past a whole frame, or just started. Begin a new
                    // schedule; rushing out the missed frames would stutter.
                    m_next = now;
                    return;
                }
                while (now < m_next) {
                    _mm_pause();
                    now = ticks();
                }
            }

        private:
            static double ticks() {
                LARGE_INTEGER value;
                QueryPerformanceCounter(&value);
                return static_cast<double>(value.QuadPart);
            }

            static double frequency() {
                static double const s_frequency = [] {
                    LARGE_INTEGER value;
                    QueryPerformanceFrequency(&value);
                    return static_cast<double>(value.QuadPart);
                }();
                return s_frequency;
            }

            void adoptInterval(cocos2d::CCApplication* app) {
                if (m_applied && app->m_nAnimationInterval.QuadPart == m_shortTicks) return;

                // The interval was set by updateRefreshRate, by GD or by another
                // mod. It is stored as a float, so when it is our own cap use
                // the exact number instead of the rounded one.
                double seconds = app->m_fAnimationInterval;
                double const cap = std::clamp(config::get<float>("global.fpsbypass", 60.f), MIN_FPS, MAX_FPS);
                if (!(seconds > 0.0) || std::abs(seconds * cap - 1.0) < 1e-3) seconds = 1.0 / cap;

                m_seconds = seconds;
                m_period = seconds * frequency();
                m_shortTicks = std::max<LONGLONG>(1, static_cast<LONGLONG>(m_period / 4.0));
                // GD works out the frame's delta as elapsed / ticks * seconds,
                // so these two have to describe the same length of time.
                app->m_nAnimationInterval.QuadPart = m_shortTicks;
                app->m_fAnimationInterval = static_cast<float>(static_cast<double>(m_shortTicks) / frequency());
                m_applied = true;
            }

            void release(cocos2d::CCApplication* app) {
                if (!m_applied) return;
                m_applied = false;
                if (app->m_nAnimationInterval.QuadPart == m_shortTicks) app->setAnimationInterval(m_seconds);
            }

            double m_next = 0.0;
            double m_period = 0.0;
            double m_seconds = 1.0 / 60.0;
            LONGLONG m_shortTicks = 0;
            unsigned int m_lastFrame = 0;
            bool m_applied = false;
        };

        bool windowShouldCloseHook(cocos2d::CCEGLView* view) {
            static FramePacer s_pacer;
            s_pacer.beforeFrame();
            return view->windowShouldClose();
        }

        void installFramePacer() {
            // Not in the bindings, so $modify can't reach it, but libcocos2d
            // exports it by name.
            auto* address = reinterpret_cast<void*>(GetProcAddress(
                GetModuleHandleW(L"libcocos2d.dll"), "?windowShouldClose@CCEGLView@cocos2d@@QEAA_NXZ"
            ));
            if (!address) {
                geode::log::warn("FPS pacer: windowShouldClose not found, using GD's own frame limiter");
                return;
            }
            auto hook = geode::Mod::get()->hook(address, &windowShouldCloseHook, "cocos2d::CCEGLView::windowShouldClose");
            if (hook.isErr()) geode::log::warn("FPS pacer: {}", hook.unwrapErr());
        }
    }
    #endif

    class $hack(FPSBypass) {
    public:
        #ifdef GEODE_IS_WINDOWS
        static void updateRefreshRate() {
            auto* gm = utils::get<GameManager>();

            // store settings
            bool fpsBypassEnabled = config::get<bool>("global.fpsbypass.toggle", false);
            auto fpsBypassValue = config::get<float>("global.fpsbypass", gm->m_customFPSTarget);
            float actualFPS = std::clamp(fpsBypassValue, MIN_FPS, MAX_FPS); // sometimes the value can be 0
            gm->setGameVariable(GameVar::UnlockFPS, fpsBypassEnabled);
            gm->m_customFPSTarget = actualFPS;

            // apply settings
            float frameTime = 1.f / (fpsBypassEnabled ? actualFPS : 60.f);
            utils::get<cocos2d::CCDirector>()->setAnimationInterval(frameTime);
        }
        #else
        static void updateRefreshRate() {
            static auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");
            if (!sdl || !sdl->isLoaded()) return;

            bool fpsBypassEnabled = config::get<bool>("global.fpsbypass.toggle", false);
            auto fpsBypassValue = config::get<float>("global.fpsbypass", static_cast<float>(sdl->getSettingValue<int64_t>("framerate-limit")));
            int actualFPS = static_cast<int>(std::clamp(fpsBypassValue, MIN_FPS, MAX_FPS)); // sometimes the value can be 0
            sdl->setSettingValue("uncap-framerate", !fpsBypassEnabled);
            sdl->setSettingValue("framerate-limit", actualFPS);
        }
        #endif

        void init() override {
            #ifdef GEODE_IS_MACOS
            auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");
            if (!sdl || !sdl->shouldLoad()) return;
            #endif

            auto tab = reverb::ui::MenuTab::find("tab.display");
            tab->addFloatToggle("global.fpsbypass", "global.fpsbypass", MIN_FPS, MAX_FPS, "%.0f FPS")
               ->handleKeybinds()
               ->toggleCallback([GEODE_MACOS(sdl)] {
                   if (config::get<bool>("global.fpsbypass.toggle", false)) {
                       config::setTemp("global.vsync", false);
                       #ifdef GEODE_IS_WINDOWS
                       utils::get<GameManager>()->setGameVariable(GameVar::VerticalSync, false);
                       if (auto* appDelegate = utils::get<AppDelegate>())
                           appDelegate->toggleVerticalSync(false);
                       #else
                       if (sdl->isLoaded()) {
                           sdl->setSettingValue("disable-vsync", true);
                       }
                       #endif
                   }
                   updateRefreshRate();
               })
               ->valueCallback([](float) { updateRefreshRate(); });
        }

        void lateInit() override {
            #ifdef GEODE_IS_WINDOWS
            auto* gm = utils::get<GameManager>();
            auto fpsBypassEnabled = gm->getGameVariable(GameVar::UnlockFPS);
            auto fpsBypassValue = gm->m_customFPSTarget;
            if (fpsBypassValue == 0) // rare robtop bug
                fpsBypassValue = 60.f;
            config::set("global.fpsbypass", fpsBypassValue);
            config::set("global.fpsbypass.toggle", fpsBypassEnabled);
            #else
            auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");
            if (!sdl || !sdl->isLoaded()) return;

            auto fpsBypassEnabled = !sdl->getSettingValue<bool>("uncap-framerate");
            auto fpsBypassValue = sdl->getSettingValue<int64_t>("framerate-limit");

            config::set("global.fpsbypass", static_cast<float>(fpsBypassValue));
            config::set("global.fpsbypass.toggle", fpsBypassEnabled);

            geode::listenForSettingChanges<bool>("uncap-framerate", [sdl](bool enabled) {
                config::set("global.fpsbypass.toggle", !enabled);
            }, sdl);
            geode::listenForSettingChanges<int64_t>("framerate-limit", [](int64_t value) {
                config::set("global.fpsbypass", static_cast<float>(value));
            }, sdl);
            #endif

            updateRefreshRate();
            #ifdef GEODE_IS_WINDOWS
            installFramePacer();
            #endif
        }

        [[nodiscard]] const char* getId() const override { return "FPSBypass"; }
        [[nodiscard]] int32_t getPriority() const override { return -15; }
    };

    REGISTER_HACK(FPSBypass)

    #ifdef GEODE_IS_WINDOWS
    class $modify(FPSBypassGMHook, GameManager) {
        void setGameVariable(char const* key, bool value) {
            GameManager::setGameVariable(key, value);
            if (strcmp(key, GameVar::UnlockFPS) == 0 && value) {
                if (this->getGameVariable(GameVar::VerticalSync)) {
                    config::setTemp("global.vsync", false);
                    GameManager::setGameVariable(GameVar::VerticalSync, false);
                    // extra safety if called before AppDelegate is ready
                    geode::queueInMainThread([] {
                        if (auto* appDelegate = utils::get<AppDelegate>())
                            appDelegate->toggleVerticalSync(false);
                    });
                }
            }
        }
    };
    #endif
}
#endif
