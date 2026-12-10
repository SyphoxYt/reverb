#include "manager.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <modules/config/config.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <Geode/Loader.hpp>
#include <Geode/utils/cocos.hpp>
#include <modules/gui/blur/blur.hpp>

namespace reverb::ui {
    static auto IMPORT_PICK_OPTIONS = geode::utils::file::FilePickOptions{
        std::nullopt, {{
            "Reverb Themes",
            {"*.zip"}
        }}
    };

    int getDefaultThemeIndex(std::vector<ThemeMeta> const& themes) {
        #ifdef GEODE_IS_DESKTOP
        static auto defaultPath = geode::Mod::get()->getResourcesDir() / "Themes" / "signal-tide.json";
        #else
        static auto defaultPath = geode::Mod::get()->getResourcesDir() / "Themes" / "signal-tide.json";
        #endif
        for (auto i = 0; i < themes.size(); i++) {
            // Geode flattens resource globs into the mod resource root in the
            // packaged .geode, so compare the filename instead of the source
            // tree's Themes/ subdirectory.
            if (themes[i].path.filename() == defaultPath.filename()) return i;
        }
        return 0;
    }

    ThemeManager::ThemeManager() {
        // Blur is an interface preference, not part of a color preset. Keep it
        // in Geode's config so switching palettes cannot silently turn it on.
        config::setIfEmpty("interface.blurEnabled", false);
        setDefaults();
        if (!loadTheme(geode::Mod::get()->getSaveDir() / "theme.json")) {
            // theme not created, load a built-in one
            auto themes = listAvailableThemes();
            if (themes.empty()) {
                // okay, we're screwed, just set the defaults
                applyValues(config::getTempStorage(), true);
                return;
            }

            // TODO: add a priority for default theme
            config::setIfEmpty("themeIndex", getDefaultThemeIndex(themes));
            auto index = std::clamp(config::get<int>("themeIndex", getDefaultThemeIndex(themes)), 0,
                static_cast<int>(themes.size()) - 1);
            config::set("themeIndex", index);
            loadTheme(themes[index].path);
        }

        // Move installations that still have the untouched launch palette to
        // the new logo-matched default. A customized palette or another chosen
        // theme remains exactly as the user saved it.
        if (!config::get<bool>("menu.signalTideDefaultMigrationV1", false)) {
            if (m_themeName == "Reverb Purple" &&
                m_backgroundColor.toString() == "27252BFF" &&
                m_titleBackgroundColor.toString() == "7C3AEDFF") {
                auto themes = listAvailableThemes();
                auto signalTide = std::ranges::find_if(themes, [](ThemeMeta const& theme) {
                    return theme.path.filename() == "signal-tide.json";
                });
                if (signalTide != themes.end() && loadTheme(signalTide->path))
                    saveTheme();
            }
            config::set("menu.signalTideDefaultMigrationV1", true);
            config::save();
        }

        if (!config::get<bool>("menu.reverbRubikDefaultMigrationV1", false)) {
            if (m_selectedFont.empty() || m_selectedFont == "Poppins") {
                setSelectedFont("Rubik");
                saveTheme();
            }
            config::set("menu.reverbRubikDefaultMigrationV1", true);
            config::save();
        }

        // The first shipped Signal Tide palette was too close to teal/coral.
        // Replace only that untouched stock palette; keep any user-customized
        // colors and all non-Signal-Tide themes intact.
        if (!config::get<bool>("menu.signalTidePaletteRefreshV2", false)) {
            if (m_themeName == "Signal Tide" &&
                m_backgroundColor.toString() == "087E80FF" &&
                m_titleBackgroundColor.toString() == "E77F5FFF") {
                auto themes = listAvailableThemes();
                auto updated = std::ranges::find_if(themes, [](ThemeMeta const& theme) {
                    return theme.name == "Signal Tide";
                });
                if (updated != themes.end() && loadTheme(updated->path))
                    saveTheme();
            }
            config::set("menu.signalTidePaletteRefreshV2", true);
            config::save();
        }
    }

