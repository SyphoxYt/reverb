#include "manager.hpp"

#include <imgui.h>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/cocos/cocos.hpp>
#include <modules/gui/components/keybind.hpp>
#include <modules/gui/components/label.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>
#include <modules/life/LifeOverlay.hpp>

#ifdef GEODE_IS_WINDOWS
#include <Geode/modify/CCEGLView.hpp>
#else
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#endif

using namespace geode::prelude;

namespace reverb::keybinds {
    Keys& operator++(Keys& key) {
        key = static_cast<Keys>(static_cast<int>(key) + 1);
        return key;
    }

    Keys operator++(Keys& key, int) {
        Keys result = key;
        ++key;
        return result;
    }

    static ZStringView keyToString(Keys key) {
        static std::unordered_map<Keys, std::string> const names = {
            { Keys::None, "-" },

            { Keys::A, "A" }, { Keys::B, "B" }, { Keys::C, "C" }, { Keys::D, "D" },
            { Keys::E, "E" }, { Keys::F, "F" }, { Keys::G, "G" }, { Keys::H, "H" },
            { Keys::I, "I" }, { Keys::J, "J" }, { Keys::K, "K" }, { Keys::L, "L" },
            { Keys::M, "M" }, { Keys::N, "N" }, { Keys::O, "O" }, { Keys::P, "P" },
            { Keys::Q, "Q" }, { Keys::R, "R" }, { Keys::S, "S" }, { Keys::T, "T" },
            { Keys::U, "U" }, { Keys::V, "V" }, { Keys::W, "W" }, { Keys::X, "X" },
            { Keys::Y, "Y" }, { Keys::Z, "Z" },

            { Keys::Space, "Space" }, { Keys::Apostrophe, "'" }, { Keys::Comma, "," },
            { Keys::Minus, "-" }, { Keys::Period, "." }, { Keys::Slash, "/" }, { Keys::Semicolon, ";" },
            { Keys::Equal, "=" }, { Keys::LeftBracket, "[" }, { Keys::Backslash, "\\" },
            { Keys::RightBracket, "]" }, { Keys::GraveAccent, "`" }, { Keys::World1, "World1" },
            { Keys::World2, "World2" },

            { Keys::Num0, "0" }, { Keys::Num1, "1" }, { Keys::Num2, "2" }, { Keys::Num3, "3" },
            { Keys::Num4, "4" }, { Keys::Num5, "5" }, { Keys::Num6, "6" }, { Keys::Num7, "7" },
            { Keys::Num8, "8" }, { Keys::Num9, "9" },

            { Keys::F1, "F1" }, { Keys::F2, "F2" }, { Keys::F3, "F3" }, { Keys::F4, "F4" },
            { Keys::F5, "F5" }, { Keys::F6, "F6" }, { Keys::F7, "F7" }, { Keys::F8, "F8" },
            { Keys::F9, "F9" }, { Keys::F10, "F10" }, { Keys::F11, "F11" }, { Keys::F12, "F12" },
            { Keys::F13, "F13" }, { Keys::F14, "F14" }, { Keys::F15, "F15" }, { Keys::F16, "F16" },
            { Keys::F17, "F17" }, { Keys::F18, "F18" }, { Keys::F19, "F19" }, { Keys::F20, "F20" },
            { Keys::F21, "F21" }, { Keys::F22, "F22" }, { Keys::F23, "F23" }, { Keys::F24, "F24" },
            { Keys::F25, "F25" },

            { Keys::NumPad0, "Num 0" }, { Keys::NumPad1, "Num 1" }, { Keys::NumPad2, "Num 2" },
            { Keys::NumPad3, "Num 3" }, { Keys::NumPad4, "Num 4" }, { Keys::NumPad5, "Num 5" },
            { Keys::NumPad6, "Num 6" }, { Keys::NumPad7, "Num 7" }, { Keys::NumPad8, "Num 8" },
            { Keys::NumPad9, "Num 9" }, { Keys::NumPadDecimal, "Num ." }, { Keys::NumPadDivide, "Num /" },
            { Keys::NumPadMultiply, "Num *" }, { Keys::NumPadSubtract, "Num -" }, { Keys::NumPadAdd, "Num +" },
            { Keys::NumPadEnter, "Num Enter" }, { Keys::NumPadEqual, "Num =" },

            { Keys::Menu, "Menu" }, { Keys::Escape, "Escape" }, { Keys::Enter, "Enter" }, { Keys::Tab, "Tab" },
            { Keys::Backspace, "Backspace" }, { Keys::Insert, "Insert" }, { Keys::Delete, "Delete" },
            { Keys::Home, "Home" }, { Keys::End, "End" }, { Keys::PageUp, "Page Up" }, { Keys::PageDown, "Page Down" },
            { Keys::CapsLock, "Caps Lock" }, { Keys::ScrollLock, "Scroll Lock" }, { Keys::NumLock, "Num Lock" },
            { Keys::PrintScreen, "Print Screen" }, { Keys::Pause, "Pause" },

            { Keys::Up, "Up" }, { Keys::Down, "Down" }, { Keys::Left, "Left" }, { Keys::Right, "Right" },

            { Keys::LeftShift, "Shift" }, { Keys::LeftControl, "Ctrl" }, { Keys::LeftAlt, "Alt" }, { Keys::LeftSuper, GEODE_WINDOWS("Win") GEODE_MACOS("Command") GEODE_ANDROID("Super") GEODE_IOS("Command") },
            { Keys::RightShift, "RShift" }, { Keys::RightControl, "RCtrl" }, { Keys::RightAlt, "RAlt" }, { Keys::RightSuper, GEODE_WINDOWS("RWin") GEODE_MACOS("RCommand") GEODE_ANDROID("RSuper") GEODE_IOS("RCommand") },

            { Keys::MouseLeft, "LMB" }, { Keys::MouseRight, "RMB" }, { Keys::MouseMiddle, "MMB" },
            { Keys::MouseButton4, "Mouse 4" }, { Keys::MouseButton5, "Mouse 5" },

            { Keys::GamepadButtonA, "Gamepad A" }, { Keys::GamepadButtonB, "Gamepad B" },
            { Keys::GamepadButtonX, "Gamepad X" }, { Keys::GamepadButtonY, "Gamepad Y" },
            { Keys::GamepadButtonUp, "Gamepad Up" }, { Keys::GamepadButtonDown, "Gamepad Down" },
            { Keys::GamepadButtonLeft, "Gamepad Left" }, { Keys::GamepadButtonRight, "Gamepad Right" },
            { Keys::GamepadButtonLeftBumper, "Gamepad LB" }, { Keys::GamepadButtonRightBumper, "Gamepad RB" },
            { Keys::GamepadButtonLeftTrigger, "Gamepad LT" }, { Keys::GamepadButtonRightTrigger, "Gamepad RT" },
            { Keys::GamepadButtonBack, "Gamepad Back" }, { Keys::GamepadButtonStart, "Gamepad Start" },

            { Keys::MenuKey, "Menu Key" }, { Keys::LastKey, "Last Key" },
            { Keys::Unknown, "Unknown" }
        };
        if (auto it = names.find(key); it != names.end()) {
            return it->second;
        }
        return names.at(Keys::Unknown);
    }

