#include <Geode/loader/Setting.hpp>
#include <Geode/loader/Loader.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/binding/AppDelegate.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/ui/PopupManager.hpp>
#include <algorithm>
#include <cctype>
#include <array>
#include <iterator>
#include <unordered_set>
#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <memory>
#include <functional>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui-cocos.hpp>
#include <modules/config/config.hpp>
#include <modules/hack/hack.hpp>
#include <modules/keybinds/manager.hpp>

#include <modules/gui/float-button.hpp>
#include <modules/gui/blur/blur.hpp>

#include <AdvancedLabel.hpp>
#include <modules/gui/cocos/cocos.hpp>
#include <modules/gui/theming/manager.hpp>

#include <modules/i18n/DownloadPopup.hpp>
#include <modules/i18n/translations.hpp>
#include <modules/updater/updater.hpp>

#include <modules/gui/components/button.hpp>
#include <modules/gui/components/color.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/input-text.hpp>
#include <modules/gui/components/label.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/components/float-toggle.hpp>
#include <modules/gui/imgui/animation/easing.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/imgui/layouts/tabbed.hpp>

using namespace reverb;

static bool s_isInitialized = false;
static bool s_settingsImportPromptQueued = false;

// ---------------------------------------------------------------------------
// Reverb settings export / import
//
// Export writes the whole config plus the active theme and every custom theme.
// Import makes the importer's settings match the file exactly: values in the
// file are applied, and settings the exporter never changed go back to their
// defaults. The old import skipped any setting the importer had never touched
// and left the importer's own toggles on, then wrote values behind the cached
// on/off states, so features ended up half on, which is what showed up as
// random modules enabling and lag after importing someone else's file.
// ---------------------------------------------------------------------------
namespace reverb::hacks::Labels {
    void reloadLabelsFromConfig(); // Labels.cpp
}

namespace settings_transfer {
    constexpr int kFormatVersion = 2;

    // Values that belong to this computer or this install rather than to the
    // player's setup: one-time upgrade markers, window positions measured for
    // this screen, list indexes that depend on what is installed locally.
    bool isLocalOnlySetting(std::string_view key) {
        static constexpr std::array<std::string_view, 9> exact = {
            "windows", "themeIndex", "fontIndex", "language.index", "profileName",
            "reverb.profile-name", "reverb.manage-theme-index",
            "menu.lastAutoSortedVersion", "menu.lastAutoSortedLayoutRevision",
        };
        if (std::ranges::find(exact, key) != exact.end()) return true;

        std::string lower(key);
        std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower.find("migration") != std::string::npos) return true;

        // Upgrade markers carry a version tag: ".v622", "-v110", "-v618-fix1"
        // or a camel-case "...RefreshV2". Real settings never do.
        for (size_t i = 1; i + 1 < key.size(); ++i) {
            bool const isTag = (key[i] == 'v' && (key[i - 1] == '.' || key[i - 1] == '-' || key[i - 1] == '_')) ||
                (key[i] == 'V' && std::islower(static_cast<unsigned char>(key[i - 1])));
            if (isTag && std::isdigit(static_cast<unsigned char>(key[i + 1]))) return true;
        }
        return false;
    }

    std::filesystem::path customThemeDir() {
        return geode::Mod::get()->getConfigDir() / "themes";
    }

    geode::Result<> exportTo(std::filesystem::path output) {
        if (output.extension() != ".json") output.replace_extension(".json");
        reverb::ui::ThemeManager::get()->saveTheme();
        config::save();

        matjson::Value values = matjson::Value::object();
        for (auto const& entry : config::getStorage()) {
            auto key = entry.getKey();
            if (key && !isLocalOnlySetting(*key)) values.set(*key, entry);
        }

        matjson::Value bundle = matjson::Value::object();
        bundle.set("format", "reverb.settings");
        bundle.set("version", kFormatVersion);
        bundle.set("modVersion", geode::Mod::get()->getVersion().toVString());
        bundle.set("config", values);

        auto theme = geode::utils::file::readJson(geode::Mod::get()->getSaveDir() / "theme.json");
        if (theme.isOk() && theme.unwrap().isObject()) bundle.set("theme", theme.unwrap());

        // Custom themes live as separate files; ship them so a theme created
        // with Custom Themes still exists on the other computer.
        matjson::Value customThemes = matjson::Value::object();
        std::error_code ec;
        for (auto const& file : std::filesystem::directory_iterator(customThemeDir(), ec)) {
            if (!file.is_regular_file(ec) || file.path().extension() != ".json") continue;
            auto parsed = geode::utils::file::readJson(file.path());
            if (parsed.isOk() && parsed.unwrap().isObject())
                customThemes.set(geode::utils::string::pathToString(file.path().filename()), parsed.unwrap());
        }
        if (customThemes.size() > 0) bundle.set("customThemes", customThemes);

        GEODE_UNWRAP(geode::utils::file::writeStringSafe(output, bundle.dump(2)));
        return geode::Ok();
    }

    struct ImportSummary {
        size_t applied = 0;
        size_t resetToDefault = 0;
        size_t skipped = 0;
        size_t customThemes = 0;
        bool theme = false;
    };

    geode::Result<ImportSummary> importFrom(std::filesystem::path const& path) {
        auto parsed = geode::utils::file::readJson(path);
        if (parsed.isErr() || !parsed.unwrap().isObject())
            return geode::Err("This is not a valid Reverb settings file");
        auto const& root = parsed.unwrap();
        auto format = root["format"].as<std::string>();
        bool const isBundle = format.isOk() && format.unwrap() == "reverb.settings";
        // Older exports were either a bundle or the raw config.json itself.
        auto const& values = isBundle ? root["config"] : root;
        if (!values.isObject() || values.size() == 0)
            return geode::Err("The settings file has no settings in it");

        ImportSummary summary;
        auto& storage = config::getStorage();

        // Build the new config in one go so a bad file can't leave it half applied.
        matjson::Value next = matjson::Value::object();
        for (auto const& entry : storage) {
            auto key = entry.getKey();
            if (key && isLocalOnlySetting(*key)) next.set(*key, entry);
        }
        for (auto const& entry : values) {
            auto key = entry.getKey();
            if (!key || isLocalOnlySetting(*key)) continue;
            // A value whose type doesn't match ours (hand-edited or corrupted
            // file) would break the feature reading it; keep ours instead.
            if (storage.contains(*key) && storage[*key].type() != entry.type() &&
                !(storage[*key].isNumber() && entry.isNumber())) {
                next.set(*key, storage[*key]);
                ++summary.skipped;
                continue;
            }
            next.set(*key, entry);
            ++summary.applied;
        }
        for (auto const& entry : storage) {
            auto key = entry.getKey();
            if (key && !next.contains(*key)) ++summary.resetToDefault;
        }

        storage = std::move(next);
        // An import must never leave the menu without a way to open it.
        if (!config::has("menu.toggleKey") ||
            config::get<keybinds::KeybindProps>("menu.toggleKey", keybinds::KeybindProps{keybinds::Keys::Tab}).key == keybinds::Keys::None)
            storage.set("menu.toggleKey", keybinds::KeybindProps{keybinds::Keys::Tab});
        config::refreshLiveState();
        keybinds::Manager::get()->reloadFromConfig();
        reverb::hacks::Labels::reloadLabelsFromConfig();

        if (isBundle && root["customThemes"].isObject()) {
            std::error_code ec;
            std::filesystem::create_directories(customThemeDir(), ec);
            for (auto const& themeEntry : root["customThemes"]) {
                auto name = themeEntry.getKey();
                if (!name || !themeEntry.isObject()) continue;
                // Never let a file name from the settings file escape the folder.
                auto fileName = std::filesystem::path(*name).filename();
                if (fileName.empty() || fileName.extension() != ".json") continue;
                if (geode::utils::file::writeStringSafe(customThemeDir() / fileName, themeEntry.dump(2)).isOk())
                    ++summary.customThemes;
            }
        }

        if (isBundle && root["theme"].isObject()) {
            auto temporaryTheme = geode::Mod::get()->getSaveDir() / "theme-import.json";
            auto savedTheme = geode::utils::file::writeStringSafe(temporaryTheme, root["theme"].dump(2));
            if (savedTheme.isOk() && reverb::ui::ThemeManager::get()->loadTheme(temporaryTheme)) {
                reverb::ui::ThemeManager::get()->saveTheme();
                summary.theme = true;
            }
            std::error_code ec;
            std::filesystem::remove(temporaryTheme, ec);
        }

        config::save();
        return geode::Ok(summary);
    }
}
static bool s_initialDisplayModeQueued = false;