    void ThemeManager::setDefaults() {
        #ifdef GEODE_IS_DESKTOP
        m_renderer = RendererType::ImGui;
        m_layoutMode = imgui::LayoutMode::Tabbed;
        #else
        m_renderer = RendererType::Cocos2d;
        m_layoutMode = imgui::LayoutMode::Panel;
        #endif

        m_componentTheme = imgui::ComponentTheme::MegaHack;
        m_schemaVersion = THEME_SCHEMA_VERSION;

        m_uiScale = 1.04f;
        m_selectedFont = "Rubik";
        m_borderSize = 1.f;
        m_windowRounding = 0.f;
        m_frameRounding = 4.f;
        m_windowMargin = 4.f;

        m_enableBlur = config::get<bool>("interface.blurEnabled", false);
        m_blurSpeed = 0.3f;
        m_blurRadius = 1.f;

        m_searchedColor = Color{ 255, 0, 0, 255 };

        // TODO: fill this after all properties are figured out
    }

    ThemeManager* ThemeManager::get() {
        static ThemeManager instance;
        return &instance;
    }

    void ThemeManager::reloadTheme() {
        auto themes = listAvailableThemes();
        if (themes.empty()) {
            applyValues(config::getTempStorage(), true);
            return setDefaults();
        }
        auto index = std::clamp(config::get<int>("themeIndex", getDefaultThemeIndex(themes)), 0,
            static_cast<int>(themes.size()) - 1);
        config::set("themeIndex", index);
        loadTheme(themes[index].path);
    }

    template <typename T>
    std::optional<T> json_try_get(matjson::Value const& j, std::string_view key) {
        auto res = j[key].as<T>();
        if (res.isErr()) return std::nullopt;
        return res.unwrap();
    }

    template <typename T>
    void try_assign(T& v, matjson::Value const& j, std::string_view key) {
        auto value = json_try_get<T>(j, key);
        if (value) v = *value;
        else geode::log::warn("Failed to read \"{}\" from theme", key);
    }