    static std::map<std::string, reverb::ui::KeybindComponent*> s_keybindComponents;
    static reverb::ui::LabelComponent* s_hintLabel;

    void updateHintLabel() {
        if (!s_hintLabel) return;
        auto& components = reverb::ui::MenuTab::find("tab.keybinds")->getComponents();
        s_hintLabel->setText(
            components.size() <= 3 ? i18n::get_("keybinds.hint") : ""
        );

        // if in cocos ui, refresh the page
        if (auto cocos = reverb::ui::cocos::CocosRenderer::get()) {
            if (cocos->getSelectedTab() == "tab.keybinds") {
                cocos->refreshPage();
            }
        }
    }

    Manager* Manager::get() {
        static Manager instance;
        return &instance;
    }

    inline KeybindProps getCfgKeyInternal(std::string_view id) {
        return config::get<KeybindProps>(id, Keys::None);
    }

    inline KeybindProps getCfgKey(std::string_view id) {
        return config::get<KeybindProps>(fmt::format("keybind.{}.key", id), Keys::None);
    }

    inline bool getCfgState(std::string_view id) {
        return config::get<bool>(fmt::format("keybind.{}.active", id), false);
    }

    Keybind& Manager::registerKeybindInternal(
        std::string id, std::string title, Function<void(KeyEvent)>&& callback, bool internal
    ) {
        // check if this id already exists
        for (auto& keybind : m_keybinds) {
            if (keybind.getId() == id) {
                return keybind;
            }
        }

        m_keybinds.emplace_back(Keys::None, std::move(id), std::move(title), std::move(callback), internal);
        auto& keybind = m_keybinds.back();
        if (internal) {
            keybind.setKey(getCfgKeyInternal(keybind.getId()));
            this->setKeybindState(id, true);
        } else if (m_initialized) {
            keybind.setKey(getCfgKey(keybind.getId()));
            this->setKeybindState(keybind.getId(), getCfgState(keybind.getId()));
        }

        return keybind;
    }

