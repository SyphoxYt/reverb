#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/button.hpp>
#include <modules/gui/components/float-toggle.hpp>
#include <modules/gui/components/label.hpp>
#include <modules/gui/components/input-int.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/keybinds/manager.hpp>
#include "AutoDeafen.hpp"

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/binding/StartPosObject.hpp>
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#ifdef GEODE_IS_WINDOWS
#include <windows.h>
#endif

namespace reverb::hacks::Level {
    namespace {
        constexpr std::string_view kChordConfig = "level.autodeafen.chord";
        constexpr size_t kMaxChordKeys = 5;
        constexpr int kStartPosRuleCount = 8;

        bool s_isDeafened = false;
        int s_deathsThisLevel = 0;
        bool s_countedDeathThisAttempt = false;
        bool s_blockDeafenUntilAttemptReset = false;
        bool s_isCapturingChord = false;
        bool s_chordCaptureListenerAdded = false;
        std::vector<keybinds::Keys> s_recordedChord;
        std::unordered_set<keybinds::Keys> s_pressedChord;
        reverb::ui::LabelComponent* s_chordLabelComponent = nullptr;

        std::string chordToString(std::vector<keybinds::Keys> const& keys) {
            std::string result;
            for (auto key : keys) {
                if (!result.empty()) result += " + ";
                result += keybinds::keyToString(keybinds::KeybindProps{key});
            }
            return result;
        }

#ifdef GEODE_IS_WINDOWS
        WORD keyToVK(keybinds::Keys key);
#endif

        std::vector<keybinds::Keys> parseChord(std::string const& text) {
            std::vector<keybinds::Keys> result;
            size_t start = 0;
            while (start < text.size()) {
                auto end = text.find(" + ", start);
                auto token = text.substr(start, end == std::string::npos ? end : end - start);
                auto first = token.find_first_not_of(" \t");
                auto last = token.find_last_not_of(" \t");
                if (first == std::string::npos) return {};
                token = token.substr(first, last - first + 1);

                auto match = keybinds::Keys::Unknown;
                for (int i = 1; i < keybinds::KEY_COUNT; ++i) {
                    auto key = static_cast<keybinds::Keys>(i);
                    if (keybinds::keyToString(keybinds::KeybindProps{key}) == token) {
                        match = key;
                        break;
                    }
                }
                if (match == keybinds::Keys::Unknown ||
                    std::find(result.begin(), result.end(), match) != result.end() ||
                    result.size() >= kMaxChordKeys) {
                    return {};
                }
#ifdef GEODE_IS_WINDOWS
                if (keyToVK(match) == 0) return {};
#endif
                result.push_back(match);
                if (end == std::string::npos) break;
                start = end + 3;
            }
            return result;
        }

#ifdef GEODE_IS_WINDOWS
        WORD keyToVK(keybinds::Keys key) {
            using K = keybinds::Keys;
            if (key >= K::A && key <= K::Z) {
                return static_cast<WORD>('A' + (static_cast<int>(key) - static_cast<int>(K::A)));
            }
            if (key >= K::Num0 && key <= K::Num9) {
                return static_cast<WORD>('0' + (static_cast<int>(key) - static_cast<int>(K::Num0)));
            }
            if (key >= K::F1 && key <= K::F25) {
                return static_cast<WORD>(VK_F1 + (static_cast<int>(key) - static_cast<int>(K::F1)));
            }
            if (key >= K::NumPad0 && key <= K::NumPad9) {
                return static_cast<WORD>(VK_NUMPAD0 + (static_cast<int>(key) - static_cast<int>(K::NumPad0)));
            }
            switch (key) {
                case K::Space: return VK_SPACE;
                case K::Apostrophe: return VK_OEM_7;
                case K::Comma: return VK_OEM_COMMA;
                case K::Period: return VK_OEM_PERIOD;
                case K::Slash: return VK_OEM_2;
                case K::Tab: return VK_TAB;
                case K::Enter: return VK_RETURN;
                case K::Backspace: return VK_BACK;
                case K::Insert: return VK_INSERT;
                case K::Delete: return VK_DELETE;
                case K::Home: return VK_HOME;
                case K::End: return VK_END;
                case K::PageUp: return VK_PRIOR;
                case K::PageDown: return VK_NEXT;
                case K::CapsLock: return VK_CAPITAL;
                case K::ScrollLock: return VK_SCROLL;
                case K::NumLock: return VK_NUMLOCK;
                case K::PrintScreen: return VK_SNAPSHOT;
                case K::Pause: return VK_PAUSE;
                case K::Up: return VK_UP;
                case K::Down: return VK_DOWN;
                case K::Left: return VK_LEFT;
                case K::Right: return VK_RIGHT;
                case K::LeftShift: return VK_LSHIFT;
                case K::RightShift: return VK_RSHIFT;
                case K::LeftControl: return VK_LCONTROL;
                case K::RightControl: return VK_RCONTROL;
                case K::LeftAlt: return VK_LMENU;
                case K::RightAlt: return VK_RMENU;
                case K::LeftSuper: return VK_LWIN;
                case K::RightSuper: return VK_RWIN;
                case K::NumPadDecimal: return VK_DECIMAL;
                case K::NumPadDivide: return VK_DIVIDE;
                case K::NumPadMultiply: return VK_MULTIPLY;
                case K::NumPadSubtract: return VK_SUBTRACT;
                case K::NumPadAdd: return VK_ADD;
                case K::NumPadEnter: return VK_RETURN;
                case K::NumPadEqual: return VK_OEM_PLUS;
                case K::GraveAccent: return VK_OEM_3;
                case K::Minus: return VK_OEM_MINUS;
                case K::Equal: return VK_OEM_PLUS;
                case K::Semicolon: return VK_OEM_1;
                case K::LeftBracket: return VK_OEM_4;
                case K::Backslash: return VK_OEM_5;
                case K::RightBracket: return VK_OEM_6;
                case K::Menu:
                case K::MenuKey: return VK_APPS;
                default: return 0;
            }
        }

