#include <life_core_api.hpp>
#include <imgui-cocos.hpp>
#include <imgui.h>

#include <modules/config/config.hpp>
#include <modules/gui/blur/blur.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/components/button.hpp>
#include <modules/gui/components/keybind.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/keybinds/manager.hpp>
#include <modules/life/LifeOverlay.hpp>
#include <modules/life/LifeTracker.hpp>
#include <utils.hpp>

#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <Geode/utils/file.hpp>

#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

#ifdef GEODE_IS_WINDOWS
#include <windows.h>
#include <cwchar>
#endif

namespace {
    static ImTextureID toImTexture(GLuint tex) {
        #if IMGUI_VERSION_NUM >= 19140
        return static_cast<ImTextureID>(tex);
        #else
        return reinterpret_cast<ImTextureID>(static_cast<uintptr_t>(tex));
        #endif
    }

    struct LifeCoreRuntime {
        #ifdef GEODE_IS_WINDOWS
        HMODULE module = nullptr;
        #endif
        FnLifeCoreInit init = nullptr;
        FnLifeCoreShutdown shutdown = nullptr;
        FnLifeCoreSetOpen setOpen = nullptr;
        FnLifeCoreToggle toggle = nullptr;
        FnLifeCoreIsVisible isVisible = nullptr;
        FnLifeCoreNotifyReload notifyReload = nullptr;
        FnLifeCoreTickRender tickAndRender = nullptr;
        FnLifeCoreMouseMove sendMouseMove = nullptr;
        FnLifeCoreMouseButton sendMouseButton = nullptr;
        FnLifeCoreWheel sendWheel = nullptr;
        FnLifeCoreKey sendKey = nullptr;
        FnLifeCoreGetBlur getBlur = nullptr;
        FnLifeCoreIsTextFocused isTextFocused = nullptr;

        bool loaded = false;
        bool initialized = false;
        GLuint glTex = 0;
        int texW = 0;
        int texH = 0;
        bool wasVisible = false;
        float lastMouseX = -1.f;
        float lastMouseY = -1.f;
    };

    LifeCoreRuntime g_core;
    std::mutex g_unpackMutex;
    std::atomic<bool> g_unpackInFlight{false};

    #ifdef GEODE_IS_WINDOWS
    bool hasConflictingQtRuntime(std::filesystem::path const& lifeDir) {
        // Qt libraries have identical DLL names across mods. Windows may reuse
        // an already-loaded module by name, which can mix Qt builds and crash
        // later in QML text/font layout. Refuse that unsafe combination early.
        static constexpr wchar_t const* qtLibraries[] = {
            L"Qt6Core.dll", L"Qt6Gui.dll", L"Qt6Qml.dll", L"Qt6Quick.dll",
            L"Qt6OpenGL.dll", L"Qt6QuickControls2.dll", L"Qt6QuickTemplates2.dll"
        };
        auto expectedDir = std::filesystem::weakly_canonical(lifeDir).wstring();
        for (auto const* name : qtLibraries) {
            auto module = GetModuleHandleW(name);
            if (!module) continue;
            std::wstring loadedPath(32768, L'\0');
            auto length = GetModuleFileNameW(module, loadedPath.data(), static_cast<DWORD>(loadedPath.size()));
            if (!length || length >= loadedPath.size()) continue;
            loadedPath.resize(length);
            auto loadedDir = std::filesystem::path(loadedPath).parent_path().wstring();
            if (_wcsicmp(loadedDir.c_str(), expectedDir.c_str()) != 0) {
                geode::log::error(
                    "Cannot start Reverb Life: {} is already loaded from a different Qt runtime ({})",
                    geode::utils::string::pathToString(std::filesystem::path(name)),
                    geode::utils::string::pathToString(loadedPath)
                );
                return true;
            }
        }
        return false;
    }
    #endif