static void applyDisplayMode(std::string const& mode) {
    auto* manager = GameManager::sharedState();
    if (!manager || !AppDelegate::get()) return;

    if (mode == "Fullscreen") {
        manager->switchScreenMode(true, false, true, false);
    } else if (mode == "Borderless Classic") {
        manager->switchScreenMode(false, true, true, false);
    } else if (mode == "Windowed") {
        manager->switchScreenMode(false, false, true, false);
    }
}

static std::string normalizeSearchText(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

static bool applySearchToComponent(reverb::ui::Component* component, std::string const& query, bool inheritedMatch = false) {
    auto title = normalizeSearchText(i18n::get(component->getTitle()));
    auto description = normalizeSearchText(i18n::get(component->getDescription()));
    auto id = normalizeSearchText(component->getId());
    bool ownMatch = !query.empty() && (
        title.find(query) != std::string::npos ||
        description.find(query) != std::string::npos ||
        id.find(query) != std::string::npos ||
        utils::matchesStringFuzzy(title, query)
    );

    bool descendantMatch = false;
    if (component->getType() == reverb::ui::ComponentType::Toggle) {
        if (auto* options = static_cast<reverb::ui::ToggleComponent*>(component)->getOptions()) {
            for (auto const& child : options->getComponents()) {
                descendantMatch = applySearchToComponent(child.get(), query, inheritedMatch || ownMatch) || descendantMatch;
            }
        }
    } else if (component->getType() == reverb::ui::ComponentType::FloatToggle) {
        if (auto* options = static_cast<reverb::ui::FloatToggleComponent*>(component)->getOptions()) {
            for (auto const& child : options->getComponents()) {
                descendantMatch = applySearchToComponent(child.get(), query, inheritedMatch || ownMatch) || descendantMatch;
            }
        }
    }

    bool matched = inheritedMatch || ownMatch || descendantMatch;
    if (matched) component->addFlag(reverb::ui::ComponentFlags::SearchedFor);
    else component->removeFlag(reverb::ui::ComponentFlags::SearchedFor);
    return matched;
}

static std::string safeProfileName(std::string value) {
    std::string result;
    result.reserve(std::min<size_t>(value.size(), 48));
    for (unsigned char c : value) {
        if (result.size() >= 48) break;
        if (std::isalnum(c) || c == '-' || c == '_') result.push_back(static_cast<char>(c));
        else if (c == ' ' && !result.empty() && result.back() != '-') result.push_back('-');
    }
    while (!result.empty() && (result.back() == '-' || result.back() == '_')) result.pop_back();
    return result.empty() ? "My-Pro-Setup" : result;
}

struct MenuSettingsSource {
    std::string name;
    std::filesystem::path path;
    bool megaHack = false;
};

static std::vector<MenuSettingsSource> findMenuSettingsSources() {
    std::vector<MenuSettingsSource> sources;

    // Keep migration discovery limited to the menus shown in the import UI.
    // Match their actual IDs/names instead of broad words such as "menu" or
    // "hack", which caused unrelated mods and every one of their JSON files
    // to show up as repeated entries.
    auto identifyMenu = [](std::string const& id, std::string const& name, std::string const& version) -> std::string {
        auto compact = [](std::string value) {
            value = normalizeSearchText(std::move(value));
            value.erase(std::remove_if(value.begin(), value.end(), [](unsigned char c) {
                return !std::isalnum(c);
            }), value.end());
            return value;
        };
        auto const compactId = compact(id);
        auto const compactName = compact(name);
        auto const compactIdentity = compact(id + " " + name);

        if (compactIdentity.find("megahack") != std::string::npos) {
            auto const compactVersion = compact(version);
            for (auto versionNumber : {"9", "8", "7", "6"}) {
                if (compactVersion.find(std::string("v") + versionNumber) != std::string::npos ||
                    compactName.find(std::string("v") + versionNumber) != std::string::npos ||
                    compactId.find(std::string("v") + versionNumber) != std::string::npos) {
                    return std::string("Mega Hack v") + versionNumber;
                }
            }
            return "Mega Hack";
        }
        if (compactIdentity.find("qolmod") != std::string::npos) return "QOLMod";
        if (compactIdentity.find("eclipsemenu") != std::string::npos || compactName == "eclipse" ||
            compactId == "eclipse" || compactId.ends_with(".eclipse")) return "Compatible Menu";
        if (compactIdentity.find("icreate") != std::string::npos) return "iCreate";
        if (compactIdentity.find("prismmenu") != std::string::npos || compactName == "prism") return "Prism Menu";
        if (compactName == "gdhm" || compactId.ends_with(".gdhm") || compactId == "gdhm") return "GDHM";
        if (compactName == "gdh" || compactId.ends_with(".gdh") || compactId == "gdh") return "GDH";
        return {};
    };

    // Keep launch-time discovery deliberately shallow. Walking every JSON file
    // under other mods' save folders can hit large or malformed profile trees
    // while Geometry Dash is still building its first menu. The import action
    // itself can inspect the selected file after the user confirms.
    for (auto* installed : geode::Loader::get()->getAllMods()) {
        if (!installed) continue;
        auto id = std::string(installed->getID());
        auto name = std::string(installed->getMetadata().getName());
        auto const menuName = identifyMenu(id, name, installed->getVersion().toVString());
        if (menuName.empty()) continue;
        bool const megaHack = menuName.starts_with("Mega Hack");
        auto sourceIt = std::find_if(sources.begin(), sources.end(), [&](auto const& source) {
            return source.name == menuName;
        });
        if (sourceIt == sources.end()) {
            sources.push_back({menuName, {}, megaHack});
            sourceIt = std::prev(sources.end());
        }
        if (!sourceIt->path.empty()) continue;

        std::vector<std::filesystem::path> roots = {installed->getSaveDir(), installed->getConfigDir(false)};
        std::vector<std::filesystem::path> candidates;
        for (auto const& root : roots) {
            if (root.empty()) continue;
            if (megaHack) {
                candidates.push_back(root / "v9" / "hackpro.json");
                candidates.push_back(root / "hackpro.json");
            }
            for (auto const* filename : {"saved.json", "settings.json", "config.json", "profiles.json", "profile.json"}) {
                candidates.push_back(root / filename);
            }
        }

        for (auto const& candidate : candidates) {
            std::error_code ec;
            if (!std::filesystem::is_regular_file(candidate, ec)) continue;
            auto size = std::filesystem::file_size(candidate, ec);
            if (ec || size == 0 || size > 4 * 1024 * 1024) continue;
            sourceIt->path = candidate;
            sourceIt->megaHack = megaHack;
            break;
        }
    }

#ifdef GEODE_IS_WINDOWS
    // Also cover standalone Mega Hack installations that are not registered as
    // Geode mods. Its v9 data has a stable filename but may be in either user
    // data root depending on the installer.
    if (auto* localAppData = std::getenv("LOCALAPPDATA")) {
        auto root = std::filesystem::path(localAppData) / "GeometryDash";
        for (auto const& path : {
            root / "geode" / "mods" / "absolllute.megahack" / "v9" / "hackpro.json",
            root / "Mega Hack" / "v9" / "hackpro.json",
            root / "MegaHack" / "v9" / "hackpro.json"
        }) {
            std::error_code ec;
            if (!std::filesystem::is_regular_file(path, ec)) continue;
            auto size = std::filesystem::file_size(path, ec);
            if (ec || size == 0 || size > 4 * 1024 * 1024) continue;
            auto const menuName = identifyMenu("absolllute.megahack", "Mega Hack", "v9");
            auto source = std::find_if(sources.begin(), sources.end(), [&](auto const& item) {
                return item.name == menuName;
            });
            if (source == sources.end()) sources.push_back({menuName, path, true});
            else { source->path = path; source->megaHack = true; }
        }
    }
#endif
    return sources;
}

static size_t importMenuSettings(MenuSettingsSource const& source) {
    if (source.path.empty()) return 0;
    auto result = geode::utils::file::readJson(source.path);
    if (result.isErr() || !result.unwrap().isObject()) return 0;
    auto const& json = result.unwrap();
    size_t imported = 0;

    if (!source.megaHack) {
        auto& current = config::getStorage();
        if (!current.isObject()) return 0;
        std::vector<std::pair<matjson::Value const*, size_t>> pending = {{&json, 0}};
        size_t visited = 0;
        while (!pending.empty() && visited < 50000) {
            auto [node, depth] = pending.back();
            pending.pop_back();
            if (!node || depth > 12 || (!node->isObject() && !node->isArray()) || node->size() == 0) continue;
            for (auto const& entry : *node) {
                if (++visited >= 50000) break;
                auto key = entry.getKey();
                if (key && settings_transfer::isLocalOnlySetting(*key)) {
                    // Eclipse shares key names with us; its window positions
                    // and upgrade markers must not overwrite ours.
                    continue;
                }
                if (key && current.contains(*key) && current[*key].type() == entry.type()) {
                    current.set(*key, entry);
                    config::invalidateFastBool(*key);
                    config::executeCallbacks(*key);
                    ++imported;
                } else if (entry.isObject() || entry.isArray()) {
                    pending.emplace_back(&entry, depth + 1);
                }
            }
        }
        return imported;
    }

    // Mega Hack v9 stores typed values in separate buckets. Import only options
    // with an equivalent Reverb setting, so unknown IDs remain untouched.
    static const std::vector<std::pair<std::string_view, std::string_view>> numericMap = {
        {"DISPLAY/FPS/SPINNER", "global.fpsbypass"},
        {"DISPLAY/PHYSICS_BYPASS/SPINNER", "global.tpsbypass"},
        {"SPEEDHACK/LAYOUT/SPINNER", "global.speedhack"},
        {"LEVEL/AUTO_DEAFEN/DROPDOWN/DEAFEN_AT", "level.autodeafen"},
        {"STATUS/COSMETIC/SCALE", "labels.cheat-indicator.scale"},
        {"STATUS/COSMETIC/OPACITY", "labels.cheat-indicator.opacity"},
        {"LEVEL/AUTO_DEAFEN/DROPDOWN/UNDEAFEN_AT", "level.autodeafen.undeafen"},
        {"LEVEL/NOCLIP_LIMITS/DROPDOWN/ACCURACY_LIMIT", "player.noclip.acclimit"},
        {"LEVEL/RESPAWN_TIME/DROPDOWN/SPINNER", "player.respawndelay"},
        {"LEVEL/AUTO_MUSIC_SYNC/DROPDOWN/THRESHOLD", "level.automusicsync.threshold"},
        {"UNIVERSAL/PITCH_SHIFTER/DROPDOWN/PITCH", "global.pitchshift"},
        {"UNIVERSAL/TRANSITION_CUSTOMISER/DROPDOWN/DURATION", "global.transitionspeed"},
        {"LEVEL/SHOW_HITBOXES/DROPDOWN/STROKE_SIZE", "level.showhitboxes.bordersize"},
        {"LEVEL/SHOW_HITBOXES/DROPDOWN/OPACITY", "level.showhitboxes.fillalpha"},
        {"LEVEL/SHOW_TRAJECTORY/DROPDOWN/THICKNESS", "player.showtrajectory.thickness"},
        {"COSMETIC/TRAIL_CUTTING/DROPDOWN/RATE", "player.trailcutting.rate"}
    };
    auto apply = [&](std::string_view target, matjson::Value value) {
        auto& storage = config::getStorage();
        if (!storage.contains(target) || storage[target].type() != value.type()) return false;
        auto key = std::string(target);
        storage.set(key, std::move(value));
        // Bool reads are cached; without this the feature keeps its old state.
        config::invalidateFastBool(key);
        config::executeCallbacks(key);
        ++imported;
        return true;
    };

    auto const& decimals = json["V_DECIMAL"];
    if (decimals.isObject()) for (auto const& entry : decimals) {
        auto key = entry.getKey();
        if (!key || entry.type() != matjson::Type::Number) continue;
        auto mapped = std::find_if(numericMap.begin(), numericMap.end(), [&](auto const& item) { return item.first == *key; });
        if (mapped == numericMap.end()) continue;
        auto value = entry.as<double>();
        if (value.isErr()) continue;
        auto number = std::clamp(value.unwrap(), 0.0, 100000.0);
        if (mapped->second == "global.speedhack") number = std::clamp(number, 0.0001, 1000.0);
        else if (mapped->second == "level.autodeafen" || mapped->second == "level.autodeafen.undeafen") number = std::clamp(number, 0.0, 100.0);
        else if (mapped->second == "player.noclip.acclimit") number = std::clamp(number, 0.0, 100.0);
        else if (mapped->second == "labels.cheat-indicator.scale") number = std::clamp(number, 0.1, 2.0);
        else if (mapped->second == "labels.cheat-indicator.opacity") number = std::clamp(number, 0.0, 1.0);
        apply(mapped->second, matjson::Value(number));
    }

    static const std::vector<std::pair<std::string_view, std::string_view>> profileMap = {
        {"COSMETIC/HACK_NO_END_SHAKE", "level.noendshake"},
        {"COSMETIC/HACK_WAVE_TRAIL_ON_DEATH", "player.wavetrailondeath"},
        {"COSMETIC/HACK_NO_WAVE_TRAIL_BEHIND", "player.nowavetrailbehind"},
        {"BYPASS/HACK_UNLOCK_ICONS", "bypass.unlockicons"},
        {"BYPASS/HACK_UNLOCK_SHOPS", "bypass.unlockshops"},
        {"BYPASS/HACK_UNLOCK_VAULTS", "bypass.unlockvaults"},
        {"COSMETIC/HACK_NO_DEATH_EFFECT", "player.nodeatheffect"},
        {"COSMETIC/HACK_NO_PULSE", "level.nopulse"},
        {"COSMETIC/HACK_NO_SHAKE", "level.noshake"},
        {"COSMETIC/HACK_SOLID_WAVE_TRAIL", "player.solidwavetrail"},
        {"DISPLAY/HACK_FRAME_EXTRAPOLATION", "global.frame-extrapolation"},
        {"LEVEL/SMART_STARTPOS/HACK_SMART_STARTPOS", "level.smartstartpos"},
        {"LEVEL/RANDOM_SEED/DROPDOWN/HACK_LOCK_VARIANCE", "level.randomseed"},
        {"LEVEL/SHOW_HITBOXES_ON_DEATH/HACK_SHOW_HITBOXES_ON_DEATH", "level.showhitboxes.ondeath"},
        {"LEVEL/STARTPOS_SWITCHER/HACK_STARTPOS_SWITCHER", "level.startpos_switcher"},
        {"UNIVERSAL/HACK_FAST_CHESTS", "bypass.fastchests"},
        {"COSMETIC/HACK_NO_GLOW", "level.noglow"},
        {"COSMETIC/HACK_NO_RESPAWN_FLASH", "player.norespawnflash"},
        {"CREATOR/HACK_NO_C_MARK", "creator.nodeathx"},
        {"CREATOR/HACK_VERIFY_HACK", "creator.verifyhack"},
        {"LEVEL/HACK_PRACTICE_BUG_FIX", "level.practicefix"},
        {"LEVEL/HACK_PRACTICE_MUSIC", "bypass.practicemusic"},
        {"SPEEDHACK/HACK_SPEEDHACK_AUDIO", "global.audiospeed.toggle"},
        {"UNIVERSAL/HACK_ALLOW_LOW_VOLUME", "bypass.allowlowvolume"},
        {"UNIVERSAL/HACK_NO_TRANSITION", "global.notransition"}
    };
    auto activeNameResult = json["PROFILE"].asString();
    std::string activeName = activeNameResult.isOk() ? activeNameResult.unwrap() : "DEFAULT";
    auto const& profile = json["PROFILES"][activeName];
    std::unordered_set<std::string> enabled;
    if (profile.isArray()) for (auto const& value : profile) {
        auto path = value.asString();
        if (path.isOk()) enabled.emplace(path.unwrap());
    }
    // Profiles are snapshots, so clear mapped features first; otherwise a
    // previously enabled Reverb option would remain on when absent in source.
    for (auto const& [_, target] : profileMap) apply(target, matjson::Value(false));
    apply("level.randomseed.constantseed", matjson::Value(false));
    for (auto const& [path, target] : profileMap) {
        if (!enabled.contains(std::string(path))) continue;
        apply(target, matjson::Value(true));
        if (path == "LEVEL/RANDOM_SEED/DROPDOWN/HACK_LOCK_VARIANCE")
            apply("level.randomseed.constantseed", matjson::Value(true));
    }

    // Import explicit boolean options when the local config has the same key.
    static const std::vector<std::pair<std::string_view, std::string_view>> booleanMap = {
        {"LEVEL/NOCLIP/DROPDOWN/PLAYER_1", "player.noclip.p1"},
        {"LEVEL/NOCLIP/DROPDOWN/PLAYER_2", "player.noclip.p2"},
        {"LEVEL/NOCLIP/DROPDOWN/TINT/CHECKBOX", "player.noclip.tint"},
        {"LEVEL/AUTO_DEAFEN/DROPDOWN/DEAFEN_IN_PRACTICE", "level.autodeafen.include-practice"},
        {"LEVEL/AUTO_DEAFEN/DROPDOWN/DEAFEN_WITH_STARTPOS", "level.autodeafen.startpos.enabled"},
        {"LEVEL/AUTO_DEAFEN/DROPDOWN/UNDEAFEN_ON_PAUSE", "level.autodeafen.undeafen-pause"},
        {"LEVEL/NOCLIP_LIMITS/DROPDOWN/ACCURACY_LIMIT_ON", "player.noclip.limits.accuracy"},
        {"LEVEL/NOCLIP_LIMITS/DROPDOWN/DEATH_LIMIT_ON", "player.noclip.limits.deaths"},
        {"LEVEL/NO_COLLISION/DROPDOWN/HAZARDS", "level.allpassable.hazards"},
        {"LEVEL/NO_COLLISION/DROPDOWN/SLOPES", "level.allpassable.slopes"},
        {"LEVEL/NO_COLLISION/DROPDOWN/SOLIDS", "level.allpassable.solids"},
        {"LEVEL/NO_COLLISION/DROPDOWN/SPECIALS", "level.allpassable.other"}
    };
    auto const& booleans = json["V_BOOL"];
    if (booleans.isObject()) for (auto const& entry : booleans) {
        auto key = entry.getKey();
        if (!key || entry.type() != matjson::Type::Bool) continue;
        auto mapped = std::find_if(booleanMap.begin(), booleanMap.end(), [&](auto const& item) { return item.first == *key; });
        if (mapped != booleanMap.end()) apply(mapped->second, entry);
    }

    static const std::vector<std::pair<std::string_view, std::string_view>> integerMap = {
        {"LEVEL/NOCLIP_LIMITS/DROPDOWN/DEATHS_LIMIT", "player.noclip.deathlimit"},
        {"LEVEL/RANDOM_SEED/DROPDOWN/SEED", "level.randomseed.seed"},
        {"LEVEL/AUTO_MUSIC_SYNC/DROPDOWN/THRESHOLD", "level.automusicsync.threshold"},
        {"LEVEL/SHOW_HITBOXES_TRAIL/DROPDOWN/MAX_DRAW", "level.showhitboxes.traillength"}
    };
    auto const& integers = json["V_INT"];
    if (integers.isObject()) for (auto const& entry : integers) {
        auto key = entry.getKey();
        if (!key || entry.type() != matjson::Type::Number) continue;
        auto mapped = std::find_if(integerMap.begin(), integerMap.end(), [&](auto const& item) { return item.first == *key; });
        if (mapped == integerMap.end()) continue;
        auto value = entry.as<int>();
        if (value.isErr()) continue;
        int number = std::clamp(value.unwrap(), 0, 100000);
        if (mapped->second == "player.noclip.deathlimit") number = std::clamp(number, 0, 1000);
        apply(mapped->second, matjson::Value(number));
    }

    static const std::vector<std::pair<std::string_view, std::string_view>> stringMap = {
        {"STATUS/MESSAGE/DROPDOWN/MESSAGE", "labels.message"}
    };
    auto const& strings = json["V_STRING"];
    if (strings.isObject()) for (auto const& entry : strings) {
        auto key = entry.getKey();
        if (!key || entry.type() != matjson::Type::String) continue;
        auto mapped = std::find_if(stringMap.begin(), stringMap.end(), [&](auto const& item) { return item.first == *key; });
        if (mapped != stringMap.end()) apply(mapped->second, entry);
    }
    return imported;
}

static void promptForMenuSettingsImport() {
    constexpr std::string_view marker = "migration.settings-import-v6.1.1";
    if (config::get<bool>(marker, false) || s_settingsImportPromptQueued) return;

    auto sources = findMenuSettingsSources();
    if (sources.empty()) {
        geode::log::info("Settings import check: no compatible menu settings file found; will retry on the next menu entry");
        return;
    }

    geode::log::info("Queueing first-run settings import prompt for {} source(s)", sources.size());
    std::string names;
    for (auto const& source : sources) {
        geode::log::info("Settings import source detected: {} ({})", source.name, source.path.string());
        if (!names.empty()) names += ", ";
        names += source.name;
    }

    auto popup = geode::PopupManager::get().quickPopup(
        "Import Settings",
        fmt::format("Detected {}. Reverb will copy matching settings, including supported Mega Hack profile toggles and values. Other menu settings are matched against compatible Reverb options. Only matched settings will change.", names),
        "Skip", "Copy Settings",
        [sources = std::move(sources)](auto*, bool copySettings) {
            if (copySettings) {
                size_t total = 0;
                bool hasFile = false;
                for (auto const& source : sources) total += importMenuSettings(source);
                for (auto const& source : sources) hasFile = hasFile || !source.path.empty();
                if (!hasFile) {
                    geode::Notification::create("Menu detected, but no saved settings file was found", geode::NotificationIcon::Warning)->show();
                } else {
                    geode::log::info("Imported {} compatible settings from detected mod menus", total);
                    geode::Notification::create(fmt::format("Imported {} compatible settings", total), geode::NotificationIcon::Info)->show();
                }
            }
            config::set("migration.settings-import-v6.1.1", true);
            config::save();
        }
    );
    popup.setPriority();
    popup.showQueue();
    s_settingsImportPromptQueued = true;
}

static void toggleMenu(keybinds::KeyEvent evt = {}) {
    // Floating-button calls have no key event; the keyboard binding is dispatched
    // only on key-down. Ignore releases in case a caller ever forwards them here.
    if (evt.props.key != keybinds::Keys::None && !evt.down) return;

    auto& engine = reverb::ui::Engine::get();
    // Reconcile from actual renderer state so an interrupted window animation or
    // a renderer transition cannot make the hotkey open a second time instead
    // of closing the existing menu.
    engine.toggle();
    config::save();
    reverb::ui::ThemeManager::get()->saveTheme();
}

class $modify(ClearCacheGMHook, GameManager) {
    void reloadAllStep5() {
        GameManager::reloadAllStep5();
    }
};

class $modify(ReverbButtonMLHook, MenuLayer) {
    bool init() override {
        if (!MenuLayer::init()) return false;
        // Geode loads mod binaries before AppDelegate and the initial scene are
        // ready. Applying a non-default screen mode from $on_mod(Loaded) calls
        // GameManager::reloadAll too early and crashes SceneSwitch2. Defer the
        // first display-mode change until the main menu exists.
        if (!s_initialDisplayModeQueued) {
            auto mode = geode::Mod::get()->getSettingValue<std::string>("display-mode");
            if (mode == "Windowed") {
                s_initialDisplayModeQueued = true;
            } else if (AppDelegate::get()) {
                s_initialDisplayModeQueued = true;
                geode::queueInMainThread([mode = std::move(mode)] {
                    applyDisplayMode(mode);
                });
            }
        }
        // Queue the import prompt during layer initialization. PopupManager waits
        // until the scene transition and any existing dialogs have finished.
        promptForMenuSettingsImport();

        // #ifdef REVERB_DEBUG_BUILD
        // {
        //     auto menu = this->getChildByID("bottom-menu");
        //     auto rendererSwitchButton = CCMenuItemSpriteExtra::create(
        //         cocos2d::CCSprite::createWithSpriteFrameName("GJ_editModeBtn_001.png"),
        //         this, menu_selector(ReverbButtonMLHook::onToggleRenderer)
        //     );
        //     rendererSwitchButton->setID("render-switch"_spr);
        //     menu->addChild(rendererSwitchButton);
        //     menu->updateLayout();
        // }
        // #endif

        if (s_isInitialized) {
            reverb::updater::checkForUpdates();
            return true;
        }

        // Compile blur shader
        reverb::ui::blur::init();

        // Initialize the GUI engine.
        reverb::ui::Engine::get().init();

        #ifdef REVERB_USE_FLOATING_BUTTON
        // This will create the floating button and keep it across scenes
        reverb::ui::FloatingButton::get()->setCallback([]{ toggleMenu(); });
        #endif

        // Register the keybind
        auto& key = keybinds::Manager::get()->registerKeybind("menu.toggle", "Toggle UI", toggleMenu);
        config::setIfEmpty<keybinds::KeybindProps>("menu.toggleKey", keybinds::KeybindProps{keybinds::Keys::Tab});
        key.setKey(config::get<keybinds::KeybindProps>("menu.toggleKey", keybinds::KeybindProps{keybinds::Keys::Tab}));
        key.setInitialized(true);
        hack::lateInitializeHacks();
        // Module controls are attached during late initialization, after the
        // renderer creates its tab list. Sort once more now so first launch and
        // the Auto Sort action share the exact same component order.
        reverb::ui::Engine::get().sortComponentsToDefaultOrder();

        s_isInitialized = true;
        reverb::updater::checkForUpdates();

        return true;
    }

    // void onToggleRenderer(CCObject* sender) {
    //     auto type = reverb::ui::Engine::getRendererType() == reverb::ui::RendererType::ImGui
    //                     ? reverb::ui::RendererType::Cocos2d
    //                     : reverb::ui::RendererType::ImGui;
    //     reverb::ui::ThemeManager::get()->setRenderer(type);
    // }
};

class HackUpdater : public cocos2d::CCObject {
public:
    static HackUpdater* create() {
        auto ret = new HackUpdater();
        ret->autorelease();
        return ret;
    }

    void update(float dt) override {
        // Most background tasks only poll config or external state. Keep those
        // at their declared cadence; input-sensitive hacks retain per-frame
        // updates. This avoids repeating the same work at very high FPS.
        using Clock = std::chrono::steady_clock;
        static std::vector<Clock::time_point> lastUpdateByHack;
        auto const& updated = hack::getUpdatedHacks();
        if (lastUpdateByHack.size() != updated.size()) lastUpdateByHack.resize(updated.size());
        auto const now = Clock::now();
        for (size_t i = 0; i < updated.size(); ++i) {
            auto const interval = updated[i]->updateInterval();
            if (interval <= 0.f) {
                updated[i]->update();
                continue;
            }
            auto& lastUpdate = lastUpdateByHack[i];
            if (lastUpdate == Clock::time_point{} ||
                now - lastUpdate >= std::chrono::duration<float>(interval)) {
                lastUpdate = now;
                updated[i]->update();
            }
        }

        keybinds::Manager::get()->update();
        reverb::ui::blur::update(dt);
    }
};

$on_mod(Loaded) {
    // Allow user to change disable VBO (resolves issues on older hardware)
    auto* mod = geode::Mod::get();
    ImGuiCocos::get().setForceLegacy(mod->getSettingValue<bool>("legacy-render"));
    geode::listenForSettingChanges<bool>("legacy-render", [](bool value) {
        ImGuiCocos::get().setForceLegacy(value);
    });

    // Load the configuration file.
    config::load();
    config::setIfEmpty("menu.animateWindows", true);
    config::setIfEmpty("menu.animationDuration", 0.25);
    // Setups that still have the old defaults get the new ones; values the
    // user picked stay.
    if (!config::get<bool>("menu.animation-style-v115", false)) {
        using namespace reverb::ui::animation;
        auto const duration = config::get<double>("menu.animationDuration", 0.25);
        for (double old : {0.16, 0.3, 0.42})
            if (std::abs(duration - old) < 0.001) config::set("menu.animationDuration", 0.25);
        if (config::get("menu.animationEasingType", Easing::Quadratic) == Easing::Quadratic &&
            config::get("menu.animationEasingMode", EasingMode::EaseInOut) == EasingMode::EaseInOut) {
            config::set("menu.animationEasingType", Easing::Cubic);
            config::set("menu.animationEasingMode", EasingMode::EaseOut);
        }
        config::set("menu.animation-style-v115", true);
    }

    // Load language files
    i18n::init();

    // Initialize the hacks.
    hack::initializeHacks();

    // Load keybinds
    keybinds::Manager::get()->init();

    reverb::ui::ThemeManager::get();

    // Add bitmap fonts to texture search path
    auto bmfontPath = geode::Mod::get()->getConfigDir() / "bmfonts";
    std::error_code ec;
    std::filesystem::create_directories(bmfontPath / GEODE_MOD_ID, ec);
    if (ec) {
        geode::log::warn("Failed to create bitmap fonts directory {}: {}", bmfontPath, ec.message());
    }

    utils::get<cocos2d::CCFileUtils>()->addSearchPath(geode::utils::string::pathToString(bmfontPath).c_str());
    geode::log::info("Added bitmap fonts to search path: {}", bmfontPath);

    // Keep branding, theme selection, and search together in the Reverb tab.
    {
        using namespace reverb::ui;
        auto tab = MenuTab::find("tab.reverb");
        tab->addLabel("reverb.pro-label");
        auto availableThemes = std::make_shared<std::vector<ThemeMeta>>(ThemeManager::listAvailableThemes());
        std::vector<std::string> themeNames = {};
        for (auto const& theme : *availableThemes) {
            themeNames.push_back(theme.name);
        }
        ComboComponent* themeCombo = nullptr;
        if (!themeNames.empty()) {
            auto selectedTheme = std::clamp(config::get<int>("themeIndex", 0), 0, static_cast<int>(themeNames.size()) - 1);
            auto currentTheme = ThemeManager::get()->getThemeName();
            auto currentThemeIt = std::ranges::find(themeNames, currentTheme);
            if (currentThemeIt != themeNames.end()) {
                selectedTheme = static_cast<int>(std::distance(themeNames.begin(), currentThemeIt));
                config::set("themeIndex", selectedTheme);
            }
            themeCombo = tab->addCombo("interface.theme", "themeIndex", themeNames, selectedTheme);
            themeCombo->callback([availableThemes](int value) {
                auto applyTheme = [availableThemes, value] {
                    if (value < 0 || value >= static_cast<int>(availableThemes->size())) return;
                    if (!ThemeManager::get()->loadTheme((*availableThemes)[value].path)) return;
                    config::set("themeIndex", value);
                    config::save();
                    config::setTemp("uiScale", ThemeManager::get()->getUIScale() / 1.04f);
                    ThemeManager::get()->saveTheme();
                };

                // Panel theme changes can rebuild the font atlas. Defer that
                // selection until ImGui has finished closing the open dropdown.
                if (auto* renderer = reverb::ui::imgui::ImGuiRenderer::get();
                    renderer && renderer->getLayout() &&
                    renderer->getLayout()->getMode() == reverb::ui::imgui::LayoutMode::Panel) {
                    renderer->queueAfterDrawing(std::move(applyTheme));
                    return;
                }
                applyTheme();
            });
        }

        auto refreshThemeDropdown = [availableThemes, themeCombo] {
            *availableThemes = ThemeManager::listAvailableThemes();
            std::vector<std::string> names;
            int selected = 0;
            for (int i = 0; i < static_cast<int>(availableThemes->size()); ++i) {
                names.push_back((*availableThemes)[i].name);
                if ((*availableThemes)[i].name == ThemeManager::get()->getThemeName()) selected = i;
            }
            if (themeCombo) {
                themeCombo->setItems(names);
                themeCombo->setValue(selected);
            }
            config::set("themeIndex", selected);
            config::save();
        };

        // Custom palettes live in the mod's config folder, so Geode keeps them
        // across updates without changing the shipped theme assets.
        auto customTheme = tab->addButton("reverb.custom-theme")->setOptionsIndicator(false);
        customTheme->setDescription("Open the theme creator.");
        customTheme->addOptions([availableThemes, themeCombo, refreshThemeDropdown](auto options) {
            config::setIfEmpty<std::string>("reverb.custom-theme-name", "My Theme");
            config::setIfEmpty("reverb.custom-theme-accent", Color{0.95f, 0.35f, 0.22f});
            config::setIfEmpty("reverb.custom-theme-background", Color{0.08f, 0.14f, 0.22f});
            auto customThemeName = options->addInputText("reverb.custom-theme-name", "reverb.custom-theme-name");
            customThemeName->setDescription("Enter the name that will appear in the theme list.");
            auto customAccent = options->addColorComponent("reverb.custom-theme-accent", "reverb.custom-theme-accent");
            customAccent->setDescription("Choose the color for panel headers and controls.");
            auto customBackground = options->addColorComponent("reverb.custom-theme-background", "reverb.custom-theme-background");
            customBackground->setDescription("Choose the panels' main background color.");
            options->addButton("reverb.create-custom-theme")->callback([availableThemes, themeCombo, refreshThemeDropdown, customThemeName, customAccent, customBackground] {
            auto name = customThemeName->getValue();
            auto first = name.find_first_not_of(" \t\r\n");
            auto last = name.find_last_not_of(" \t\r\n");
            if (first == std::string::npos) {
                geode::Notification::create("Enter a name for the custom theme", geode::NotificationIcon::Warning)->show();
                return;
            }
            name = name.substr(first, last - first + 1);

            std::string slug;
            bool previousDash = false;
            for (unsigned char ch : name) {
                if (std::isalnum(ch)) {
                    slug.push_back(static_cast<char>(std::tolower(ch)));
                    previousDash = false;
                } else if (!slug.empty() && !previousDash) {
                    slug.push_back('-');
                    previousDash = true;
                }
            }
            while (!slug.empty() && slug.back() == '-') slug.pop_back();
            if (slug.empty()) slug = "custom-theme";

            auto themeDir = geode::Mod::get()->getConfigDir() / "themes";
            std::error_code ec;
            std::filesystem::create_directories(themeDir, ec);
            if (ec) {
                geode::Notification::create("Could not create the custom themes folder", geode::NotificationIcon::Error)->show();
                return;
            }
            auto path = themeDir / (slug + ".json");
            for (unsigned suffix = 2; std::filesystem::exists(path, ec); ++suffix)
                path = themeDir / fmt::format("{}-{}.json", slug, suffix);

            auto* manager = ThemeManager::get();
            manager->saveTheme();
            manager->setThemeName(name);
            manager->setThemeDescription("Custom color palette");
            manager->applyAccentColor(customAccent->getValue());
            manager->applyBackgroundColor(customBackground->getValue());
            manager->saveTheme(path);
            auto saved = ThemeManager::checkTheme(path);
            if (!saved) {
                manager->loadTheme(geode::Mod::get()->getSaveDir() / "theme.json");
                geode::Notification::create("Could not save the custom theme", geode::NotificationIcon::Error)->show();
                return;
            }

            // Make the new palette active and persist it as the selected theme.
            manager->loadTheme(path);
            manager->saveTheme();
            refreshThemeDropdown();
            geode::Notification::create(fmt::format("Added '{}' to Themes", name), geode::NotificationIcon::Info)->show();
            })->setDescription("Save this name and color pair as a theme. It will appear in the theme dropdown.");

            // User-created themes are stored separately from the built-in
            // palette files, so management actions can never alter bundled themes.
            auto manageThemes = options->addButton("reverb.manage-themes")->setOptionsIndicator(false);
            manageThemes->setDescription("Choose a saved custom theme to rename, recolor, or delete it.");
            manageThemes->addOptions([refreshThemeDropdown](auto manageOptions) {
                auto themeDir = geode::Mod::get()->getConfigDir() / "themes";
                auto manageableThemes = std::make_shared<std::vector<ThemeMeta>>();
                auto refreshManageList = [manageableThemes, themeDir] {
                    *manageableThemes = ThemeManager::listAvailableThemes();
                    auto normalize = [](std::filesystem::path const& path) {
                        std::error_code ec;
                        auto absolute = std::filesystem::absolute(path, ec);
                        return (ec ? path : absolute).lexically_normal();
                    };
                    auto expected = normalize(themeDir);
                    std::erase_if(*manageableThemes, [expected, normalize](ThemeMeta const& theme) {
                        return normalize(theme.path.parent_path()) != expected;
                    });
                };
                refreshManageList();

                std::vector<std::string> manageNames;
                for (auto const& theme : *manageableThemes) manageNames.push_back(theme.name);
                if (manageNames.empty()) manageNames.push_back("No custom themes yet");
                auto manageCombo = manageOptions->addCombo("reverb.manage-theme-selection", "reverb.manage-theme-selection", manageNames,
                    std::clamp(config::get<int>("reverb.manage-theme-index", 0), 0, static_cast<int>(manageNames.size()) - 1));
                manageCombo->setDescription("Select one of your saved custom themes.");

                config::setIfEmpty<std::string>("reverb.manage-theme-name", "");
                config::setIfEmpty("reverb.manage-theme-accent", Color{0.95f, 0.35f, 0.22f});
                config::setIfEmpty("reverb.manage-theme-background", Color{0.08f, 0.14f, 0.22f});
                auto manageName = manageOptions->addInputText("reverb.manage-theme-name", "reverb.manage-theme-name");
                auto manageAccent = manageOptions->addColorComponent("reverb.manage-theme-accent", "reverb.manage-theme-accent");
                auto manageBackground = manageOptions->addColorComponent("reverb.manage-theme-background", "reverb.manage-theme-background");

                auto loadSelectedFields = [manageableThemes, manageCombo, manageName, manageAccent, manageBackground](int index) {
                    if (index < 0 || index >= static_cast<int>(manageableThemes->size())) return;
                    auto const& theme = (*manageableThemes)[index];
                    manageName->setValue(theme.name);
                    manageAccent->setValue(theme.accentColor);
                    manageBackground->setValue(theme.mainColor);
                    config::set("reverb.manage-theme-index", index);
                };
                manageCombo->callback(loadSelectedFields);
                if (!manageableThemes->empty())
                    loadSelectedFields(manageCombo->getValue());

                manageOptions->addButton("reverb.save-managed-theme")->callback(
                    [manageableThemes, manageCombo, manageName, manageAccent, manageBackground, refreshManageList, refreshThemeDropdown] {
                        auto index = manageCombo->getValue();
                        if (index < 0 || index >= static_cast<int>(manageableThemes->size())) {
                            geode::Notification::create("Create a custom theme before managing one", geode::NotificationIcon::Warning)->show();
                            return;
                        }
                        auto name = manageName->getValue();
                        auto first = name.find_first_not_of(" \t\r\n");
                        auto last = name.find_last_not_of(" \t\r\n");
                        if (first == std::string::npos) {
                            geode::Notification::create("Enter a name for the custom theme", geode::NotificationIcon::Warning)->show();
                            return;
                        }
                        name = name.substr(first, last - first + 1);

                        auto selected = (*manageableThemes)[index];
                        auto* manager = ThemeManager::get();
                        bool const wasActive = manager->getThemeName() == selected.name &&
                            manager->getBackgroundColor().toString() == selected.mainColor.toString() &&
                            manager->getTitleBackgroundColor().toString() == selected.accentColor.toString();
                        auto savedCurrent = geode::Mod::get()->getSaveDir() / "theme.json";
                        manager->saveTheme();
                        if (!manager->loadTheme(selected.path)) {
                            manager->loadTheme(savedCurrent);
                            geode::Notification::create("Could not open the selected custom theme", geode::NotificationIcon::Error)->show();
                            return;
                        }
                        manager->setThemeName(name);
                        manager->setThemeDescription("Custom color palette");
                        manager->applyAccentColor(manageAccent->getValue());
                        manager->applyBackgroundColor(manageBackground->getValue());
                        manager->saveTheme(selected.path);
                        if (!ThemeManager::checkTheme(selected.path)) {
                            manager->loadTheme(savedCurrent);
                            geode::Notification::create("Could not save the selected custom theme", geode::NotificationIcon::Error)->show();
                            return;
                        }

                        if (wasActive) {
                            manager->loadTheme(selected.path);
                            manager->saveTheme();
                        } else {
                            manager->loadTheme(savedCurrent);
                        }
                        refreshManageList();
                        std::vector<std::string> names;
                        auto newIndex = 0;
                        for (int i = 0; i < static_cast<int>(manageableThemes->size()); ++i) {
                            names.push_back((*manageableThemes)[i].name);
                            if ((*manageableThemes)[i].path == selected.path) newIndex = i;
                        }
                        if (names.empty()) names.push_back("No custom themes yet");
                        manageCombo->setItems(names);
                        manageCombo->setValue(newIndex);
                        config::set("reverb.manage-theme-index", newIndex);
                        refreshThemeDropdown();
                        geode::Notification::create(fmt::format("Saved custom theme '{}'", name), geode::NotificationIcon::Info)->show();
                    }
                )->setDescription();

                manageOptions->addButton("reverb.delete-managed-theme")->callback(
                    [manageableThemes, manageCombo, manageName, manageAccent, manageBackground, refreshManageList, refreshThemeDropdown] {
                        auto index = manageCombo->getValue();
                        if (index < 0 || index >= static_cast<int>(manageableThemes->size())) {
                            geode::Notification::create("There are no custom themes to delete", geode::NotificationIcon::Warning)->show();
                            return;
                        }
                        auto selected = (*manageableThemes)[index];
                        auto* manager = ThemeManager::get();
                        bool const wasActive = manager->getThemeName() == selected.name &&
                            manager->getBackgroundColor().toString() == selected.mainColor.toString() &&
                            manager->getTitleBackgroundColor().toString() == selected.accentColor.toString();
                        std::error_code ec;
                        if (!std::filesystem::remove(selected.path, ec) || ec) {
                            geode::Notification::create("Could not delete the selected custom theme", geode::NotificationIcon::Error)->show();
                            return;
                        }
                        if (wasActive) {
                            auto allThemes = ThemeManager::listAvailableThemes();
                            auto fallback = std::ranges::find_if(allThemes, [](ThemeMeta const& theme) {
                                return theme.path.filename() == "signal-tide.json";
                            });
                            if (fallback != allThemes.end() && manager->loadTheme(fallback->path)) manager->saveTheme();
                        }
                        refreshManageList();
                        std::vector<std::string> names;
                        for (auto const& theme : *manageableThemes) names.push_back(theme.name);
                        if (names.empty()) names.push_back("No custom themes yet");
                        auto newIndex = std::min(index, static_cast<int>(manageableThemes->size()) - 1);
                        manageCombo->setItems(names);
                        manageCombo->setValue(std::max(newIndex, 0));
                        config::set("reverb.manage-theme-index", std::max(newIndex, 0));
                        if (!manageableThemes->empty()) {
                            auto const& next = (*manageableThemes)[std::max(newIndex, 0)];
                            manageName->setValue(next.name);
                            manageAccent->setValue(next.accentColor);
                            manageBackground->setValue(next.mainColor);
                        } else {
                            manageName->setValue("");
                        }
                        refreshThemeDropdown();
                        config::save();
                        geode::Notification::create(fmt::format("Deleted custom theme '{}'", selected.name), geode::NotificationIcon::Info)->show();
                    }
                )->setDescription();
            });
        });

        auto autoFocus = config::get<bool>("interface.search-auto-focus", false);
        auto searchInput = tab->addInputText("interface.search", "search");
        searchInput->callback([](std::string input) {
            auto query = normalizeSearchText(std::move(input));
            config::setTemp("search.active", !query.empty());
            for (auto& currentTab : Engine::get().getTabs()) {
                bool hasFoundComponent = false;
                for (auto& component : currentTab.getComponents()) {
                    hasFoundComponent = applySearchToComponent(component.get(), query) || hasFoundComponent;
                }
                currentTab.setSearchedFor(!query.empty() && hasFoundComponent);
            }
        })->disableSaving()
          ->setFlags(autoFocus ? ComponentFlags::StartWithKeyboardFocus : ComponentFlags::None);
        tab->addToggle("interface.search-auto-focus")
            ->setDescription()->callback([searchInput](bool value) {
                searchInput->setFlags(value ? ComponentFlags::StartWithKeyboardFocus : ComponentFlags::None);
            });
        tab->addButton("reverb.clear-search")->callback([searchInput] {
            searchInput->setValue("");
            searchInput->triggerCallback("");
        })->setDescription();
        tab->addButton("reverb.sort-tabs")->callback([] {
            reverb::ui::Engine::get().sortComponentsToDefaultOrder();
            auto* renderer = reverb::ui::imgui::ImGuiRenderer::get();
            auto* layout = renderer ? dynamic_cast<reverb::ui::imgui::TabbedLayout*>(renderer->getLayout().get()) : nullptr;
            if (!layout) {
                geode::Notification::create("Auto Sort Tabs requires the Tabbed menu layout", geode::NotificationIcon::Warning)->show();
                return;
            }
            if (!layout->resetWindowPositions()) {
                geode::Notification::create("Auto Sort Tabs is waiting for the game display", geode::NotificationIcon::Warning)->show();
                return;
            }
            geode::Notification::create("Tabs returned to the default layout", geode::NotificationIcon::Info)->show();
        })->setDescription()->setFlags(ComponentFlags::DisableCocos);
        tab->addButton("reverb.reset-theme")->callback([availableThemes, themeCombo] {
            auto it = std::ranges::find_if(*availableThemes, [](ThemeMeta const& theme) {
                return theme.path.filename() == "signal-tide.json";
            });
            if (it == availableThemes->end()) return;
            auto index = static_cast<int>(std::distance(availableThemes->begin(), it));
            if (!ThemeManager::get()->loadTheme(it->path)) return;
            config::set("themeIndex", index);
            ThemeManager::get()->saveTheme();
            if (themeCombo) themeCombo->setValue(index);
        })->setDescription();

        auto profileName = tab->addInputText("reverb.profile-name", "profileName");
        profileName->setValue(config::get<std::string>(
            "reverb.profile-name", "My Pro Setup"
        ));
        profileName->callback([](std::string value) { config::set("reverb.profile-name", value); });
        tab->addButton("reverb.save-profile")->callback([profileName] {
            auto name = safeProfileName(profileName->getValue());
            config::saveProfile(name);
            config::save();
        })->setDescription();
        tab->addButton("reverb.load-profile")->callback([profileName] {
            auto name = safeProfileName(profileName->getValue());
            auto availableProfiles = config::getProfiles();
            if (std::ranges::find(availableProfiles, name) != availableProfiles.end()) config::loadProfile(name);
        })->setDescription();

        auto settingsFilter = geode::utils::file::FilePickOptions::Filter{
            "Reverb Settings (*.json)", {"*.json"}
        };
        tab->addButton("reverb.export-settings")->callback([settingsFilter] {
            geode::async::spawn(
                geode::utils::file::pick(geode::utils::file::PickMode::SaveFile,
                    {geode::Mod::get()->getSaveDir(), {settingsFilter}}),
                [](geode::utils::file::PickResult result) {
                    if (!result) return;
                    auto path = std::move(result).unwrap();
                    if (!path) return;
                    auto written = settings_transfer::exportTo(*path);
                    if (written.isErr()) {
                        geode::Notification::create("Settings export failed", geode::NotificationIcon::Error)->show();
                        geode::log::error("Failed to export Reverb settings: {}", written.unwrapErr());
                        return;
                    }
                    geode::Notification::create("Reverb settings exported", geode::NotificationIcon::Info)->show();
                }
            );
        })->setDescription();
        tab->addButton("reverb.import-settings")->callback([settingsFilter] {
            auto importSettingsFrom = [settingsFilter] {
                geode::async::spawn(
                    geode::utils::file::pick(geode::utils::file::PickMode::OpenFile,
                        {geode::Mod::get()->getSaveDir(), {settingsFilter}}),
                    [](geode::utils::file::PickResult result) {
                        if (!result) return;
                        auto path = std::move(result).unwrap();
                        if (!path) return;
                        reverb::ui::Engine::queueAfterDrawing([path = *path] {
                            auto result = settings_transfer::importFrom(path);
                            if (result.isErr()) {
                                geode::Notification::create(result.unwrapErr(), geode::NotificationIcon::Error)->show();
                                return;
                            }
                            auto const summary = result.unwrap();
                            geode::log::info(
                                "Settings import: {} applied, {} reset to default, {} kept (type mismatch), {} custom themes, theme={}",
                                summary.applied, summary.resetToDefault, summary.skipped, summary.customThemes, summary.theme);
                            // The menu's widgets were built from the old values.
                            if (auto* cocos = reverb::ui::cocos::CocosRenderer::get()) cocos->refreshPage();
                            std::string message = fmt::format("Imported {} settings", summary.applied);
                            if (summary.theme) message += " and the theme";
                            if (summary.customThemes > 0)
                                message += fmt::format(" (+{} custom theme{}, listed after a restart)",
                                    summary.customThemes, summary.customThemes == 1 ? "" : "s");
                            geode::Notification::create(message, geode::NotificationIcon::Success)->show();
                        });
                    }
                );
            };
            geode::createQuickPopup("Import Reverb Settings",
                "Your settings will be replaced with the ones in this file, including which modules are on. Continue?",
                "Cancel", "Choose File", [importSettingsFrom](auto*, bool confirmed) {
                    if (confirmed) importSettingsFrom();
                });
        })->setDescription();
    }

    // Add the appearance, accessibility, and animation controls to Interface.
    {
        using namespace reverb::ui;
        auto tab = MenuTab::find("tab.interface");
        // Keep the Mega Hack tab hierarchy intact even when Reverb has no
        // screenshot-specific options enabled in this build.
        (void)MenuTab::find("tab.screenshot");
        // The theme owns scale persistence; seed this temporary drag input
        // from the loaded theme so it never starts at the generic zero value.
        config::setTemp("uiScale", ThemeManager::get()->getUIScale() / 1.04f);
        // This control is session-backed (the theme file owns persistence),
        // so initialize its temporary value from the active theme.
        config::setTemp("fontSize", ThemeManager::get()->getFontSize());
        tab->addInputFloat("interface.ui-scale", "uiScale", 0.75f / 1.04f, 2.f / 1.04f, "x%.2f")
           ->callback([](float value) {
               ThemeManager::get()->setUIScale(value * 1.04f);
           })->disableSaving()->setFlags(ComponentFlags::DisableCocos);
        config::setIfEmpty("interface.dpi-scaling", true);
        tab->addToggle("interface.dpi-scaling")
           ->setDescription()
           ->setFlags(ComponentFlags::DisableCocos);

        auto fontCombo = tab->addCombo("interface.font", "fontIndex", ThemeManager::getFontNames(), 0);
        fontCombo->callback([](int value) {
            ThemeManager::get()->setSelectedFont(value);
        })->disableSaving()->setFlags(ComponentFlags::DisableCocos);
        tab->addInputFloat("interface.font-size", "fontSize", 10.f, 64.f)
           ->callback([](float value) {
               if (value >= 10.f) ThemeManager::get()->setFontSize(value);
           })->disableSaving()->setFlags(ComponentFlags::DisableCocos);
        tab->addButton("interface.reload-fonts")->callback([fontCombo] {
            ImGuiCocos::get().reload();
            fontCombo->setItems(ThemeManager::getFontNames());
        })->setFlags(ComponentFlags::DisableCocos);

        if (config::get<int>("layout", 0) >= 2) {
            config::set("layout", 1);
        }
        tab->addCombo("interface.layout-type", "layout", {"Tabbed", "Panel"}, 0)
           ->callback([](int value) {
               int clamped = std::clamp(value, 0, 1);
               ThemeManager::get()->setLayoutMode(static_cast<reverb::ui::imgui::LayoutMode>(clamped));
           })->disableSaving()->setFlags(ComponentFlags::DisableCocos);

        // The visual style selector is intentionally a single-choice setting:
        // Violet Current is the control-style label for this release.
        config::set("style", 0);
        tab->addCombo("interface.style", "style", reverb::ui::imgui::THEME_NAMES, 0)
           ->callback([](int value) {
               if (value >= 0 && value < static_cast<int>(reverb::ui::imgui::THEME_VALUES.size()))
                   ThemeManager::get()->setComponentTheme(reverb::ui::imgui::THEME_VALUES[value]);
           })->disableSaving()->setFlags(ComponentFlags::DisableCocos);

        auto blurToggle = tab->addToggle("interface.enable-blur", "blurEnabled")
                             ->callback([](bool value) { ThemeManager::get()->setBlurEnabled(value); });
        blurToggle->addOptions([](auto opt) {
            opt->addInputFloat("interface.blur-speed", "blurSpeed", 0.f, 10.f, "%.3f s")
               ->callback([](float value) { ThemeManager::get()->setBlurSpeed(value); })
               ->disableSaving();
        });
        blurToggle->disableSaving();
        blurToggle->setFlags(ComponentFlags::DisableCocos);

        config::setIfEmpty<bool>("menu.animateWindows", true);
        config::setIfEmpty("menu.animationEasingType", animation::Easing::Cubic);
        config::setIfEmpty("menu.animationEasingMode", animation::EasingMode::EaseOut);
        auto animateToggle = tab->addToggle("menu.animateWindows")->setDescription();
        animateToggle->addOptions([](auto opt) {
            opt->addInputFloat("menu.animationDuration", 0.f, 10.f, "%.3f s");
            opt->addCombo("menu.animationEasingType", {
                i18n::get_("menu.animationEasingType.0"),
                i18n::get_("menu.animationEasingType.1"),
                i18n::get_("menu.animationEasingType.2"),
                i18n::get_("menu.animationEasingType.3"),
                i18n::get_("menu.animationEasingType.4"),
                i18n::get_("menu.animationEasingType.5"),
                i18n::get_("menu.animationEasingType.6"),
                i18n::get_("menu.animationEasingType.7"),
                i18n::get_("menu.animationEasingType.8"),
                i18n::get_("menu.animationEasingType.9"),
                i18n::get_("menu.animationEasingType.10"),
            }, 3);
            opt->addCombo("menu.animationEasingMode", {
                i18n::get_("menu.animationEasingMode.0"),
                i18n::get_("menu.animationEasingMode.1"),
                i18n::get_("menu.animationEasingMode.2"),
            }, 1);
        });
        animateToggle->setFlags(ComponentFlags::OnlyTabbed);

        config::setIfEmpty<bool>("menu.horizontallyCenter", true);
        tab->addToggle("menu.horizontallyCenter")->setFlags(ComponentFlags::OnlyTabbed);

    #ifdef REVERB_USE_FLOATING_BUTTON

        config::setIfEmpty<float>("float-btn.max-opacity", 1.f);
        config::setIfEmpty<float>("float-btn.min-opacity", 0.5f);
        config::setIfEmpty<bool>("float-btn.show-in-level", false);
        config::setIfEmpty<bool>("float-btn.show-in-editor", true);
        config::setIfEmpty<float>("float-btn.scale", 0.25f);
        tab->addLabel("float-btn.title")->setFlags(ComponentFlags::DisableImGui);
        tab->addInputFloat("float-btn.max-opacity", 0.1f, 1.f)->setFlags(ComponentFlags::DisableImGui);
        tab->addInputFloat("float-btn.min-opacity", 0.1f, 1.f)->setFlags(ComponentFlags::DisableImGui);
        tab->addToggle("float-btn.show-in-level")->setFlags(ComponentFlags::DisableImGui);
        tab->addToggle("float-btn.show-in-editor")->setFlags(ComponentFlags::DisableImGui);
        tab->addInputFloat("float-btn.scale", 0.15f, 1.f)->setFlags(ComponentFlags::DisableImGui);

    #endif

        auto accentColor = tab->addColorComponent("interface.accent-color", "accent", true);
        accentColor->callback([](const Color& color) {
            ThemeManager::get()->applyAccentColor(color);
        })->disableSaving();

        auto backgroundColor = tab->addColorComponent("interface.background-color", "background", true);
        backgroundColor->callback([](const Color& color) {
            ThemeManager::get()->applyBackgroundColor(color);
        })->disableSaving();

        auto languageCombo = tab->addCombo(
            "interface.language", "language.index",
            i18n::getAvailableLanguages(), i18n::getLanguageIndex()
        );
        languageCombo->callback([languageCombo](int value) {
            if (Engine::getRendererType() == RendererType::Cocos2d) {
                auto meta = i18n::fetchAvailableLanguages()[value];
                if (i18n::hasBitmapFont(meta.charset)) {
                    i18n::setLanguage(i18n::fetchAvailableLanguages()[value].code);
                    config::set("language", i18n::getCurrentLanguage());
                    languageCombo->setItems(i18n::getAvailableLanguages());
                } else {
                    auto oldIndex = i18n::getLanguageIndex();
                    config::setTemp("language.index", oldIndex);
                    Popup::create(
                        i18n::get_("common.warning"),
                        i18n::get_("interface.font-not-found"),
                        i18n::get_("common.yes"),
                        i18n::get_("common.no"),
                        [charset = std::move(meta.charset)](bool yes) {
                            if (!yes) return;
                            i18n::DownloadPopup::create(charset)->show();
                        }
                    );
                }
            } else {
                i18n::setLanguage(i18n::fetchAvailableLanguages()[value].code);
                config::set("language", i18n::getCurrentLanguage());

                languageCombo->setItems(i18n::getAvailableLanguages());

                // Reload fonts if in ImGui mode
                ImGuiCocos::get().reload();
            }
        })->disableSaving();

    }

    // Schedule hack updates
    cocos2d::CCScheduler::get()->scheduleSelector(
        schedule_selector(HackUpdater::update),
        HackUpdater::create(), 0.f, false
    );

    geode::listenForSettingChanges<std::string>("menu-style", [](std::string const& style) {
        auto renderer = style == "ImGui" ? reverb::ui::RendererType::ImGui : reverb::ui::RendererType::Cocos2d;
        // The setting can change from inside the Cocos popup itself. Defer
        // destruction until after the setting callback/event stack unwinds.
        geode::queueInMainThread([renderer] {
            reverb::ui::Engine::get().setRenderer(renderer);
        });
    });

    geode::listenForSettingChanges<std::string>("display-mode", applyDisplayMode);
}