        INPUT makeKeyInput(WORD vk, bool keyUp) {
            INPUT in{};
            in.type = INPUT_KEYBOARD;
            in.ki.wVk = vk;
            in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
            bool extended = vk == VK_LWIN || vk == VK_RWIN || vk == VK_UP || vk == VK_DOWN ||
                vk == VK_LEFT || vk == VK_RIGHT || vk == VK_INSERT || vk == VK_DELETE ||
                vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT ||
                vk == VK_DIVIDE || vk == VK_NUMLOCK || vk == VK_APPS;
            in.ki.dwFlags = (keyUp ? KEYEVENTF_KEYUP : 0) | (extended ? KEYEVENTF_EXTENDEDKEY : 0);
            return in;
        }
#endif

        void saveCapturedChord() {
            if (s_recordedChord.empty()) {
                geode::Notification::create("No keys recorded", geode::NotificationIcon::Error)->show();
                return;
            }
            auto text = chordToString(s_recordedChord);
            config::set<std::string>(kChordConfig, text);
            if (s_chordLabelComponent) s_chordLabelComponent->setText(fmt::format("Deafen Chord: {}", text));
            s_isCapturingChord = false;
            s_pressedChord.clear();
            geode::Notification::create(fmt::format("Deafen chord set: {}", text), geode::NotificationIcon::Info)->show();
        }

        std::string startPosRuleConfig(int index, std::string_view field) {
            return fmt::format("level.autodeafen.startpos.{}.{}", index, field);
        }

        std::optional<double> configuredStartPosThreshold(GJBaseGameLayer* layer) {
            if (!layer) return config::get<double>("level.autodeafen", 50.0);

            // A StartPos run has its own opt-in progress rules. Never apply the
            // ordinary level threshold to a StartPos attempt: current-percent
            // is level-relative, so a 24% StartPos immediately satisfies a
            // normal 13% threshold even though the player has not progressed.
            if (!layer->m_startPosObject) {
                return config::get<double>("level.autodeafen", 50.0);
            }
            if (!config::get<bool>("level.autodeafen.startpos.enabled", false) || layer->m_levelLength <= 0.f)
                return std::nullopt;

            double const activeStart = std::clamp(
                static_cast<double>(layer->m_startPosObject->getPositionX()) /
                    static_cast<double>(layer->m_levelLength) * 100.0,
                0.0, 100.0
            );
            for (int index = 0; index < kStartPosRuleCount; ++index) {
                if (!config::get<bool>(startPosRuleConfig(index, "enabled"), false)) continue;
                double const start = std::clamp(static_cast<double>(config::get<float>(startPosRuleConfig(index, "start"), 0.f)), 0.0, 99.0);
                if (std::abs(activeStart - start) <= 1.0) {
                    return std::clamp(static_cast<double>(config::get<float>(startPosRuleConfig(index, "deafen"), 50.f)), 1.0, 99.0);
                }
            }
            // If no enabled rule matches this StartPos, do not silently fall
            // back to the normal threshold.
            return std::nullopt;
        }