    Keybind& Manager::registerKeybind(
        std::string id, std::string title, Function<void(KeyEvent)>&& callback
    ) {
        return this->registerKeybindInternal(std::move(id), std::move(title), std::move(callback), false);
    }

    Keybind& Manager::addListener(std::string id, Function<void(KeyEvent)>&& callback) {
        std::string title = id;
        return this->registerKeybindInternal(std::move(id), std::move(title), std::move(callback), true);
    }

    void Manager::registerGlobalListener(Function<bool(KeyEvent)>&& callback) {
        m_globalListeners.push_back(std::move(callback));
    }

    bool Manager::unregisterKeybind(std::string const& id) {
        for (auto it = m_keybinds.begin(); it != m_keybinds.end(); ++it) {
            if (it->getId() == id) {
                // apply disabled state to process the GUI
                this->setKeybindState(id, false);

                // then delete the keybind from the config
                m_keybinds.erase(it);
                return true;
            }
        }
        return false;
    }

    void Manager::init() {
        setupTab();

        for (auto& keybind : m_keybinds) {
            if (keybind.getId() == "life.toggle") {
                auto k = config::get<KeybindProps>("life.toggleKey", KeybindProps{Keys::N, geode::KeyboardModifier::Control});
                if (k.key == Keys::None) {
                    k = KeybindProps{Keys::N, geode::KeyboardModifier::Control};
                    config::set("life.toggleKey", k);
                }
                keybind.setKey(k);
                keybind.setInitialized(true);
                continue;
            }
            if (!keybind.isInternal()) {
                keybind.setKey(getCfgKey(keybind.getId()));
                this->setKeybindState(keybind.getId(), getCfgState(keybind.getId()));
            }
        }

        m_initialized = true;
    }

    void Manager::reloadFromConfig() {
        // Same rules as init(), but for keybinds that are already live. A
        // settings import changes the stored keys; without this the old keys
        // kept firing until the game was restarted.
        for (auto& keybind : m_keybinds) {
            if (keybind.getId() == "life.toggle") {
                auto k = config::get<KeybindProps>("life.toggleKey", KeybindProps{Keys::N, geode::KeyboardModifier::Control});
                if (k.key == Keys::None) k = KeybindProps{Keys::N, geode::KeyboardModifier::Control};
                keybind.setKey(k);
                keybind.setInitialized(true);
                continue;
            }
            if (keybind.isInternal()) {
                // Internal binds (like opening the menu) must never be cleared
                // by a file that simply doesn't mention them.
                if (config::has(keybind.getId())) keybind.setKey(getCfgKeyInternal(keybind.getId()));
                continue;
            }
            keybind.setKey(getCfgKey(keybind.getId()));
            this->setKeybindState(keybind.getId(), getCfgState(keybind.getId()));
        }
    }