    bool ThemeManager::loadTheme(std::filesystem::path const& path) {
        auto res = geode::utils::file::readJson(path);
        if (res.isErr()) {
            geode::log::error("Failed to read theme file: {}", res.unwrapErr());
            return false;
        }

        auto json = std::move(res).unwrap();
        auto details = json["details"];
        auto schemaResult = details["schema"].as<int>();
        if (schemaResult.isErr() || schemaResult.unwrap() != THEME_SCHEMA_VERSION) {
            geode::log::error("Theme file has an unsupported or invalid schema: {}", path);
            return false;
        }

        // A theme is a palette/presentation preset. Switching it while the menu
        // is open must not recreate the renderer or replace the active layout.
        auto& engine = Engine::get();
        bool wasInitialized = engine.isInitialized();
        auto activeRenderer = m_renderer;
        auto activeLayout = m_layoutMode;
        float const previousFontSize = m_fontSize;
        auto const previousPalette = getPalette();
        // Scale, font and component style are the player's choices, not part
        // of a colour theme. Letting each theme file overwrite them made every
        // switch resize the menu and rebuild the font texture, which is the
        // flicker/stutter seen when picking themes (worst in Panel).
        float const previousUiScale = m_uiScale;
        auto const previousFont = m_selectedFont;
        auto const previousComponentTheme = m_componentTheme;
        setDefaults();
        m_schemaVersion = schemaResult.unwrap();

        try_assign(m_themeName, details, "name");
        try_assign(m_themeDescription, details, "description");
        try_assign(m_themeAuthor, details, "author");

        auto renderer = json_try_get<int>(details, "renderer");
        auto layout = json_try_get<int>(details, "layout");
        auto theme = json_try_get<int>(details, "style");

        if (wasInitialized) {
            m_renderer = activeRenderer;
            m_layoutMode = activeLayout;
        } else {
            if (renderer && *renderer >= 0 && *renderer <= 1)
                this->setRenderer(static_cast<RendererType>(*renderer));
            if (layout && *layout >= 0 && *layout <= 2) {
                auto resolved = *layout >= 2 ? imgui::LayoutMode::Panel : static_cast<imgui::LayoutMode>(*layout);
                this->setLayoutMode(resolved);
            }
        }
        if (!wasInitialized && theme && *theme >= 0 && *theme <= static_cast<int>(imgui::ComponentTheme::OpenHack))
            this->setComponentTheme(static_cast<imgui::ComponentTheme>(*theme));

        // force renderer to cocos2d on launch
        #if defined(REVERB_DEBUG_BUILD) && defined(GEODE_IS_MOBILE)
        this->setRenderer(RendererType::Cocos2d);
        #endif

        auto other = json["other"];
        float fontSize = m_fontSize;
        if (wasInitialized) {
            m_uiScale = previousUiScale;
            m_selectedFont = previousFont;
            m_componentTheme = previousComponentTheme;
            fontSize = previousFontSize;
        } else {
            try_assign(m_uiScale, other, "uiScale");
            std::string selectedFont;
            try_assign(selectedFont, other, "font");
            if (!selectedFont.empty()) this->setSelectedFont(std::move(selectedFont));
            try_assign(fontSize, other, "fontSize");
        }
        fontSize = std::clamp(fontSize, 10.f, 64.f);
        this->setFontSize(fontSize);
        config::setTemp("fontSize", fontSize);
        if (auto imgui = imgui::ImGuiRenderer::get();
            imgui && std::abs(previousFontSize - fontSize) > 0.001f)
            imgui->reload();

        try_assign(m_borderSize, other, "borderSize");
        try_assign(m_framePadding, other, "framePadding");
        try_assign(m_frameRounding, other, "frameRounding");
        try_assign(m_windowMargin, other, "windowMargin");
        try_assign(m_windowRounding, other, "windowRounding");
        try_assign(m_windowPadding, other, "windowPadding");
        try_assign(m_verticalSpacing, other, "verticalSpacing");
        try_assign(m_horizontalSpacing, other, "horizontalSpacing");
        try_assign(m_verticalInnerSpacing, other, "verticalInnerSpacing");
        try_assign(m_horizontalInnerSpacing, other, "horizontalInnerSpacing");
        try_assign(m_indentSpacing, other, "indentSpacing");

        // Treat values from imported or hand-edited theme files like normal UI
        // inputs. Invalid extremes can otherwise generate zero/negative font,
        // border, padding, or blur sizes and break ImGui's layout assertions.
        m_uiScale = std::clamp(m_uiScale, 0.75f, 2.f);
        m_fontSize = fontSize;
        m_borderSize = std::clamp(m_borderSize, 0.f, 16.f);
        m_framePadding = std::clamp(m_framePadding, 0.f, 40.f);
        m_frameRounding = std::clamp(m_frameRounding, 0.f, 80.f);
        m_windowMargin = std::clamp(m_windowMargin, 0.f, 100.f);
        m_windowRounding = std::clamp(m_windowRounding, 0.f, 80.f);
        m_windowPadding = std::clamp(m_windowPadding, 0.f, 80.f);
        m_verticalSpacing = std::clamp(m_verticalSpacing, 0.f, 80.f);
        m_horizontalSpacing = std::clamp(m_horizontalSpacing, 0.f, 80.f);
        m_verticalInnerSpacing = std::clamp(m_verticalInnerSpacing, 0.f, 80.f);
        m_horizontalInnerSpacing = std::clamp(m_horizontalInnerSpacing, 0.f, 80.f);
        m_indentSpacing = std::clamp(m_indentSpacing, 0.f, 80.f);

        // blur
        auto blur = json["blur"];
        // Older theme files include blurEnabled. Ignore that value: blur is
        // user state and must survive theme selection and theme imports.
        m_enableBlur = config::get<bool>("interface.blurEnabled", false);
        try_assign(m_blurSpeed, blur, "blurSpeed");
        try_assign(m_blurRadius, blur, "blurRadius");
        m_blurSpeed = std::clamp(m_blurSpeed, 0.f, 10.f);
        m_blurRadius = std::clamp(m_blurRadius, 0.f, 32.f);

        // overrides
        auto colors = json["colors"];
        try_assign(m_backgroundColor, colors, "backgroundColor");
        try_assign(m_foregroundColor, colors, "foregroundColor");
        try_assign(m_frameBackground, colors, "frameBackground");
        try_assign(m_disabledColor, colors, "disabledColor");
        try_assign(m_searchedColor, colors, "searchedColor");
        try_assign(m_borderColor, colors, "borderColor");
        try_assign(m_titleBackgroundColor, colors, "titleBackgroundColor");
        try_assign(m_titleForegroundColor, colors, "titleForegroundColor");
        try_assign(m_checkboxBackgroundColor, colors, "checkboxBackgroundColor");
        try_assign(m_checkboxCheckmarkColor, colors, "checkboxCheckmarkColor");
        try_assign(m_checkboxForegroundColor, colors, "checkboxForegroundColor");
        try_assign(m_buttonBackgroundColor, colors, "buttonBackgroundColor");
        try_assign(m_buttonForegroundColor, colors, "buttonForegroundColor");
        try_assign(m_buttonDisabledColor, colors, "buttonDisabledColor");
        try_assign(m_buttonDisabledForeground, colors, "buttonDisabledForeground");
        try_assign(m_buttonHoveredColor, colors, "buttonHoveredColor");
        try_assign(m_buttonHoveredForeground, colors, "buttonHoveredForeground");
        try_assign(m_buttonActivatedColor, colors, "buttonActivatedColor");
        try_assign(m_buttonActiveForeground, colors, "buttonActiveForeground");

        applyValues(config::getTempStorage(), true);
        this->setBlurEnabled(m_enableBlur);
        if (wasInitialized) {
            if (auto renderer = imgui::ImGuiRenderer::get())
                renderer->playThemeSwitchAnimation(previousPalette, getPalette());
        }
        return true;
    }