    std::filesystem::path ensureLifeCoreExtracted() {
        std::lock_guard lock(g_unpackMutex);
        std::error_code ec;
        auto mod = geode::Mod::get();
        auto saveLifeDir = mod->getSaveDir() / "life";
        auto saveDll = saveLifeDir / "ReverbLifeCore.dll";
        auto resZip = mod->getResourcesDir() / "ReverbLife.zip";

        if (std::filesystem::exists(resZip, ec)) {
            auto zipSize = std::filesystem::file_size(resZip, ec);
            auto stampFile = saveLifeDir / ".zip_stamp";
            std::string recordedStamp;
            if (std::filesystem::exists(stampFile, ec)) {
                std::ifstream in(stampFile);
                in >> recordedStamp;
            }
            // Size + version alone missed rebuilds that kept the same version
            // (and, rarely, the same size), so an old Life DLL kept running.
            // The zip's write time changes on every package build.
            auto const zipTime = std::filesystem::last_write_time(resZip, ec).time_since_epoch().count();
            auto const expectedStamp = std::to_string(zipSize) + ":" + mod->getVersion().toVString() +
                ":" + std::to_string(zipTime);
            if (ec || zipSize == 0 || !std::filesystem::exists(saveDll, ec) || recordedStamp != expectedStamp) {
                // This directory only contains the unpacked Qt runtime. Clear it
                // before extraction so an older DLL cannot survive an update.
                std::filesystem::remove_all(saveLifeDir, ec);
                ec.clear();
                std::filesystem::create_directories(saveLifeDir, ec);
                auto res = geode::utils::file::Unzip::intoDir(resZip, saveLifeDir, false);
                if (res) {
                    std::ofstream out(stampFile, std::ios::trunc);
                    out << expectedStamp;
                } else {
                    geode::log::warn("Failed to extract ReverbLife.zip: {}", res.unwrapErr());
                }
            }
        }

        if (std::filesystem::exists(saveDll, ec)) return saveLifeDir;
        auto resLifeDir = mod->getResourcesDir() / "life";
        if (std::filesystem::exists(resLifeDir / "ReverbLifeCore.dll", ec)) return resLifeDir;
        return {};
    }

