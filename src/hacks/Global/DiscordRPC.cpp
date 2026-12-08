#include <Geode/platform/cplatform.h>
#ifdef GEODE_IS_DESKTOP
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/input-text.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>
#include <modules/labels/variables.hpp>

#include <discord-rpc.hpp>
#include <rift.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>

namespace reverb::hacks::Global {
    static std::chrono::time_point<std::chrono::steady_clock> s_lastDiscordUpdate;
    static geode::utils::StringMap<std::unique_ptr<rift::Script>> s_discordScripts;
    static time_t s_startTimestamp, s_levelTimestamp;
    static bool s_discordInitialized = false;

    class $hack(DiscordRPC) {
        constexpr static auto DEFAULT_CLIENT_ID = "1212016614325624852";

        enum class GameState {
            Menu,
            Editor,
            Level,
            Platformer
        };

        static GameState getGameState() {
            if (auto* pl = utils::get<PlayLayer>())
                return pl->m_isPlatformer ? GameState::Platformer : GameState::Level;
            if (auto* ed = utils::get<LevelEditorLayer>())
                return GameState::Editor;
            return GameState::Menu;
        }

        static void refreshPresence() {
            auto gameState = getGameState();
            auto getScript = [gameState](const std::string& key, bool addPrefix = true) -> rift::Script* {
                static auto nullScript = rift::compile("").unwrap(); // Script that returns empty string
                std::string_view keyStr;
                if (addPrefix) {
                    switch (gameState) {
                        case GameState::Menu: keyStr = "menu.";
                            break;
                        case GameState::Editor: keyStr = "editor.";
                            break;
                        case GameState::Level: keyStr = "level.";
                            break;
                        case GameState::Platformer: keyStr = "plat.";
                            break;
                    }
                }
                auto it = s_discordScripts.find(fmt::format("{}{}", keyStr, key));
                return it != s_discordScripts.end() ? it->second.get() : nullScript.get();
            };

            auto& varManager = labels::VariableManager::get();
            varManager.refetch(); // collect all variables
            const auto& vars = varManager.getVariables();
            auto& presence = discord::RPCManager::get().getPresence();
            presence
                .setState(getScript("state")->run(vars).unwrapOrDefault())
                .setDetails(getScript("details")->run(vars).unwrapOrDefault())
                .setLargeImageKey(getScript("largeimage")->run(vars).unwrapOrDefault())
                .setLargeImageText(getScript("largeimage.text")->run(vars).unwrapOrDefault())
                .setSmallImageKey(getScript("smallimage")->run(vars).unwrapOrDefault())
                .setSmallImageText(getScript("smallimage.text")->run(vars).unwrapOrDefault())
                .setButton1(getScript("button1.text", false)->run(vars).unwrapOrDefault(),
                            getScript("button1.url", false)->run(vars).unwrapOrDefault(),
                            config::get<bool>("global.discordrpc.button1.enabled", false))
                .setButton2(getScript("button2.text", false)->run(vars).unwrapOrDefault(),
                            getScript("button2.url", false)->run(vars).unwrapOrDefault(),
                            config::get<bool>("global.discordrpc.button2.enabled", false));

            // Time mode
            switch (config::get<int>("global.discordrpc.timemode", 1)) {
                default: break;
                case 1: { // Total playtime
                    presence.setStartTimestamp(s_startTimestamp);
                } break;
                case 2: if (gameState != GameState::Menu) { // Level playtime
                    presence.setStartTimestamp(s_levelTimestamp);
                } break;
                case 3: { // Total+Level playtime
                    presence.setStartTimestamp(gameState == GameState::Menu ? s_startTimestamp : s_levelTimestamp);
                } break;
            }

            presence.refresh();
        }

        static void toggleRPC(bool enabled) {
            if (enabled) refreshPresence();
            else discord::RPCManager::get().clearPresence();
        }

        static void initializeDiscord() {
            if (s_discordInitialized) {
                discord::RPCManager::get().shutdown();
                s_discordInitialized = false;
            }

            geode::log::info("Initializing Discord RPC");
            discord::RPCManager::get()
                .setClientID(config::get<std::string>("global.discordrpc.clientid", DEFAULT_CLIENT_ID))
                .onReady([](auto& user) {
                    geode::log::info("Discord RPC ready: {}", user.username);
                })
                .onErrored([](auto code, auto message) {
                    geode::log::error("Discord RPC error: {} ({})", message, code);
                })
                .initialize();

            s_discordInitialized = true;
        }