    ThemePalette ThemeManager::getPalette() const {
        return ThemePalette{{
            m_backgroundColor, m_frameBackground, m_foregroundColor, m_disabledColor,
            m_searchedColor, m_borderColor, m_titleBackgroundColor, m_titleForegroundColor,
            m_checkboxBackgroundColor, m_checkboxCheckmarkColor, m_checkboxForegroundColor,
            m_buttonBackgroundColor, m_buttonForegroundColor, m_buttonDisabledColor,
            m_buttonDisabledForeground, m_buttonHoveredColor, m_buttonHoveredForeground,
            m_buttonActivatedColor, m_buttonActiveForeground
        }};
    }

    void ThemeManager::setPalette(ThemePalette const& palette) {
        auto const& c = palette.colors;
        m_backgroundColor = c[0];
        m_frameBackground = c[1];
        m_foregroundColor = c[2];
        m_disabledColor = c[3];
        m_searchedColor = c[4];
        m_borderColor = c[5];
        m_titleBackgroundColor = c[6];
        m_titleForegroundColor = c[7];
        m_checkboxBackgroundColor = c[8];
        m_checkboxCheckmarkColor = c[9];
        m_checkboxForegroundColor = c[10];
        m_buttonBackgroundColor = c[11];
        m_buttonForegroundColor = c[12];
        m_buttonDisabledColor = c[13];
        m_buttonDisabledForeground = c[14];
        m_buttonHoveredColor = c[15];
        m_buttonHoveredForeground = c[16];
        m_buttonActivatedColor = c[17];
        m_buttonActiveForeground = c[18];
    }

    void ThemeManager::saveTheme(std::filesystem::path const& path) const {
        matjson::Value json = matjson::Value::object();
        this->applyValues(json);

        auto res = geode::utils::file::writeString(path, json.dump());
        if (res.isErr()) {
            geode::log::error("Failed to save theme file: {}", res.unwrapErr());
        }
    }

    void ThemeManager::saveTheme() const {
        saveTheme(geode::Mod::get()->getSaveDir() / "theme.json");
    }

    void ThemeManager::applyValues(matjson::Value& json, bool flatten) const {
        // tech debt my beloved
        matjson::Value *detailsPtr, *blurPtr, *otherPtr, *colorsPtr;
        if (flatten) {
            detailsPtr = &json;
            blurPtr = &json;
            otherPtr = &json;
            colorsPtr = &json;
        } else {
            json.set("details", matjson::Value::object());
            json.set("blur", matjson::Value::object());
            json.set("other", matjson::Value::object());
            json.set("colors", matjson::Value::object());
            detailsPtr = &json["details"];
            blurPtr = &json["blur"];
            otherPtr = &json["other"];
            colorsPtr = &json["colors"];
        }

        auto& details = *detailsPtr;
        auto& blur = *blurPtr;
        auto& other = *otherPtr;
        auto& colors = *colorsPtr;

        details["name"] = m_themeName;
        details["description"] = m_themeDescription;
        details["author"] = m_themeAuthor;
        details["renderer"] = static_cast<int>(m_renderer);
        details["layout"] = static_cast<int>(m_layoutMode);
        details["style"] = static_cast<int>(m_componentTheme);
        details["schema"] = m_schemaVersion;

        blur["blurEnabled"] = m_enableBlur;
        blur["blurSpeed"] = m_blurSpeed;
        blur["blurRadius"] = m_blurRadius;

        other["uiScale"] = m_uiScale;
        other["font"] = m_selectedFont;
        other["fontSize"] = m_fontSize;
        other["borderSize"] = m_borderSize;
        other["framePadding"] = m_framePadding;
        other["frameRounding"] = m_frameRounding;
        other["windowMargin"] = m_windowMargin;
        other["windowRounding"] = m_windowRounding;
        other["windowPadding"] = m_windowPadding;
        other["verticalSpacing"] = m_verticalSpacing;
        other["horizontalSpacing"] = m_horizontalSpacing;
        other["verticalInnerSpacing"] = m_verticalInnerSpacing;
        other["horizontalInnerSpacing"] = m_horizontalInnerSpacing;
        other["indentSpacing"] = m_indentSpacing;

        colors["backgroundColor"] = m_backgroundColor;
        colors["frameBackground"] = m_frameBackground;
        colors["foregroundColor"] = m_foregroundColor;
        colors["disabledColor"] = m_disabledColor;
        colors["searchedColor"] = m_searchedColor;
        colors["borderColor"] = m_borderColor;
        colors["titleBackgroundColor"] = m_titleBackgroundColor;
        colors["titleForegroundColor"] = m_titleForegroundColor;
        colors["checkboxBackgroundColor"] = m_checkboxBackgroundColor;
        colors["checkboxCheckmarkColor"] = m_checkboxCheckmarkColor;
        colors["checkboxForegroundColor"] = m_checkboxForegroundColor;
        colors["buttonBackgroundColor"] = m_buttonBackgroundColor;
        colors["buttonForegroundColor"] = m_buttonForegroundColor;
        colors["buttonDisabledColor"] = m_buttonDisabledColor;
        colors["buttonDisabledForeground"] = m_buttonDisabledForeground;
        colors["buttonHoveredColor"] = m_buttonHoveredColor;
        colors["buttonHoveredForeground"] = m_buttonHoveredForeground;
        colors["buttonActivatedColor"] = m_buttonActivatedColor;
        colors["buttonActiveForeground"] = m_buttonActiveForeground;

        if (flatten) { // flatten is only ever used for temp config
            json["accent"] = m_titleBackgroundColor;
            json["background"] = m_backgroundColor;
        }
    }