    bool ensureCoreLoadedAndInitialized() {
        #ifdef GEODE_IS_WINDOWS
        if (g_core.initialized) return true;

        auto lifeDir = ensureLifeCoreExtracted();
        if (lifeDir.empty()) {
                geode::Notification::create("ReverbLifeCore.dll not found", geode::NotificationIcon::Error)->show();
            return false;
        }

        if (hasConflictingQtRuntime(lifeDir)) {
            geode::Notification::create(
                "Reverb Life could not start because another Qt runtime is already loaded. Check the Geode log for the conflicting mod.",
                geode::NotificationIcon::Error
            )->show();
            return false;
        }

        if (!g_core.loaded) {
            SetDllDirectoryW(lifeDir.wstring().c_str());
            auto dllPath = lifeDir / "ReverbLifeCore.dll";
            g_core.module = LoadLibraryW(dllPath.wstring().c_str());
            SetDllDirectoryW(nullptr);
            if (!g_core.module) {
                geode::log::error("LoadLibraryW failed for ReverbLifeCore.dll ({})", GetLastError());
                geode::Notification::create("Failed to load Reverb Life runtime", geode::NotificationIcon::Error)->show();
                return false;
            }

            g_core.init          = reinterpret_cast<FnLifeCoreInit>(GetProcAddress(g_core.module, "life_core_init"));
            g_core.shutdown      = reinterpret_cast<FnLifeCoreShutdown>(GetProcAddress(g_core.module, "life_core_shutdown"));
            g_core.setOpen       = reinterpret_cast<FnLifeCoreSetOpen>(GetProcAddress(g_core.module, "life_core_set_open"));
            g_core.toggle        = reinterpret_cast<FnLifeCoreToggle>(GetProcAddress(g_core.module, "life_core_toggle"));
            g_core.isVisible     = reinterpret_cast<FnLifeCoreIsVisible>(GetProcAddress(g_core.module, "life_core_is_visible"));
            g_core.notifyReload  = reinterpret_cast<FnLifeCoreNotifyReload>(GetProcAddress(g_core.module, "life_core_notify_reload"));
            g_core.tickAndRender = reinterpret_cast<FnLifeCoreTickRender>(GetProcAddress(g_core.module, "life_core_tick_and_render"));
            g_core.sendMouseMove = reinterpret_cast<FnLifeCoreMouseMove>(GetProcAddress(g_core.module, "life_core_send_mouse_move"));
            g_core.sendMouseButton = reinterpret_cast<FnLifeCoreMouseButton>(GetProcAddress(g_core.module, "life_core_send_mouse_button"));
            g_core.sendWheel     = reinterpret_cast<FnLifeCoreWheel>(GetProcAddress(g_core.module, "life_core_send_wheel"));
            g_core.sendKey       = reinterpret_cast<FnLifeCoreKey>(GetProcAddress(g_core.module, "life_core_send_key"));
            g_core.getBlur       = reinterpret_cast<FnLifeCoreGetBlur>(GetProcAddress(g_core.module, "life_core_get_blur_intensity"));
            g_core.isTextFocused = reinterpret_cast<FnLifeCoreIsTextFocused>(GetProcAddress(g_core.module, "life_core_is_text_input_focused"));

            if (!g_core.init || !g_core.tickAndRender || !g_core.toggle || !g_core.isVisible) {
                geode::log::error("ReverbLifeCore.dll missing required exports");
                FreeLibrary(g_core.module);
                g_core.module = nullptr;
                return false;
            }
            g_core.loaded = true;
        }

        auto dataPath = reverb::life::LifeTracker::get().getDataPath();
        int viewportW = 1280;
        int viewportH = 720;
        if (ImGui::GetCurrentContext()) {
            auto const displaySize = ImGui::GetIO().DisplaySize;
            if (displaySize.x > 0.f && displaySize.y > 0.f) {
                viewportW = static_cast<int>(std::lround(displaySize.x));
                viewportH = static_cast<int>(std::lround(displaySize.y));
            }
        }
        auto const version = geode::Mod::get()->getVersion().toVString();
        if (!g_core.init(dataPath.wstring().c_str(), lifeDir.wstring().c_str(), viewportW, viewportH, version.c_str())) {
            geode::log::error("life_core_init() returned false (lifeDir={})", geode::utils::string::pathToString(lifeDir));
            geode::Notification::create("Reverb Life failed to initialize (check logs)", geode::NotificationIcon::Error)->show();
            return false;
        }
        geode::log::info("ReverbLifeCore initialized from {}", geode::utils::string::pathToString(lifeDir));
        g_core.initialized = true;
        return true;
        #else
        return false;
        #endif
    }

    int currentQtModsFromImGui(ImGuiIO const& io) {
        int mods = 0;
        if (io.KeyShift) mods |= 1;
        if (io.KeyCtrl)  mods |= 2;
        if (io.KeyAlt)   mods |= 4;
        return mods;
    }

    void syncLifeVisibilityEffects(bool nowVisible) {
        if (nowVisible && !g_core.wasVisible) {
            reverb::utils::updateCursorState(true);
            ImGuiCocos::get().setVisible(true);
            float blurMult = g_core.getBlur ? g_core.getBlur() : 1.0f;
            reverb::ui::blur::setExternalBlur(true, blurMult);
        } else if (!nowVisible) {
            reverb::ui::blur::setExternalBlur(false);
            bool menuVisible = reverb::ui::Engine::get().isToggled();
            ImGuiCocos::get().setVisible(menuVisible);
            if (!menuVisible) {
                reverb::utils::updateCursorState(false);
            }
        } else if (nowVisible && g_core.getBlur) {
            reverb::ui::blur::setExternalBlur(true, g_core.getBlur());
        }
        g_core.wasVisible = nowVisible;
    }
}

namespace reverb::life {
    bool isTextInputFocused() {
        return g_core.initialized && g_core.isTextFocused && g_core.isTextFocused();
    }

    bool isOverlayVisible() {
        return g_core.initialized && g_core.isVisible && g_core.isVisible();
    }

    void syncOverlayState() {
        if (!g_core.wasVisible) return;
        if (isOverlayVisible()) return;
        // The panel closed on its own. Before this existed the external blur
        // stayed active after closing, re-rendering the whole scene through
        // two blur passes every frame, which is where the lag came from.
        syncLifeVisibilityEffects(false);
    }