        void beginChordCapture() {
            s_recordedChord.clear();
            s_pressedChord.clear();
            s_isCapturingChord = true;
            geode::Notification::create(
                "Hold your key combination together, then release all keys to save (up to 5). Escape cancels.",
                geode::NotificationIcon::Info
            )->show();
        }

        void triggerDeafenShortcut() {
#ifdef GEODE_IS_WINDOWS
            auto chord = parseChord(config::get<std::string>(kChordConfig, "F10"));
            if (chord.empty()) {
                geode::log::warn("Auto Deafen has an invalid or empty key combination");
                return;
            }

            std::vector<WORD> keys;
            keys.reserve(chord.size());
            for (auto key : chord) {
                auto vk = keyToVK(key);
                if (vk == 0) {
                    geode::log::warn("Auto Deafen cannot synthesize key {}", keybinds::keyToString(keybinds::KeybindProps{key}));
                    return;
                }
                keys.push_back(vk);
            }

            std::vector<INPUT> inputs;
            inputs.reserve(keys.size() * 2);
            for (auto vk : keys) inputs.push_back(makeKeyInput(vk, false));
            for (auto it = keys.rbegin(); it != keys.rend(); ++it) inputs.push_back(makeKeyInput(*it, true));
            if (SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT)) != inputs.size()) {
                // Release every key even if Windows only accepted a prefix of the chord.
                std::vector<INPUT> releases;
                releases.reserve(keys.size());
                for (auto it = keys.rbegin(); it != keys.rend(); ++it) releases.push_back(makeKeyInput(*it, true));
                SendInput(static_cast<UINT>(releases.size()), releases.data(), sizeof(INPUT));
                geode::log::warn("Auto Deafen could not send the configured key combination");
            }
#endif
        }
    }

    void countAutoDeafenNoclipDeath() {
        if (s_isDeafened) {
            // Only latch after Auto Deafen was actually active. A Noclip
            // contact before the configured percentage must not prevent the
            // feature from activating later in this attempt.
            s_blockDeafenUntilAttemptReset = true;
            s_isDeafened = false;
            triggerDeafenShortcut();
        }
        if (s_countedDeathThisAttempt) return;
        ++s_deathsThisLevel;
        s_countedDeathThisAttempt = true;
    }

    class $hack(AutoDeafen) {
        void init() override {
            config::setIfEmpty("level.autodeafen.toggle", false);
            config::setIfEmpty("level.autodeafen", 50.0);
            config::setIfEmpty("level.autodeafen.death-limit-enabled", false);
            config::setIfEmpty("level.autodeafen.max-deaths", 0);
            config::setIfEmpty("level.autodeafen.death-limit-percent", 50.f);
            config::setIfEmpty("level.autodeafen.include-practice", false);
            config::setIfEmpty("level.autodeafen.startpos.enabled", false);
            // This delegate runs before the toggle hooks are disabled, so a
            // live deafen state can always be undone when the master switch
            // is turned off mid-attempt.
            config::addDelegate("level.autodeafen.toggle", [] {
                if (!config::get<bool>("level.autodeafen.toggle", false) && s_isDeafened) {
                    s_isDeafened = false;
                    triggerDeafenShortcut();
                }
            }, true);
            for (int index = 0; index < kStartPosRuleCount; ++index) {
                config::setIfEmpty(startPosRuleConfig(index, "enabled"), false);
                config::setIfEmpty(startPosRuleConfig(index, "start"), static_cast<float>(index * 10));
                config::setIfEmpty(startPosRuleConfig(index, "deafen"), 50.f);
            }

            if (!config::has(kChordConfig)) {
                auto legacy = config::get<keybinds::KeybindProps>(
                    "level.autodeafen.key", keybinds::KeybindProps{keybinds::Keys::F10}
                );
                std::vector<keybinds::Keys> migrated;
                auto mods = static_cast<uint8_t>(legacy.mods);
                if (mods & geode::KeyboardModifier::Control) migrated.push_back(keybinds::Keys::LeftControl);
                if (mods & geode::KeyboardModifier::Shift) migrated.push_back(keybinds::Keys::LeftShift);
                if (mods & geode::KeyboardModifier::Alt) migrated.push_back(keybinds::Keys::LeftAlt);
                if (mods & geode::KeyboardModifier::Super) migrated.push_back(keybinds::Keys::LeftSuper);
                if (legacy.key != keybinds::Keys::None) migrated.push_back(legacy.key);
                if (migrated.empty()) migrated.push_back(keybinds::Keys::F10);
                config::set<std::string>(kChordConfig, chordToString(migrated));
            }

            auto tab = reverb::ui::MenuTab::find("tab.level");
            tab->addFloatToggle("level.autodeafen", 1.f, 99.f, "%.0f%%")
               ->handleKeybinds()
               ->setDescription()
               ->addOptions([](auto options) {
                   options->addToggle("level.autodeafen.death-limit-enabled")
                       ->setDescription()
                       ->addOptions([](auto deathOptions) {
                           deathOptions->addInputInt("level.autodeafen.max-deaths", 0, 999)
                               ->setDescription("Maximum failed attempts allowed for this trigger.");
                           deathOptions->addInputFloat("level.autodeafen.death-limit-percent", 1.f, 99.f, "%.0f%%")
                               ->setDescription();
                       });
                   options->addToggle("level.autodeafen.startpos.enabled")
                       ->setDescription()
                       ->addOptions([](auto rules) {
                           rules->addLabel("level.autodeafen.startpos.help");
                           for (int index = 0; index < kStartPosRuleCount; ++index) {
                               auto prefix = fmt::format("level.autodeafen.startpos.{}.", index);
                               auto ruleId = fmt::format("level.autodeafen.startpos.rule{}", index + 1);
                               rules->addToggle(ruleId, prefix + "enabled")
                                   ->setDescription()
                                   ->addOptions([prefix](auto rule) {
                                       rule->addInputFloat("level.autodeafen.startpos.start", prefix + "start", 0.f, 99.f, "%.0f%%")
                                           ->setDescription();
                                       rule->addInputFloat("level.autodeafen.startpos.deafen", prefix + "deafen", 1.f, 99.f, "%.0f%%")
                                           ->setDescription();
                                   });
                           }
                       });
                   options->addToggle("level.autodeafen.include-practice")->setDescription();
               });

            // Keep the chord controls adjacent to Auto Deafen in the main list.
            s_chordLabelComponent = tab->addLabel("level.autodeafen.chord-label");
            s_chordLabelComponent->setText(fmt::format("Deafen Chord: {}", config::get<std::string>(kChordConfig, "F10")));
            s_chordLabelComponent->setDescription("Use the capture button, press the keys together, and release them to save. Up to five keys are supported.");
            tab->addButton("level.autodeafen.capture")
                ->setDescription(
                    "Click to start capture, hold the desired keys together, then release all keys to save. Escape cancels."
                )
                ->callback([] { beginChordCapture(); });

            if (!s_chordCaptureListenerAdded) {
                s_chordCaptureListenerAdded = true;
                keybinds::Manager::get()->registerGlobalListener([](keybinds::KeyEvent event) {
                    if (!s_isCapturingChord) return false;
                    if (event.props.key == keybinds::Keys::Escape) {
                        if (event.down) {
                            s_isCapturingChord = false;
                            s_recordedChord.clear();
                            s_pressedChord.clear();
                            geode::Notification::create("Chord recording cancelled", geode::NotificationIcon::Info)->show();
                        }
                        return true;
                    }
                    if (event.props.key == keybinds::Keys::MouseLeft ||
                        event.props.key == keybinds::Keys::MouseRight ||
                        event.props.key == keybinds::Keys::MouseMiddle ||
                        event.props.key == keybinds::Keys::MouseButton4 ||
                        event.props.key == keybinds::Keys::MouseButton5 ||
                        event.props.key == keybinds::Keys::Unknown ||
                        event.props.key == keybinds::Keys::None) {
                        return true;
                    }
                    if (event.down) {
                        if (s_pressedChord.contains(event.props.key)) return true;
#ifdef GEODE_IS_WINDOWS
                        if (keyToVK(event.props.key) == 0) return true;
#endif
                        if (std::find(s_recordedChord.begin(), s_recordedChord.end(), event.props.key) == s_recordedChord.end()) {
                            if (s_recordedChord.size() >= kMaxChordKeys) {
                                s_isCapturingChord = false;
                                s_recordedChord.clear();
                                s_pressedChord.clear();
                                geode::Notification::create("Chord limit is five keys; capture cancelled.", geode::NotificationIcon::Error)->show();
                                return true;
                            }
                            s_recordedChord.push_back(event.props.key);
                        }
                        s_pressedChord.insert(event.props.key);
                    } else {
                        s_pressedChord.erase(event.props.key);
                        if (s_pressedChord.empty() && !s_recordedChord.empty()) saveCapturedChord();
                    }
                    return true;
                });
            }
        }

        [[nodiscard]] const char* getId() const override { return "Auto Deafen"; }
    };

    REGISTER_HACK(AutoDeafen)

    class $modify(AutoDeafenPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.autodeafen.toggle")

        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            // A level can be replaced without going through onQuit/resetLevel.
            // Undo the synthetic shortcut before clearing the session state so
            // a scene transition cannot leave the user deafened.
            if (s_isDeafened) triggerDeafenShortcut();
            s_isDeafened = false;
            s_deathsThisLevel = 0;
            s_countedDeathThisAttempt = false;
            s_blockDeafenUntilAttemptReset = false;
            return PlayLayer::init(level, useReplay, dontCreateObjects);
        }

        void destroyPlayer(PlayerObject* player, GameObject* cause) override {
            bool const fatalDeath = player && !m_hasCompletedLevel;
            // Handle the collision before Geometry Dash starts its death
            // animation/retry flow. Do not gate this on the per-attempt
            // counter: noclip can set that counter before a later real death.
            if (fatalDeath && s_isDeafened) {
                s_blockDeafenUntilAttemptReset = true;
                s_isDeafened = false;
                triggerDeafenShortcut();
            }

            if (!config::get<bool>("player.noclip", false) && !m_hasCompletedLevel &&
                !s_countedDeathThisAttempt && player) {
                ++s_deathsThisLevel;
                s_countedDeathThisAttempt = true;
            }
            PlayLayer::destroyPlayer(player, cause);
        }

        void postUpdate(float dt) override {
            PlayLayer::postUpdate(dt);
            bool const allowPractice = config::get<bool>("level.autodeafen.include-practice", false);
            bool const enabled = config::get<bool>("level.autodeafen.toggle", false);
            if (!enabled && s_isDeafened) {
                s_isDeafened = false;
                triggerDeafenShortcut();
            }
            bool const useDeathLimit = config::get<bool>("level.autodeafen.death-limit-enabled", false);
            int const maxDeaths = std::clamp(config::get<int>("level.autodeafen.max-deaths", 0), 0, 999);
            bool const withinDeathLimit = s_deathsThisLevel <= maxDeaths;
            bool const noclipActive = config::get<bool>("player.noclip", false);

            // A configured cap applies to every Auto Deafen route. Noclip does
            // not produce ordinary player deaths, so it must have this cap
            // enabled and use the per-attempt count reported by Noclip.cpp.
            bool const deathEligible = (!useDeathLimit || withinDeathLimit) &&
                (!noclipActive || (useDeathLimit && withinDeathLimit));
            bool const mayTrigger = enabled && deathEligible && !s_isDeafened &&
                !s_blockDeafenUntilAttemptReset &&
                (!m_isPracticeMode || allowPractice) && !m_hasCompletedLevel;
            if (mayTrigger) {
                auto threshold = configuredStartPosThreshold(this);
                if (!threshold) return;
                double const percent = this->getCurrentPercent();
                bool const standardTrigger = percent >= *threshold;
                double const deathLimitPercent = std::clamp(
                    static_cast<double>(config::get<float>("level.autodeafen.death-limit-percent", 50.f)),
                    1.0, 99.0
                );
                // StartPos rules define the earliest valid progress point for
                // that run. The separate death-limit percentage may delay it,
                // but must never bypass a matching StartPos rule.
                bool const deathLimitedTrigger = useDeathLimit &&
                    percent >= std::max(*threshold, deathLimitPercent);
                if (standardTrigger || deathLimitedTrigger) {
                    s_isDeafened = true;
                    triggerDeafenShortcut();
                }
            }
        }

        void resetLevel() override {
            if (s_isDeafened) {
                s_isDeafened = false;
                triggerDeafenShortcut();
            }
            PlayLayer::resetLevel();
            s_countedDeathThisAttempt = false;
            s_blockDeafenUntilAttemptReset = false;
        }

        void onQuit() {
            if (s_isDeafened) {
                s_isDeafened = false;
                triggerDeafenShortcut();
            }
            PlayLayer::onQuit();
        }
    };
}