    void Manager::update() {
        // Keep the existing snapshot nodes and only refresh their values.
        // Copy-assigning the whole unordered_map here rebuilt its allocation
        // set once per rendered frame, which showed up as avoidable gameplay
        // overhead at high FPS even while the menu was closed.
        if (!std::exchange(m_keyStatesChanged, false)) return;
        for (auto& [key, state] : m_keyStates) {
            m_lastKeyStates.insert_or_assign(key, state);
        }
    }

    void Manager::setKeybindState(std::string_view id, bool state) {
        if (id.empty()) return;
        for (auto& keybind : m_keybinds) {
            if (keybind.getId() == id) {
                keybind.setInitialized(state);
                if (!state) {
                    config::erase(fmt::format("keybind.{}.active", id));
                } else {
                    config::set(fmt::format("keybind.{}.active", id), state);
                }

                // do not update GUI on mobile
                #ifndef GEODE_IS_MOBILE
                if (keybind.isInternal()) return;

                auto idStr = std::string(id);
                reverb::ui::Engine::queueAfterDrawing(
                    [idStr = std::move(idStr), state, &keybind] {
                        auto tab = reverb::ui::MenuTab::find("tab.keybinds");
                        if (state) {
                            // Add the keybind to the GUI
                            auto keybindComponent = tab->addKeybind(
                                keybind.getTitle(), fmt::format("keybind.{}.key", idStr), true
                            );
                            keybindComponent->callback(
                                [tab, keybindComponent, idStr](KeybindProps key) {
                                    auto keybind = Manager::get()->getKeybind(idStr);

                                    if (!keybind.has_value()) return;

                                    auto& keybindRef = keybind->get();

                                    if (key == Keys::None) {
                                        config::erase(fmt::format("keybind.{}.active", idStr));
                                        keybindRef.setInitialized(false);
                                        s_keybindComponents.erase(idStr);
                                        reverb::ui::Engine::queueAfterDrawing(
                                            [tab, keybindComponent] {
                                                tab->removeComponent(keybindComponent);
                                                updateHintLabel();
                                            }
                                        );
                                    }

                                    keybindRef.setKey(key);
                                }
                            );

                            s_keybindComponents[idStr] = keybindComponent;
                        } else {
                            // Reset the keybind to None
                            config::erase(fmt::format("keybind.{}.key", idStr));

                            // Remove the keybind from the GUI
                            if (auto it = s_keybindComponents.find(idStr); it != s_keybindComponents.end()) {
                                if (it->second) tab->removeComponent(it->second);
                                s_keybindComponents.erase(it);
                            }
                        }

                        updateHintLabel();
                    }
                );

                return;
                #endif
            }
        }

        geode::log::warn("Keybind with ID '{}' not found", id);
    }

    inline bool shouldIgnoreInputs() {
        if (reverb::life::isTextInputFocused()) return true;
        // Ignore if imgui is capturing inputs or if the keyboard is being used
        if (reverb::ui::imgui::ImGuiRenderer::get() && ImGui::GetIO().WantTextInput)
            return true;

        // Ignore if the keyboard is being used
        if (utils::get<CCIMEDispatcher>()->hasDelegate())
            return true;

        return false;
    }