        static void compileScript(const std::string& name) {
            auto res = rift::compile(config::get<std::string>("global.discordrpc." + name, ""));
            if (res.isOk()) {
                s_discordScripts[name] = std::move(res.unwrap());
            }
        }

        static void recompileScripts() {
            // Delete all scripts
            s_discordScripts.clear();

            // Compile all scripts
            // Menu
            compileScript("menu.state");
            compileScript("menu.details");
            compileScript("menu.largeimage");
            compileScript("menu.largeimage.text");
            compileScript("menu.smallimage");
            compileScript("menu.smallimage.text");

            // Editor
            compileScript("editor.state");
            compileScript("editor.details");
            compileScript("editor.largeimage");
            compileScript("editor.largeimage.text");
            compileScript("editor.smallimage");
            compileScript("editor.smallimage.text");

            // Normal level
            compileScript("level.state");
            compileScript("level.details");
            compileScript("level.largeimage");
            compileScript("level.largeimage.text");
            compileScript("level.smallimage");
            compileScript("level.smallimage.text");

            // Platformer level
            compileScript("plat.state");
            compileScript("plat.details");
            compileScript("plat.largeimage");
            compileScript("plat.largeimage.text");
            compileScript("plat.smallimage");
            compileScript("plat.smallimage.text");

            // Buttons
            compileScript("button1.text");
            compileScript("button2.text");
            compileScript("button1.url");
            compileScript("button2.url");
        }

        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.global");

            config::setIfEmpty<std::string>("global.discordrpc.clientid", DEFAULT_CLIENT_ID);
            config::setIfEmpty("global.discordrpc.interval", 250.0f);
            config::setIfEmpty("global.discordrpc.preset-index", 0);
            config::setIfEmpty("global.discordrpc.timemode", 1);

            s_startTimestamp = std::time(nullptr);
            s_levelTimestamp = std::time(nullptr);

            // Setting default scripts:
            {
                // Menu
                config::setIfEmpty<std::string_view>("global.discordrpc.menu.details", "Browsing menus");
                config::setIfEmpty<std::string_view>("global.discordrpc.menu.state", "");
                config::setIfEmpty<std::string_view>("global.discordrpc.menu.largeimage", "circle");
                config::setIfEmpty<std::string_view>("global.discordrpc.menu.largeimage.text", "Geometry Dash ({username})");
                config::setIfEmpty<std::string_view>("global.discordrpc.menu.smallimage", "");
                config::setIfEmpty<std::string_view>("global.discordrpc.menu.smallimage.text", "");

                // Editor
                config::setIfEmpty<std::string_view>("global.discordrpc.editor.details", "Working on \"{levelName}\"");
                config::setIfEmpty<std::string_view>("global.discordrpc.editor.state", "{objects} objects");
                config::setIfEmpty<std::string_view>("global.discordrpc.editor.largeimage", "circle");
                config::setIfEmpty<std::string_view>("global.discordrpc.editor.largeimage.text", "Geometry Dash ({username})");
                config::setIfEmpty<std::string_view>("global.discordrpc.editor.smallimage", "editor");
                config::setIfEmpty<std::string_view>("global.discordrpc.editor.smallimage.text", "Editing a level");

                // Normal level
                config::setIfEmpty<std::string_view>("global.discordrpc.level.details", "{levelName} by {author}");
                config::setIfEmpty<std::string_view>("global.discordrpc.level.state", "Progress: {progress}% (Best {best}%)");
                config::setIfEmpty<std::string_view>("global.discordrpc.level.largeimage", "circle");
                config::setIfEmpty<std::string_view>("global.discordrpc.level.largeimage.text", "Geometry Dash ({username})");
                config::setIfEmpty<std::string_view>("global.discordrpc.level.smallimage", "{difficultyKey}");
                config::setIfEmpty<std::string_view>("global.discordrpc.level.smallimage.text", "{levelStars}{starEmoji} (ID: {levelID})");

                // Platformer level
                config::setIfEmpty<std::string_view>("global.discordrpc.plat.details", "{levelName} by {author}");
                config::setIfEmpty<std::string_view>("global.discordrpc.plat.state", "Current time: {levelTime} s.");
                config::setIfEmpty<std::string_view>("global.discordrpc.plat.largeimage", "circle");
                config::setIfEmpty<std::string_view>("global.discordrpc.plat.largeimage.text", "Geometry Dash ({username})");
                config::setIfEmpty<std::string_view>("global.discordrpc.plat.smallimage", "{difficultyKey}");
                config::setIfEmpty<std::string_view>("global.discordrpc.plat.smallimage.text", "{levelStars}{moonEmoji} (ID: {levelID})");

                // Buttons
                config::setIfEmpty("global.discordrpc.button1.enabled", false);
                config::setIfEmpty<std::string_view>("global.discordrpc.button1.text", "Button 1");
                config::setIfEmpty<std::string_view>("global.discordrpc.button1.url", "");
                config::setIfEmpty("global.discordrpc.button2.enabled", false);
                config::setIfEmpty<std::string_view>("global.discordrpc.button2.text", "Button 2");
                config::setIfEmpty<std::string_view>("global.discordrpc.button2.url", "");
            }