    void renderOverlayFrame() {
        if (!g_core.initialized || !g_core.tickAndRender) return;
        auto& io = ImGui::GetIO();
        int vw = static_cast<int>(io.DisplaySize.x);
        int vh = static_cast<int>(io.DisplaySize.y);
        if (vw <= 0 || vh <= 0) return;

        // Forward mouse hover/drag, clicks, wheel, and keyboard/text cleanly into Qt QML
        int buttonsMask = 0;
        if (io.MouseDown[0]) buttonsMask |= 1;
        if (io.MouseDown[1]) buttonsMask |= 2;
        if (io.MouseDown[2]) buttonsMask |= 4;
        int mods = currentQtModsFromImGui(io);

        if (io.MousePos.x >= 0.f && io.MousePos.y >= 0.f) {
            if (g_core.sendMouseMove && (io.MousePos.x != g_core.lastMouseX || io.MousePos.y != g_core.lastMouseY || buttonsMask != 0)) {
                g_core.lastMouseX = io.MousePos.x;
                g_core.lastMouseY = io.MousePos.y;
                g_core.sendMouseMove(io.MousePos.x, io.MousePos.y, buttonsMask, mods);
            }
            if (g_core.sendMouseButton) {
                for (int b = 0; b < 3; ++b) {
                    if (ImGui::IsMouseClicked(static_cast<ImGuiMouseButton>(b))) {
                        g_core.sendMouseButton(io.MousePos.x, io.MousePos.y, b, true, buttonsMask, mods);
                    }
                    if (ImGui::IsMouseReleased(static_cast<ImGuiMouseButton>(b))) {
                        g_core.sendMouseButton(io.MousePos.x, io.MousePos.y, b, false, buttonsMask, mods);
                    }
                }
            }
            if (g_core.sendWheel && (io.MouseWheel != 0.f || io.MouseWheelH != 0.f)) {
                g_core.sendWheel(io.MousePos.x, io.MousePos.y, io.MouseWheelH, io.MouseWheel, mods);
            }
        }

        // Capture keyboard cleanly so search fields work without typing into GD
        ImGui::SetNextFrameWantCaptureKeyboard(true);
        if (g_core.sendKey) {
            if (!io.InputQueueCharacters.empty()) {
                for (ImWchar c : io.InputQueueCharacters) {
                    if (c >= 32) {
                        wchar_t buf[2] = { static_cast<wchar_t>(c), 0 };
                        g_core.sendKey(0, true, mods, buf);
                        g_core.sendKey(0, false, mods, buf);
                    }
                }
                io.InputQueueCharacters.clear();
            }
            struct KeyMapEntry { ImGuiKey ik; int qtKey; };
            static constexpr KeyMapEntry keys[] = {
                { ImGuiKey_Backspace, 0x01000003 },
                { ImGuiKey_Escape,    0x01000000 },
                { ImGuiKey_Delete,    0x01000007 },
                { ImGuiKey_Enter,     0x01000004 },
                { ImGuiKey_LeftArrow, 0x01000012 },
                { ImGuiKey_UpArrow,   0x01000013 },
                { ImGuiKey_RightArrow,0x01000014 },
                { ImGuiKey_DownArrow, 0x01000015 },
                { ImGuiKey_Home,      0x01000010 },
                { ImGuiKey_End,       0x01000011 },
                { ImGuiKey_Tab,       0x01000001 },
                { ImGuiKey_PageUp,    0x01000016 },
                { ImGuiKey_PageDown,  0x01000017 },
                { ImGuiKey_A,         'A' },
                { ImGuiKey_C,         'C' },
                { ImGuiKey_V,         'V' },
                { ImGuiKey_X,         'X' },
                { ImGuiKey_Z,         'Z' }
            };
            for (auto const& k : keys) {
                if (ImGui::IsKeyPressed(k.ik, true)) {
                    g_core.sendKey(k.qtKey, true, mods, L"");
                    g_core.sendKey(k.qtKey, false, mods, L"");
                }
            }
        }

        LifeCoreFrame frame{};
        g_core.tickAndRender(vw, vh, 1.0f, &frame);
        static bool s_loggedFirstFrame = false;
        if (frame.dirty && !s_loggedFirstFrame) {
            s_loggedFirstFrame = true;
            geode::log::info("Life renderOverlayFrame first dirty frame: {}x{} rgba={}", frame.width, frame.height, frame.rgba != nullptr);
        }

        if (frame.dirty && frame.rgba && frame.width > 0 && frame.height > 0) {
            GLint prevTex = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
            if (!g_core.glTex) {
                glGenTextures(1, &g_core.glTex);
                glBindTexture(GL_TEXTURE_2D, g_core.glTex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            } else {
                glBindTexture(GL_TEXTURE_2D, g_core.glTex);
            }
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            #ifdef GL_UNPACK_ROW_LENGTH
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            #endif
            if (g_core.texW != frame.width || g_core.texH != frame.height) {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, frame.width, frame.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, frame.rgba);
                g_core.texW = frame.width;
                g_core.texH = frame.height;
            } else {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frame.width, frame.height, GL_RGBA, GL_UNSIGNED_BYTE, frame.rgba);
            }
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex));
        }

        if (g_core.glTex) {
            auto* dl = ImGui::GetForegroundDrawList();
            dl->AddCallback([](const ImDrawList*, const ImDrawCmd*) {
                glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            }, nullptr);
            dl->AddImage(toImTexture(g_core.glTex), ImVec2(0.f, 0.f), io.DisplaySize, ImVec2(0.f, 0.f), ImVec2(1.f, 1.f));
            dl->AddCallback([](const ImDrawList*, const ImDrawCmd*) {
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            }, nullptr);
        }

        syncLifeVisibilityEffects(isOverlayVisible());
    }
}