    void Manager::registerKeyPress(KeyEvent key) {
        auto wasDown = m_keyStates[key.props.key];
        m_keyStates[key.props.key] = true;
        m_keyStatesChanged = true;

        // Some platforms report a held-key repeat as another Press before a
        // Repeat event arrives. Treat it as one press so toggles cannot reopen
        // immediately after closing.
        if (wasDown) return;

        if (reverb::life::isTextInputFocused()) return;

        // The menu hotkey must remain available even while another keybind
        // capture listener or an ImGui text field is active. Treat configured
        // modifiers as required bits, allowing harmless extra modifiers.
        auto menuToggle = getKeybind("menu.toggle");
        bool suppressMenuToggle = false;
        if (menuToggle) {
            auto expected = menuToggle.value().get().getKey();
            auto expectedMods = static_cast<uint8_t>(expected.mods);
            auto pressedMods = static_cast<uint8_t>(key.props.mods);
            if (key.props.key == expected.key && (pressedMods & expectedMods) == expectedMods) {
                // Gameplay/module actions take precedence over a colliding
                // menu key. This prevents StartPos switching from opening the
                // overlay when both actions are bound to the same chord.
                suppressMenuToggle = std::ranges::any_of(m_keybinds, [&](auto const& binding) {
                    return binding.getId() != "menu.toggle" &&
                        (binding.isInitialized() || binding.isInternal()) &&
                        binding.getKey() == key.props;
                });
                if (!suppressMenuToggle) {
                    menuToggle.value().get().execute(key);
                    return;
                }
            }
        }

        auto lifeToggle = getKeybind("life.toggle");
        if (lifeToggle && lifeToggle.value().get().isInitialized()) {
            auto expected = lifeToggle.value().get().getKey();
            auto expectedMods = static_cast<uint8_t>(expected.mods);
            auto pressedMods = static_cast<uint8_t>(key.props.mods);
            if (isKeyDown(Keys::LeftControl) || isKeyDown(Keys::RightControl))
                pressedMods |= static_cast<uint8_t>(geode::KeyboardModifier::Control);
            if (isKeyDown(Keys::LeftAlt) || isKeyDown(Keys::RightAlt))
                pressedMods |= static_cast<uint8_t>(geode::KeyboardModifier::Alt);
            if (isKeyDown(Keys::LeftShift) || isKeyDown(Keys::RightShift))
                pressedMods |= static_cast<uint8_t>(geode::KeyboardModifier::Shift);
            #ifdef GEODE_IS_WINDOWS
            if (GetAsyncKeyState(VK_CONTROL) & 0x8000) pressedMods |= static_cast<uint8_t>(geode::KeyboardModifier::Control);
            if (GetAsyncKeyState(VK_MENU) & 0x8000)    pressedMods |= static_cast<uint8_t>(geode::KeyboardModifier::Alt);
            if (GetAsyncKeyState(VK_SHIFT) & 0x8000)   pressedMods |= static_cast<uint8_t>(geode::KeyboardModifier::Shift);
            #endif
            if (expected.key != Keys::None && key.props.key == expected.key && (pressedMods & expectedMods) == expectedMods) {
                lifeToggle.value().get().execute(key);
                return;
            }
        }

        for (auto& listener : m_globalListeners) {
            if (listener(key)) {
                return;
            }
        }

        if (shouldIgnoreInputs()) return;

        bool ignoreInPlayLayer = !utils::get<PlayLayer>() && config::get<bool>("keybind.in-game-only", false);

        for (auto& keybind : m_keybinds) {
            if (suppressMenuToggle && keybind.getId() == "menu.toggle") continue;
            auto bindKey = keybind.getKey();
            bool matches = bindKey == key.props;

            if (!matches && (bindKey.key == Keys::LeftShift || bindKey.key == Keys::RightShift ||
                             bindKey.key == Keys::LeftControl || bindKey.key == Keys::RightControl ||
                             bindKey.key == Keys::LeftAlt || bindKey.key == Keys::RightAlt ||
                             bindKey.key == Keys::LeftSuper || bindKey.key == Keys::RightSuper)) {
                if (bindKey.key == key.props.key) {
                    auto expectedMods = bindKey.mods;
                    auto pressedMods = key.props.mods;
                    matches = (expectedMods & pressedMods) == expectedMods;
                }
            }

            if (matches && (keybind.isInitialized() || keybind.isInternal())) {
                if (ignoreInPlayLayer && !keybind.isInternal()) continue;
                keybind.execute(key);
            }
        }
    }

    std::optional<std::reference_wrapper<Keybind>> Manager::getKeybind(std::string_view id) {
        for (auto& keybind : m_keybinds) {
            if (keybind.getId() == id) return keybind;
        }

        return {};
    }