            initializeDiscord();
            recompileScripts();

            tab->addToggle("global.discordrpc")
               ->handleKeybinds()
               ->callback([this](bool enabled) { toggleRPC(enabled); })
               ->setDescription()
               ->addOptions([this](auto opt) {
                   auto presetCombo = opt->addCombo("global.discordrpc.preset", "global.discordrpc.preset-index", {
                       i18n::get_("global.discordrpc.preset.0"),
                       i18n::get_("global.discordrpc.preset.1"),
                       i18n::get_("global.discordrpc.preset.2"),
                       i18n::get_("global.discordrpc.preset.3")
                   }, config::get<int>("global.discordrpc.preset-index", 0));
                   presetCombo->setDescription(i18n::get("global.discordrpc.preset.desc"));
                   presetCombo->disableSaving();
                   presetCombo->callback([this](int preset) {
                          struct PresenceText { std::string_view menuDetails, editorDetails, editorState, levelDetails, levelState, platformerDetails, platformerState; };
                          static constexpr std::array<PresenceText, 4> presets = {{
                              {"Browsing menus", "Working on \"{levelName}\"", "{objects} objects", "{levelName} by {author}", "Progress: {progress}% (Best {best}%)", "{levelName} by {author}", "Current time: {levelTime} s."},
                              {"Playing Geometry Dash", "Creating in Geometry Dash", "", "Playing Geometry Dash", "", "Playing Geometry Dash", ""},
                              {"Browsing levels", "Editing {levelName}", "{objects} objects", "{levelName} by {author}", "{progress}% complete | best {best}%", "{levelName} by {author}", "{levelTime} s elapsed"},
                              {"Reverb", "Building {levelName}", "{objects} objects in editor", "Playing a test of {levelName}", "{progress}% complete", "Testing {levelName}", "{levelTime} s elapsed"}
                          }};
                          if (preset < 0 || preset >= static_cast<int>(presets.size())) return;
                          auto const& text = presets[static_cast<size_t>(preset)];
                          auto setText = [](std::string const& key, std::string_view value) {
                              config::set("global.discordrpc." + key, std::string(value));
                          };
                          setText("menu.details", text.menuDetails);
                          setText("editor.details", text.editorDetails);
                          setText("editor.state", text.editorState);
                          setText("level.details", text.levelDetails);
                          setText("level.state", text.levelState);
                          setText("plat.details", text.platformerDetails);
                          setText("plat.state", text.platformerState);
                          recompileScripts();
                          if (config::get<bool>("global.discordrpc", false)) refreshPresence();
                   });

                   auto clientId = opt->addInputText("global.discordrpc.client-id", "global.discordrpc.clientid");
                   clientId->setDescription(i18n::get("global.discordrpc.client-id.desc"))
                      ->callback([this, clientId](std::string value) {
                          bool const valid = value.size() >= 15 && value.size() <= 22 &&
                              std::ranges::all_of(value, [](unsigned char ch) { return std::isdigit(ch) != 0; });
                          if (!valid) {
                              clientId->setValue(DEFAULT_CLIENT_ID);
                              config::set("global.discordrpc.clientid", std::string(DEFAULT_CLIENT_ID));
                              geode::Notification::create(i18n::get("global.discordrpc.client-id.invalid"), geode::NotificationIcon::Warning)->show();
                              return;
                          }
                          initializeDiscord();
                          if (config::get<bool>("global.discordrpc", false)) toggleRPC(true);
                      });

                   opt->addInputFloat("global.discordrpc.update-rate", "global.discordrpc.interval", 100, 60000, "%.0f ms")
                      ->setDescription()
                      ->callback([](float value) {
                          config::set("global.discordrpc.interval", std::clamp(value, 100.f, 60000.f));
                      });
                   opt->addCombo(
                       "global.discordrpc.time-mode", "global.discordrpc.timemode",
                       {
                           i18n::get_("global.discordrpc.time-mode.0"),
                           i18n::get_("global.discordrpc.time-mode.1"),
                           i18n::get_("global.discordrpc.time-mode.2"),
                           i18n::get_("global.discordrpc.time-mode.3")
                       },
                       config::get<int>("global.discordrpc.timemode", 1)
                   )->setDescription();

                   #define ADD_SCRIPT(name, id) opt->addInputText(name, "global.discordrpc." id)->callback([this](auto){ compileScript(id); })

                   opt->addLabel("global.discordrpc.menus");
                   ADD_SCRIPT("global.discordrpc.menu.details", "menu.details");
                   ADD_SCRIPT("global.discordrpc.menu.state", "menu.state");
                   ADD_SCRIPT("global.discordrpc.menu.large-image", "menu.largeimage");
                   ADD_SCRIPT("global.discordrpc.menu.large-text", "menu.largeimage.text");
                   ADD_SCRIPT("global.discordrpc.menu.small-image", "menu.smallimage");
                   ADD_SCRIPT("global.discordrpc.menu.small-text", "menu.smallimage.text");

                   opt->addLabel("global.discordrpc.editor");
                   ADD_SCRIPT("global.discordrpc.editor.details", "editor.details");
                   ADD_SCRIPT("global.discordrpc.editor.state", "editor.state");
                   ADD_SCRIPT("global.discordrpc.editor.large-image", "editor.largeimage");
                   ADD_SCRIPT("global.discordrpc.editor.large-text", "editor.largeimage.text");
                   ADD_SCRIPT("global.discordrpc.editor.small-image", "editor.smallimage");
                   ADD_SCRIPT("global.discordrpc.editor.small-text", "editor.smallimage.text");

                   opt->addLabel("global.discordrpc.levels");
                   ADD_SCRIPT("global.discordrpc.level.details", "level.details");
                   ADD_SCRIPT("global.discordrpc.level.state", "level.state");
                   ADD_SCRIPT("global.discordrpc.level.large-image", "level.largeimage");
                   ADD_SCRIPT("global.discordrpc.level.large-text", "level.largeimage.text");
                   ADD_SCRIPT("global.discordrpc.level.small-image", "level.smallimage");
                   ADD_SCRIPT("global.discordrpc.level.small-text", "level.smallimage.text");

                   opt->addLabel("global.discordrpc.platformer");
                   ADD_SCRIPT("global.discordrpc.platformer.details", "plat.details");
                   ADD_SCRIPT("global.discordrpc.platformer.state", "plat.state");
                   ADD_SCRIPT("global.discordrpc.platformer.large-image", "plat.largeimage");
                   ADD_SCRIPT("global.discordrpc.platformer.large-text", "plat.largeimage.text");
                   ADD_SCRIPT("global.discordrpc.platformer.small-image", "plat.smallimage");
                   ADD_SCRIPT("global.discordrpc.platformer.small-text", "plat.smallimage.text");

                   opt->addLabel("global.discordrpc.buttons");
                   opt->addToggle("global.discordrpc.buttons.1", "global.discordrpc.button1.enabled")
                      ->addOptions([this](auto opt) {
                          ADD_SCRIPT("global.discordrpc.buttons.text", "button1.text");
                          ADD_SCRIPT("global.discordrpc.buttons.url", "button1.url");
                      });
                   opt->addToggle("global.discordrpc.buttons.2", "global.discordrpc.button2.enabled")
                      ->addOptions([this](auto opt) {
                          ADD_SCRIPT("global.discordrpc.buttons.text", "button2.text");
                          ADD_SCRIPT("global.discordrpc.buttons.url", "button2.url");
                      });
               });
        }

        void update() override {
            if (!config::get<"global.discordrpc", bool>(false)) return;
            auto interval = std::max(1000.0, config::get<"global.discordrpc.interval", double>(1000.0f));
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_lastDiscordUpdate).count();
            if (static_cast<float>(elapsed) >= interval) {
                refreshPresence();
                s_lastDiscordUpdate = now;
            }
        }

        float updateInterval() const override { return 0.25f; }

        [[nodiscard]] const char* getId() const override { return "Discord RPC"; }
    };

    REGISTER_HACK(DiscordRPC);

    class $modify(DiscordRPCGJBGLHook, GJBaseGameLayer) {
        bool init() override {
            if (!GJBaseGameLayer::init()) return false;
            s_levelTimestamp = std::time(nullptr);
            return true;
        }
    };
}
#endif