namespace reverb::hacks::Life {
    namespace {
        std::pair<std::string, int> resolveDifficulty(GJGameLevel* level) {
            if (!level) return {"N/A", 0};
            if (level->m_autoLevel) return {"Auto", 1};
            if (level->m_demon.value() > 0) {
                switch (level->m_demonDifficulty) {
                    case 3: return {"Easy Demon", 7};
                    case 4: return {"Medium Demon", 8};
                    case 0: return {"Hard Demon", 9};
                    case 5: return {"Insane Demon", 10};
                    case 6: return {"Extreme Demon", 11};
                    default: return {"Hard Demon", 9};
                }
            }
            if (level->m_ratingsSum > 0 && level->m_ratings > 0) {
                int avg = level->m_ratingsSum / level->m_ratings;
                switch (avg) {
                    case 1: return {"Easy", 2};
                    case 2: return {"Normal", 3};
                    case 3: return {"Hard", 4};
                    case 4: return {"Harder", 5};
                    case 5: return {"Insane", 6};
                    default: break;
                }
            }
            switch (static_cast<int>(level->m_difficulty)) {
                case 1: return {"Easy", 2};
                case 2: return {"Normal", 3};
                case 3: return {"Hard", 4};
                case 4: return {"Harder", 5};
                case 5: return {"Insane", 6};
                default: return {"N/A", 0};
            }
        }

        void toggleLifeDashboard() {
            bool opening = !(g_core.isVisible && g_core.isVisible());
            if (opening && config::get<bool>("life.prevent-during-gameplay", true)) {
                if (auto* pl = PlayLayer::get()) {
                    if (!pl->m_isPaused && !pl->m_hasCompletedLevel && !(pl->m_player1 && pl->m_player1->m_isDead)) {
                        geode::Notification::create("Pause to open Reverb Life", geode::NotificationIcon::Info)->show();
                        return;
                    }
                }
            }

            reverb::life::LifeTracker::get().saveNow(false);

            if (!ensureCoreLoadedAndInitialized()) {
                reverb::ui::blur::setExternalBlur(false);
                g_core.wasVisible = false;
                return;
            }

            g_core.toggle();
            bool nowVis = reverb::life::isOverlayVisible();
            syncLifeVisibilityEffects(nowVis);
            if (auto* renderer = reverb::ui::imgui::ImGuiRenderer::get()) {
                renderer->refreshDisplayState();
            }
        }
    }