    bool ThemeManager::importTheme(std::filesystem::path const& path) {
        return false;
    }

    void ThemeManager::exportTheme(std::filesystem::path const& path) {}

    float ThemeManager::getGlobalScale() const {
        auto ret = m_uiScale * imgui::DEFAULT_SCALE;
        if (config::get<"interface.dpi-scaling", bool>()) {
            ret *= config::getTemp<"ui.scale", double>(1.f);
        } else {
            GEODE_MACOS(ret /= geode::utils::getDisplayFactor();)
        }
        // A very large window/display factor multiplied by the manual UI scale
        // used to produce unusable multi-hundred-pixel widgets. Keep the
        // slider responsive while bounding the effective rendered scale.
        if (!std::isfinite(ret)) return 1.f;
        return std::clamp(ret, 0.5f, 2.5f);
    }

    std::optional<ThemeMeta> ThemeManager::checkTheme(std::filesystem::path const& path) {
        auto res = geode::utils::file::readJson(path);
        if (res.isErr()) {
            return std::nullopt;
        }

        auto json = res.unwrap();
        auto details = json["details"];
        auto schema = json_try_get<int>(details, "schema");
        if (!schema || *schema != THEME_SCHEMA_VERSION) return std::nullopt;
        auto name = json_try_get<std::string>(details, "name");
        if (!name) return std::nullopt;
        Color main(0.08f, 0.12f, 0.2f);
        Color accent(0.22f, 0.72f, 1.0f);
        auto mainText = json_try_get<std::string>(json["colors"], "backgroundColor");
        auto colorText = json_try_get<std::string>(json["colors"], "titleBackgroundColor");
        if (mainText) main = Color::fromString(*mainText);
        if (colorText) accent = Color::fromString(*colorText);

        return ThemeMeta{std::move(name).value(), path, main, accent};
    }

    std::vector<ThemeMeta> ThemeManager::listAvailableThemes() {
        std::vector<ThemeMeta> themes;
        auto globThemes = [&](std::filesystem::path const& path) {
            std::error_code ec;
            std::filesystem::create_directories(path, ec);
            if (ec) {
                geode::log::warn("Failed to create themes directory {}: {}", path, ec.message());
                return;
            }
            for (auto& entry : std::filesystem::directory_iterator(path, ec)) {
                if (entry.path().extension() != ".json") continue;
                if (auto theme = checkTheme(entry.path()))
                    themes.push_back(*theme);
            }
            if (ec) {
                geode::log::warn("Failed to list themes in {}: {}", path, ec.message());
            }
        };

        auto resources = geode::Mod::get()->getResourcesDir();
        globThemes(resources);
        globThemes(resources / "Themes");
        globThemes(geode::Mod::get()->getConfigDir() / "themes");

        std::ranges::sort(themes, [](ThemeMeta const& lhs, ThemeMeta const& rhs) {
            // Keep the shipped Signal Tide palette first, then list installed palettes
            // by name so built-in and user-imported themes stay predictable.
            bool const leftIsDefault = lhs.path.filename() == "signal-tide.json";
            bool const rightIsDefault = rhs.path.filename() == "signal-tide.json";
            if (leftIsDefault != rightIsDefault) return leftIsDefault;
            if (lhs.name != rhs.name) return lhs.name < rhs.name;
            return lhs.path < rhs.path;
        });

        return themes;
    }