    void Manager::registerKeyRelease(KeyEvent key) {
        m_keyStates[key.props.key] = false;
        m_keyStatesChanged = true;
        if (reverb::life::isTextInputFocused()) return;
        for (auto& listener : m_globalListeners) {
            if (listener(key)) {
                return;
            }
        }

        auto menuToggle = getKeybind("menu.toggle");
        if (menuToggle && key.props == menuToggle.value().get().getKey()) {
            return; // on release, we don't want to toggle the menu
        }

        if (shouldIgnoreInputs()) return;

        bool ignoreInPlayLayer = !utils::get<PlayLayer>() && config::get<bool>("keybind.in-game-only", false);

        for (auto& keybind : m_keybinds) {
            if (keybind.getKey() == key.props && (keybind.isInitialized() || keybind.isInternal())) {
                if (ignoreInPlayLayer && !keybind.isInternal()) continue;
                keybind.execute(key);
            }
        }
    }

    std::string keyToString(KeybindProps key) {
        StringBuffer<> buffer;

        #ifdef GEODE_IS_WINDOWS
        if (key.key != Keys::LeftControl && key.key != Keys::RightControl && static_cast<uint8_t>(key.mods) & KeyboardModifier::Control) buffer.append("Ctrl+");
        if (key.key != Keys::LeftAlt && key.key != Keys::RightAlt && static_cast<uint8_t>(key.mods) & KeyboardModifier::Alt) buffer.append("Alt+");
        if (key.key != Keys::LeftShift && key.key != Keys::RightShift && static_cast<uint8_t>(key.mods) & KeyboardModifier::Shift) buffer.append("Shift+");
        if (key.key != Keys::LeftAlt && key.key != Keys::RightAlt && static_cast<uint8_t>(key.mods) & KeyboardModifier::Super) buffer.append("Win+");
        #elif defined(GEODE_IS_MACOS)
        if (key.key != Keys::LeftControl && key.key != Keys::RightControl && static_cast<uint8_t>(key.mods) & KeyboardModifier::Control) buffer.append("Control+");
        if (key.key != Keys::LeftAlt && key.key != Keys::RightAlt && static_cast<uint8_t>(key.mods) & KeyboardModifier::Alt) buffer.append("Option+");
        if (key.key != Keys::LeftShift && key.key != Keys::RightShift && static_cast<uint8_t>(key.mods) & KeyboardModifier::Shift) buffer.append("Shift+");
        if (key.key != Keys::LeftSuper && key.key != Keys::RightSuper && static_cast<uint8_t>(key.mods) & KeyboardModifier::Super) buffer.append("Command+");
        #else
        if (key.key != Keys::LeftControl && key.key != Keys::RightControl && static_cast<uint8_t>(key.mods) & KeyboardModifier::Control) buffer.append("Ctrl+");
        if (key.key != Keys::LeftAlt && key.key != Keys::RightAlt && static_cast<uint8_t>(key.mods) & KeyboardModifier::Alt) buffer.append("Alt+");
        if (key.key != Keys::LeftShift && key.key != Keys::RightShift && static_cast<uint8_t>(key.mods) & KeyboardModifier::Shift) buffer.append("Shift+");
        if (key.key != Keys::LeftSuper && key.key != Keys::RightSuper && static_cast<uint8_t>(key.mods) & KeyboardModifier::Super) buffer.append("Super+");
        #endif

        buffer.append(keyToString(key.key));
        return buffer.str();
    }

    bool isKeyDown(Keys key) {
        auto manager = Manager::get();
        return manager->m_keyStates[key];
    }