    class $hack(ReverbLife) {
        void init() override {
            reverb::life::LifeTracker::get().init(geode::Mod::get()->getSaveDir());

            // Pre-extract Qt 6 runtime asynchronously so Ctrl+N opens instantly
            if (!g_unpackInFlight.exchange(true)) {
                std::thread([]() {
                    ensureLifeCoreExtracted();
                    g_unpackInFlight = false;
                }).detach();
            }

            config::setIfEmpty("life.prevent-during-gameplay", true);
            config::setIfEmpty<keybinds::KeybindProps>(
                "life.toggleKey",
                keybinds::KeybindProps{keybinds::Keys::N, geode::KeyboardModifier::Control}
            );

            auto tab = reverb::ui::MenuTab::find("tab.global");
            tab->addButton("life.open-dashboard")
               ->setDescription()
               ->callback([]() { toggleLifeDashboard(); });
            tab->addToggle("life.prevent-during-gameplay")
               ->setDescription();

            auto kbTab = reverb::ui::MenuTab::find("tab.keybinds");
            auto& toggleKeybind = keybinds::Manager::get()->registerKeybind(
                "life.toggle",
                "Open Reverb Life",
                [](keybinds::KeyEvent evt) {
                    if (!evt.down) return;
                    toggleLifeDashboard();
                }
            );
            auto initial = config::get<keybinds::KeybindProps>(
                "life.toggleKey",
                keybinds::KeybindProps{keybinds::Keys::N, geode::KeyboardModifier::Control}
            );
            toggleKeybind.setKey(initial);
            toggleKeybind.setInitialized(true);

            kbTab->addKeybind("life.toggleKeybind", "life.toggleKey")->callback(
                [](keybinds::KeybindProps key) {
                    if (auto kb = keybinds::Manager::get()->getKeybind("life.toggle"); kb.has_value()) {
                        kb->get().setKey(key);
                        kb->get().setInitialized(key.key != keybinds::Keys::None);
                    }
                }
            )->setDefaultKey(keybinds::KeybindProps{keybinds::Keys::N, geode::KeyboardModifier::Control});
        }

        void lateInit() override {
            auto initial = config::get<keybinds::KeybindProps>(
                "life.toggleKey",
                keybinds::KeybindProps{keybinds::Keys::N, geode::KeyboardModifier::Control}
            );
            if (initial.key == keybinds::Keys::None) {
                initial = keybinds::KeybindProps{keybinds::Keys::N, geode::KeyboardModifier::Control};
                config::set("life.toggleKey", initial);
            }
            auto menuKey = config::get<keybinds::KeybindProps>(
                "menu.toggleKey",
                keybinds::KeybindProps{keybinds::Keys::Tab}
            );
            if (initial == menuKey) {
                geode::log::warn("Reverb Life toggle keybind conflicts with menu.toggleKey");
            }
            if (auto kb = keybinds::Manager::get()->getKeybind("life.toggle"); kb.has_value()) {
                kb->get().setKey(initial);
                kb->get().setInitialized(true);
            }
        }

        [[nodiscard]] const char* getId() const override { return "Reverb Life"; }
    };

    REGISTER_HACK(ReverbLife)

    // Intercept Escape when LIFE is open so ESC closes LIFE without pausing/quitting GD
    $execute {
        geode::KeyboardInputEvent().listen([](geode::KeyboardInputData& event) {
            if (!reverb::life::isOverlayVisible()) return geode::ListenerResult::Propagate;
            bool const closeKey = event.key == cocos2d::KEY_Escape || event.key == cocos2d::KEY_X;
            if (closeKey && !(event.key == cocos2d::KEY_X && reverb::life::isTextInputFocused())) {
                if (event.action == geode::KeyboardInputData::Action::Press && g_core.sendKey) {
                    int const qtKey = event.key == cocos2d::KEY_Escape ? 0x01000000 : 'X';
                    g_core.sendKey(qtKey, true, 0, L"");
                    g_core.sendKey(qtKey, false, 0, L"");
                } else if (event.action == geode::KeyboardInputData::Action::Press && g_core.setOpen) {
                    g_core.setOpen(false);
                }
                return geode::ListenerResult::Stop;
            }
            return geode::ListenerResult::Propagate;
        }, -5).leak();
    }