    void ThemeManager::applyAccentColor(Color const& color) {
        auto isDark = color.luminance() < 0.5f;
        auto foreground = isDark ? Colors::WHITE : Colors::BLACK;

        m_disabledColor = isDark ? foreground.darken(0.4f) : foreground.lighten(0.4f);
        m_titleBackgroundColor = color;
        m_titleForegroundColor = foreground;
        // m_checkboxCheckmarkColor = color;
        m_buttonBackgroundColor = color;
        m_buttonForegroundColor = foreground;
        m_buttonDisabledColor = isDark ? color.lighten(0.3f) : color.darken(0.3f);
        m_buttonDisabledForeground = isDark ? foreground.darken(0.3f) : foreground.lighten(0.3f);
        m_buttonHoveredColor = isDark ? color.lighten(0.1f) : color.darken(0.1f);
        m_buttonHoveredForeground = foreground;
        m_buttonActivatedColor = isDark ? color.lighten(0.2f) : color.darken(0.2f);
        m_buttonActiveForeground = foreground;
    }

    void ThemeManager::applyBackgroundColor(Color const& color) {
        auto isDark = color.luminance() < 0.5f;
        auto foreground = isDark ? Colors::WHITE : Colors::BLACK;

        m_backgroundColor = color;
        m_frameBackground = isDark ? color.lighten(0.1f) : color.darken(0.1f);
        m_borderColor = color.lighten(0.2f);
        m_foregroundColor = foreground;
        m_checkboxForegroundColor = foreground;
        m_checkboxBackgroundColor = color.lighten(0.1f);
    }

    void ThemeManager::setRenderer(RendererType renderer) {
        auto& engine = Engine::get();
        if (engine.isInitialized()) {
            engine.setRenderer(renderer);
        }
        m_renderer = renderer;
    }

    void ThemeManager::setLayoutMode(imgui::LayoutMode mode) {
        if (auto imgui = imgui::ImGuiRenderer::get()) {
            geode::log::debug("ThemeManager::setLayoutMode - setting new layout");
            imgui->setLayoutMode(mode);
        }
        m_layoutMode = mode;
    }

    void ThemeManager::setComponentTheme(imgui::ComponentTheme theme) {
        if (auto imgui = imgui::ImGuiRenderer::get()) {
            imgui->setComponentTheme(theme);
        }
        m_componentTheme = theme;
    }

    void ThemeManager::setUIScale(float value) {
        m_uiScale = std::clamp(value, 0.75f, 2.f);
    }

    void ThemeManager::setSelectedFont(std::string value) {
        if (auto imgui = imgui::ImGuiRenderer::get()) {
            imgui->getFontManager().setFont(value);
        }
        m_selectedFont = std::move(value);
    }

    void ThemeManager::setSelectedFont(int index) {
        auto fonts = getFontNames();
        if (fonts.size() <= index) return;
        setSelectedFont(fonts[index]);
    }

    std::vector<std::string> ThemeManager::getFontNames() {
        auto fonts = imgui::FontManager::fetchAvailableFonts();
        std::vector<std::string> result;
        result.reserve(fonts.size());
        for (auto& font : fonts) {
            result.emplace_back(font.getName());
        }
        return result;
    }

    void ThemeManager::setFontSize(float value) {
        m_fontSize = std::clamp(value, 10.f, 64.f);
    }

    void ThemeManager::setBlurEnabled(bool value) {
        bool changed = m_enableBlur != value;
        m_enableBlur = value;
        config::set("interface.blurEnabled", value);
        config::save();
        blur::toggle(value && m_renderer != RendererType::Cocos2d);

        // The GL targets are created on the render thread. Rebuild them when
        // enabling blur so the preference also recovers after renderer/context
        // changes that happened while blur was switched off.
        if (value) {
            geode::queueInMainThread(blur::cleanup);
        }
        if (changed) saveTheme();
    }
}