    bool isKeyDown(KeybindProps key) {
        auto manager = Manager::get();
        bool down = manager->m_keyStates[key.key];
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Control) down &= (manager->m_keyStates[Keys::LeftControl] || manager->m_keyStates[Keys::RightControl]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Alt)     down &= (manager->m_keyStates[Keys::LeftAlt] || manager->m_keyStates[Keys::RightAlt]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Shift)   down &= (manager->m_keyStates[Keys::LeftShift] || manager->m_keyStates[Keys::RightShift]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Super)   down &= (manager->m_keyStates[Keys::LeftSuper] || manager->m_keyStates[Keys::RightSuper]);
        return down;
    }

    bool isKeyPressed(Keys key) {
        auto manager = Manager::get();

        if (manager->m_keyStates[key] ^ manager->m_lastKeyStates[key])
            return manager->m_keyStates[key];

        return false;
    }

    bool isKeyPressed(KeybindProps key) {
        auto manager = Manager::get();
        bool pressed = manager->m_keyStates[key.key] && !manager->m_lastKeyStates[key.key];
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Control) pressed &= (manager->m_keyStates[Keys::LeftControl] || manager->m_keyStates[Keys::RightControl]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Alt)     pressed &= (manager->m_keyStates[Keys::LeftAlt] || manager->m_keyStates[Keys::RightAlt]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Shift)   pressed &= (manager->m_keyStates[Keys::LeftShift] || manager->m_keyStates[Keys::RightShift]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Super)   pressed &= (manager->m_keyStates[Keys::LeftSuper] || manager->m_keyStates[Keys::RightSuper]);
        return pressed;
    }

    bool isKeyReleased(Keys key) {
        auto manager = Manager::get();

        if (manager->m_keyStates[key] ^ manager->m_lastKeyStates[key])
            return !manager->m_keyStates[key];

        return false;
    }

    bool isKeyReleased(KeybindProps key) {
        auto manager = Manager::get();
        bool released = !manager->m_keyStates[key.key] && manager->m_lastKeyStates[key.key];
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Control) released &= (manager->m_keyStates[Keys::LeftControl] || manager->m_keyStates[Keys::RightControl]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Alt)     released &= (manager->m_keyStates[Keys::LeftAlt] || manager->m_keyStates[Keys::RightAlt]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Shift)   released &= (manager->m_keyStates[Keys::LeftShift] || manager->m_keyStates[Keys::RightShift]);
        if (static_cast<uint8_t>(key.mods) & KeyboardModifier::Super)   released &= (manager->m_keyStates[Keys::LeftSuper] || manager->m_keyStates[Keys::RightSuper]);
        return released;
    }

    KeyboardModifier getCurrentModifiers() {
        KeyboardModifier mods = KeyboardModifier::None;
        if (isKeyDown(Keys::LeftControl) || isKeyDown(Keys::RightControl)) mods |= KeyboardModifier::Control;
        if (isKeyDown(Keys::LeftAlt) || isKeyDown(Keys::RightAlt)) mods |= KeyboardModifier::Alt;
        if (isKeyDown(Keys::LeftShift) || isKeyDown(Keys::RightShift)) mods |= KeyboardModifier::Shift;
        if (isKeyDown(Keys::LeftSuper) || isKeyDown(Keys::RightSuper)) mods |= KeyboardModifier::Super;
        return mods;
    }

    void Manager::setupTab() {
        // for now, we only support keybinds tab on desktop
        #ifndef GEODE_IS_MOBILE
        auto tab = reverb::ui::MenuTab::find("tab.keybinds");

        m_menuKeybindUID = tab->addKeybind("keybinds.open-menu", "menu.toggleKey")->callback(
            [](KeybindProps key) {
                if (key == Keys::MouseLeft) {
                    // Reset it back to the default keybind (LMB softlocks the menu)
                    key = KeybindProps{Keys::Tab};
                    config::set<KeybindProps>("menu.toggleKey", KeybindProps{Keys::Tab});
                }

                if (auto keybind = Manager::get()->getKeybind("menu.toggle"); keybind.has_value())
                    keybind->get().setKey(key);
            }
        )->setDefaultKey(KeybindProps{Keys::Tab})->getUID();

        tab->addToggle("keybinds.in-game-only")
           ->setDescription();

        s_hintLabel = tab->addLabel("");
        updateHintLabel();
        #endif
    }
}