    class $modify(LifePlayLayerHook, PlayLayer) {
        struct Fields {
            double gameplayTimeSinceLifeSample = 0.0;
        };

        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            if (!PlayLayer::init(level, useReplay, dontCreateObjects))
                return false;

            m_fields.self()->gameplayTimeSinceLifeSample = 0.0;

            if (level) {
                auto [diffName, diffRank] = resolveDifficulty(level);
                bool isDemon = level->m_demon.value() > 0;
                reverb::life::LifeTracker::get().onLevelEnter(
                    level->m_levelID.value(),
                    level->m_levelName,
                    level->m_creatorName,
                    diffName,
                    diffRank,
                    isDemon,
                    level->isPlatformer()
                );
                reverb::life::LifeTracker::get().onAttemptStart(m_isPracticeMode);
            }
            return true;
        }

        void postUpdate(float dt) override {
            PlayLayer::postUpdate(dt);
            if (!m_isPaused && !m_hasCompletedLevel && m_player1 && !m_player1->m_isDead) {
                auto& fields = *m_fields.self();
                if (dt > 0.f && dt <= 1.f)
                    fields.gameplayTimeSinceLifeSample += static_cast<double>(dt);
                // Session persistence only needs a 10 Hz progress sample. The
                // bucket retains all frame time, avoiding a mutex and a clock
                // query on every rendered frame while preserving playtime.
                if (fields.gameplayTimeSinceLifeSample >= 0.1) {
                    auto const elapsed = fields.gameplayTimeSinceLifeSample;
                    fields.gameplayTimeSinceLifeSample = 0.0;
                    reverb::life::LifeTracker::get().onActiveGameplayTick(
                        elapsed,
                        static_cast<double>(this->getCurrentPercent()),
                        m_isPracticeMode
                    );
                }
            } else {
                m_fields.self()->gameplayTimeSinceLifeSample = 0.0;
            }
        }

        void destroyPlayer(PlayerObject* player, GameObject* object) override {
            bool wasDead = m_player1 && m_player1->m_isDead;
            PlayLayer::destroyPlayer(player, object);
            bool isDeadNow = m_player1 && m_player1->m_isDead;
            if (!wasDead && isDeadNow) {
                reverb::life::LifeTracker::get().onPlayerDeath(
                    static_cast<double>(this->getCurrentPercent()),
                    m_isPracticeMode
                );
            }
        }

        void resetLevel() override {
            PlayLayer::resetLevel();
            reverb::life::LifeTracker::get().onAttemptStart(m_isPracticeMode);
        }

        void levelComplete() {
            PlayLayer::levelComplete();
            reverb::life::LifeTracker::get().onLevelComplete(m_isPracticeMode);
            if (g_core.initialized && g_core.notifyReload) {
                g_core.notifyReload();
            }
        }

        void onQuit() {
            reverb::life::LifeTracker::get().onLevelExit();
            if (g_core.initialized && g_core.notifyReload) {
                g_core.notifyReload();
            }
            PlayLayer::onQuit();
        }
    };
}

$on_game(Exiting) {
    reverb::ui::blur::setExternalBlur(false);
    if (!reverb::ui::Engine::get().isToggled()) reverb::utils::updateCursorState(false);
    g_core.wasVisible = false;
    if (g_core.glTex) {
        glDeleteTextures(1, &g_core.glTex);
        g_core.glTex = 0;
    }
    if (g_core.initialized && g_core.shutdown) {
        g_core.shutdown();
        g_core.initialized = false;
    }
    #ifdef GEODE_IS_WINDOWS
    if (g_core.module) {
        FreeLibrary(g_core.module);
        g_core.module = nullptr;
        g_core.loaded = false;
    }
    #endif
    reverb::life::LifeTracker::get().shutdown();
}
