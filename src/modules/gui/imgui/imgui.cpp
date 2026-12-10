#include <modules/gui/namespace.hpp>
#include "imgui.hpp"
#include <imgui-cocos.hpp>
#include <utils.hpp>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <cmath>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/base-component.hpp>
#include <modules/gui/theming/manager.hpp>
#include <modules/i18n/translations.hpp>
#include <modules/life/LifeOverlay.hpp>

#include "components/gruvbox/gruvbox.hpp"
#include "components/megahack/megahack.hpp"
#include "components/openhack/openhack.hpp"
#include "components/reverb/reverb.hpp"
#include "layouts/panel.hpp"
#include "layouts/sidebar.hpp"
#include "layouts/tabbed.hpp"

namespace {
    reverb::ui::ThemePalette blendPalette(
        reverb::ui::ThemePalette const& from,
        reverb::ui::ThemePalette const& to,
        float amount
    ) {
        reverb::ui::ThemePalette result;
        amount = std::clamp(amount, 0.f, 1.f);
        for (size_t i = 0; i < result.colors.size(); ++i) {
            auto const& a = from.colors[i];
            auto const& b = to.colors[i];
            result.colors[i] = reverb::ui::Color(
                a.r + (b.r - a.r) * amount,
                a.g + (b.g - a.g) * amount,
                a.b + (b.b - a.b) * amount,
                a.a + (b.a - a.a) * amount
            );
        }
        return result;
    }

    float smoothStep(float value) {
        value = std::clamp(value, 0.f, 1.f);
        return value * value * (3.f - 2.f * value);
    }
}

#ifdef REVERB_DEBUG_BUILD
#include <modules/debug/benchmark.hpp>
#include <modules/keybinds/manager.hpp>

static bool isTracingPopupOpen = false;

void showTracingPopup() {
    using namespace reverb;
    static auto _ = [] {
        auto& keybind = keybinds::Manager::get()->addListener("debug.tracing", [](auto evt) {
            if (evt.down) {
                isTracingPopupOpen = !isTracingPopupOpen;
                if (auto imgui = reverb::ui::imgui::ImGuiRenderer::get())
                    imgui->refreshDisplayState();
            }
        });
        keybind.setKey(keybinds::Keys::F3);
        return 0;
    }();

    if (!isTracingPopupOpen) return;

    if (ImGui::Begin("Profiler", &isTracingPopupOpen)) {
        auto& tabs = debug::Profiler::getTimes();
        ImGui::Text("Total profilers: %zu", tabs.size());
        if (ImGui::BeginTabBar("TracingTabs")) {
            for (auto const& [tab, data] : tabs) {
                auto ind = tab.find_first_of(')');
                auto name = tab.substr(ind + 1);

                if (ImGui::BeginTabItem(name.c_str())) {
                    ImGui::Text("Function: %s", name.c_str());
                    auto filename = tab.substr(1, ind);
                    ImGui::Text("File: %s", filename.c_str());

                    if (data.empty()) {
                        ImGui::Text("No data available.");
                        ImGui::EndTabItem();
                        continue;
                    }

                    std::vector<float> times;
                    times.reserve(data.size());
                    auto it = data.begin();
                    float minTime = *it;
                    float maxTime = *it;
                    while (it != data.end()) {
                        times.push_back(*it);
                        if (*it < minTime) minTime = *it;
                        if (*it > maxTime) maxTime = *it;
                        ++it;
                    }

                    // build a graph
                    auto availableSize = ImGui::GetContentRegionAvail();
                    ImGui::PlotLines("##graph", times.data(), times.size(), 0, nullptr, minTime, maxTime, ImVec2(availableSize.x, 100));

                    ImGui::Text("Average: %.3f us", debug::Profiler::averageTimeFor(tab) / 1000.f);

                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}
#endif

namespace reverb::ui::imgui {
    bool ImGuiRenderer::s_initialized = false;

    std::string_view FontManager::FontMetadata::getName() const {
        return m_name;
    }

    ImFont* FontManager::FontMetadata::get() {
        if (m_font) return m_font;

        this->load();
        return m_font;
    }

    ImWchar const* getDefaultRange() {
        static constexpr ImWchar ranges[] = {
            0x0020, 0x00FF, // Basic Latin + Latin Supplement
            0x0100, 0x017F, // Latin Extended-A
            0,
        };
        return &ranges[0];
    }

    ImWchar const* getGlyphRange(i18n::GlyphRange range) {
        switch (range) {
            case i18n::GlyphRange::Greek: return ImGui::GetIO().Fonts->GetGlyphRangesGreek();
            case i18n::GlyphRange::Korean: return ImGui::GetIO().Fonts->GetGlyphRangesKorean();
            case i18n::GlyphRange::Japanese: return ImGui::GetIO().Fonts->GetGlyphRangesJapanese();
            case i18n::GlyphRange::ChineseFull: return ImGui::GetIO().Fonts->GetGlyphRangesChineseFull();
            case i18n::GlyphRange::ChineseSimplified: return ImGui::GetIO().Fonts->GetGlyphRangesChineseSimplifiedCommon();
            case i18n::GlyphRange::Cyrillic: return ImGui::GetIO().Fonts->GetGlyphRangesCyrillic();
            case i18n::GlyphRange::Thai: return ImGui::GetIO().Fonts->GetGlyphRangesThai();
            case i18n::GlyphRange::Vietnamese: return ImGui::GetIO().Fonts->GetGlyphRangesVietnamese();
            default: return getDefaultRange();
        }
    }

    void FontManager::FontMetadata::load() {
        auto fontSize = ThemeManager::get()->getFontSize() * DEFAULT_SCALE;
        std::ifstream file(m_path, std::ios::binary);
        if (!file.is_open()) {
            geode::log::error("Failed to open font file: {}", m_path);
            return;
        }

        file.seekg(0, std::ios::end);
        auto size = file.tellg();
        file.seekg(0, std::ios::beg);
        if (size <= 0) {
            geode::log::error("Font file is empty: {}", m_path);
            return;
        }

        auto data = new uint8_t[size]; // ImGui takes ownership
        file.read(reinterpret_cast<char*>(data), size);
        if (!file) {
            geode::log::error("Failed to read font file: {}", m_path);
            delete[] data;
            return;
        }
        file.close();

        m_font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
            data, size, fontSize,
            nullptr, getGlyphRange(i18n::getRequiredGlyphRanges())
        );
    }

    FontManager* FontManager::get() {
        auto imgui = ImGuiRenderer::get();
        return imgui ? &imgui->getFontManager() : nullptr;
    }

    std::vector<FontManager::FontMetadata> FontManager::fetchAvailableFonts() {
        std::vector<FontMetadata> result;
        auto globFonts = [&](std::filesystem::path const& path) {
            std::error_code ec;
            std::filesystem::create_directories(path, ec);
            if (ec) {
                geode::log::warn("Failed to create fonts directory {}: {}", path, ec.message());
                return;
            }
            for (auto& entry : std::filesystem::directory_iterator(path, ec)) {
                if (entry.path().extension() != ".ttf") continue;
                auto filename = geode::utils::string::pathToString(entry.path().stem());
                // A theme font can be bundled with Reverb or dropped into the
                // user's config/fonts folder. Ignore duplicate names so the
                // combo always maps to one stable font choice.
                if (std::ranges::any_of(result, [&](FontMetadata const& font) {
                    return font.getName() == filename;
                })) continue;
                FontMetadata font{filename, entry.path()};
                result.push_back(font);
            }
            if (ec) {
                geode::log::warn("Failed to list fonts in {}: {}", path, ec.message());
            }
        };

        auto const resources = geode::Mod::get()->getResourcesDir();
        globFonts(resources);
        globFonts(resources / "Fonts");
        globFonts(geode::Mod::get()->getConfigDir() / "fonts");

        std::ranges::sort(result, {}, &FontMetadata::getName);

        return result;
    }

    void FontManager::fetchFonts() {
        m_availableFonts = fetchAvailableFonts();
    }

    std::vector<FontManager::FontMetadata> const& FontManager::getAvailableFonts() {
        return m_availableFonts;
    }

    void FontManager::init() {
        this->fetchFonts();

        // load all fonts
        for (auto& font : m_availableFonts) {
            font.load();
        }

        // pick current font
        this->setFont(ThemeManager::get()->getSelectedFont());
    }

    void FontManager::setFont(std::string_view name) {
        if (m_availableFonts.empty()) {
            geode::log::warn("Tried to select a non-existent font: {}", name);
            return;
        }

        for (int i = 0; i < m_availableFonts.size(); i++) {
            if (m_availableFonts[i].getName() != name)
                continue;

            m_selectedFontIndex = i;
            ImGui::GetIO().FontDefault = getFont().get();
            config::setTemp("fontIndex", i);
            return;
        }
    }

    void ImGuiRenderer::init() {
        if (s_initialized) return;

        // first call will initialize the layout/theme
        setLayoutMode(ThemeManager::get()->getLayoutMode());
        setComponentTheme(ThemeManager::get()->getComponentTheme());

        ImGuiCocos::get()
            .setup([this] {
                auto& io = ImGui::GetIO();
                auto& style = ImGui::GetStyle();
                io.IniFilename = nullptr;
                // disable error recovery tooltip and logs
                io.ConfigErrorRecoveryEnableTooltip = false;
                io.ConfigErrorRecoveryEnableDebugLog = false;
                style.DisplaySafeAreaPadding = ImVec2(0, 0);
                if (m_theme) m_theme->init();
                m_fontManager.init();
                if (m_layout) m_layout->restoreWindowPositions();
            })
            .draw([this] {
                if (!s_initialized) return;
                ImGuiCocos::get().setInputMode(ImGuiCocos::InputMode::Default);
                draw();
                drawFinished();
            });

        s_initialized = true;
    }

    void ImGuiRenderer::updateTabs() {
        // init will recreate all tabs
        if (m_layout) m_layout->init();
    }

    void ImGuiRenderer::draw() {
        auto displaySize = ImGui::GetIO().DisplaySize;
        auto scale = std::min(displaySize.x / 1920.f, displaySize.y / 1080.f);
        // Display size is stable for nearly every frame. Avoid rewriting the
        // temporary config map continuously; refresh only when resolution changes.
        static float lastScale = -1.f;
        if (displaySize.x > 0.f && displaySize.y > 0.f) {
            scale = std::max(0.5f, scale);
        }
        if (displaySize.x > 0.f && displaySize.y > 0.f && scale != lastScale) {
            config::setTemp("ui.scale", scale);
            lastScale = scale;
        }

        bool wantVisible = m_isOpened;

        m_insideDraw = true;
        if (m_theme && (m_isOpened || m_closeAnimationRemaining > 0.f || !m_popups.empty())) m_theme->update();
        if (m_layout && (m_isOpened || m_closeAnimationRemaining > 0.f)) m_layout->draw();
        if (!m_popups.empty()) {
            bool const panelClosing = !m_isOpened && m_closeAnimationRemaining > 0.f && m_layout &&
                m_layout->getMode() == LayoutMode::Panel;
            if (panelClosing) {
                auto const duration = static_cast<float>(std::clamp(
                    config::get("menu.animationDuration", 0.3), 0.0, 10.0));
                float const progress = duration > 0.f
                    ? smoothStep(std::clamp(m_closeAnimationRemaining / duration, 0.f, 1.f))
                    : 0.f;
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, progress);
                renderPopups();
                ImGui::PopStyleVar();
            } else {
                renderPopups();
            }
        }
        if (life::isOverlayVisible()) {
            ImGuiCocos::get().setInputMode(ImGuiCocos::InputMode::Blocking);
            life::renderOverlayFrame();
        } else {
            // Life can close itself (X button, Escape, end of its close
            // animation). Nothing calls renderOverlayFrame after that, so
            // release its blur, cursor and input capture from here.
            life::syncOverlayState();
        }
        #ifdef REVERB_DEBUG_BUILD
        showTracingPopup();
        #endif
        m_insideDraw = false;
        m_closeAnimationRemaining = std::max(0.f, m_closeAnimationRemaining - ImGui::GetIO().DeltaTime);
        // ImGuiCocos stays initialized while the menu is closed. Clear stale
        // capture flags at the end of the close frame so the backend cannot
        // swallow Geometry Dash's wheel events after a keybind toggles the UI.
        if (!m_isOpened && !life::isOverlayVisible()) {
            auto& io = ImGui::GetIO();
            io.WantCaptureMouse = false;
            io.WantCaptureKeyboard = false;
            io.WantTextInput = false;
        }
        setLayoutMode(m_queuedMode);
    }

    void ImGuiRenderer::toggle() {
        m_isOpened = !m_isOpened;

        if (m_isOpened) {
            m_closeAnimationRemaining = 0.f;
        } else if (config::get<bool>("menu.animateWindows", true)) {
            m_closeAnimationRemaining = static_cast<float>(std::max(0.0, config::get("menu.animationDuration", 0.3)));
        } else {
            m_closeAnimationRemaining = 0.f;
        }

        utils::updateCursorState(m_isOpened);
        m_layout->toggle(m_isOpened);
        refreshDisplayState();
    }

    bool ImGuiRenderer::isToggled() const {
        return m_isOpened;
    }

    std::unique_ptr<Layout> const& ImGuiRenderer::getLayout() const {
        return m_layout;
    }

    void ImGuiRenderer::shutdown() {
        // Do not carry transient interaction state across renderer changes.
        // Pending ImGui popups/after-frame actions belong to the old context.
        m_isOpened = false;
        m_insideDraw = false;
        m_runAfterDrawingQueue.clear();
        m_popups.clear();
        resetAnimatedSettingsPopups();
        ImGuiCocos::get().setInputMode(ImGuiCocos::InputMode::Default);
        ImGuiCocos::get().setVisible(false);
        utils::updateCursorState(false);
        ImGuiCocos::get().destroy();
        s_initialized = false;
    }

    void ImGuiRenderer::setLayoutMode(LayoutMode mode) {
        if (m_layout && m_layout->getMode() == mode) return;
        if (m_insideDraw) {
            // replacing layout during rendering is a bad idea
            // so we queue the change after the frame is finished
            m_queuedMode = mode;
            return;
        }
        switch (mode) {
            case LayoutMode::Tabbed:
                m_layout = std::make_unique<TabbedLayout>();
                break;
            case LayoutMode::Panel:
            case LayoutMode::Sidebar:
                m_layout = std::make_unique<PanelLayout>();
                break;
        }
        m_layout->init();
        if (s_initialized) m_layout->toggle(m_isOpened);
        m_queuedMode = mode;
    }

    void ImGuiRenderer::setComponentTheme(ComponentTheme theme) {
        auto tm = ThemeManager::get();
        if (m_theme && theme == m_theme->getTheme()) return;
        switch (theme) {
            case ComponentTheme::ImGui:
                m_theme = &themes::DEFAULT_THEME;
                break;
            case ComponentTheme::MegaHack:
            default:
                m_theme = &themes::MEGAHACK_THEME;
                break;
            case ComponentTheme::MegaOverlay:
                // Older saved themes may still refer to enum value 2. Render
                // them through the native style instead of reviving old UI.
                m_theme = &themes::REVERB_THEME;
                break;
            case ComponentTheme::Gruvbox:
                m_theme = &themes::GRUVBOX_THEME;
                break;
            case ComponentTheme::OpenHack:
                m_theme = &themes::OPENHACK_THEME;
                break;
            case ComponentTheme::Reverb:
                m_theme = &themes::REVERB_THEME;
                break;
        }
        if (s_initialized) m_theme->init();
    }

    void ImGuiRenderer::visitComponent(Component* component) const {
        if (!m_theme) return;
        component->onUpdate();
        m_theme->visit(component);
    }

    bool ImGuiRenderer::beginWindow(std::string const& title) const {
        if (!m_theme) {
            geode::log::error("beginWindow called without initialized theme");
            return false;
        }
        if (m_themeTransitionActive) {
            constexpr float duration = 0.72f;
            auto const elapsed = std::chrono::duration<float>(
                std::chrono::steady_clock::now() - m_themeTransitionStart
            ).count();
            if (elapsed >= duration) {
                m_themeTransitionActive = false;
                ThemeManager::get()->setPalette(m_themeTransitionTo);
            } else {
                auto const progress = smoothStep(elapsed / duration);
                auto const displayWidth = ImGui::GetIO().DisplaySize.x;
                auto const sweepWidth = std::max(100.f, displayWidth * 0.14f);
                auto const front = -sweepWidth + (displayWidth + sweepWidth * 2.f) * progress;
                auto const knownBounds = m_windowHorizontalBounds.find(title);
                auto const windowLeft = knownBounds != m_windowHorizontalBounds.end()
                    ? knownBounds->second.first : ImGui::GetWindowPos().x;
                auto const windowWidth = knownBounds != m_windowHorizontalBounds.end()
                    ? knownBounds->second.second : ImGui::GetWindowSize().x;
                auto const localProgress = smoothStep(
                    (front - windowLeft + sweepWidth * 0.5f) /
                    std::max(windowWidth + sweepWidth, 1.f)
                );
                ThemeManager::get()->setPalette(
                    blendPalette(m_themeTransitionFrom, m_themeTransitionTo, localProgress)
                );
            }
            // Components read ThemeManager colors; ImGui reads the style copy.
            // Update both before opening this panel so they cross the sweep as one.
            m_theme->update();
        }
        m_transitionWindowTitle = title;
        return m_theme->beginWindow(title);
    }

    void ImGuiRenderer::endWindow() const {
        if (!m_theme) return;
        bool restoreThemeStyle = false;

        if (m_themeTransitionActive) {
            constexpr float duration = 0.72f;
            float const elapsed = std::chrono::duration<float>(
                std::chrono::steady_clock::now() - m_themeTransitionStart
            ).count();
            if (elapsed >= duration) {
                m_themeTransitionActive = false;
                ThemeManager::get()->setPalette(m_themeTransitionTo);
                restoreThemeStyle = true;
            } else {
                // This narrow highlight marks the same front as the palette
                // transition without tinting controls across the whole panel.
                float const progress = smoothStep(elapsed / duration);
                float const screenWidth = ImGui::GetIO().DisplaySize.x;
                float const sweepWidth = std::max(100.f, screenWidth * 0.14f);
                float const front = -sweepWidth + (screenWidth + sweepWidth * 2.f) * progress;
                float const pulse = std::sin(progress * 3.14159265f);
                auto const scale = std::max(ThemeManager::get()->getGlobalScale(), 0.5f);
                auto const pos = ImGui::GetWindowPos();
                auto const size = ImGui::GetWindowSize();
                float const width = std::max(24.f * scale, sweepWidth * 0.34f);
                float const left = front - width * 0.5f;
                auto color = static_cast<ImVec4>(m_themeTransitionTo.colors[6]);
                color.w = pulse * ImGui::GetStyle().Alpha * 0.12f;
                auto edge = color;
                edge.w = 0.f;
                auto* draw = ImGui::GetWindowDrawList();
                float const top = pos.y + 1.f;
                float const bottom = pos.y + size.y - 1.f;
                draw->AddRectFilledMultiColor(ImVec2(left, top), ImVec2(left + width, bottom),
                    ImGui::GetColorU32(edge), ImGui::GetColorU32(color),
                    ImGui::GetColorU32(color), ImGui::GetColorU32(edge));
            }
        }
        auto const windowPos = ImGui::GetWindowPos();
        auto const windowSize = ImGui::GetWindowSize();
        if (!m_transitionWindowTitle.empty()) {
            m_windowHorizontalBounds[m_transitionWindowTitle] = { windowPos.x, windowSize.x };
            m_transitionWindowTitle.clear();
        }
        m_theme->endWindow();
        if (m_themeTransitionActive || restoreThemeStyle) {
            ThemeManager::get()->setPalette(m_themeTransitionTo);
            m_theme->update();
        }
    }

    void ImGuiRenderer::reload() const {
        ImGuiCocos::get().reload();
    }

    void ImGuiRenderer::playThemeSwitchAnimation(ThemePalette from, ThemePalette to) {
        m_themeTransitionStart = std::chrono::steady_clock::now();
        m_themeTransitionFrom = std::move(from);
        m_themeTransitionTo = std::move(to);
        m_themeTransitionActive = true;
    }

    float ImGuiRenderer::updatePanelThemeTransition() const {
        if (!m_themeTransitionActive || !m_theme) return -1.f;

        constexpr float duration = 0.72f;
        float const elapsed = std::chrono::duration<float>(
            std::chrono::steady_clock::now() - m_themeTransitionStart
        ).count();
        if (elapsed >= duration) {
            m_themeTransitionActive = false;
            return 1.f;
        }

        return smoothStep(elapsed / duration);
    }

    void ImGuiRenderer::queueAfterDrawing(Function<void()>&& func) {
        m_runAfterDrawingQueue.push_back(std::move(func));
    }

    void ImGuiRenderer::showPopup(Popup&& popup) {
        m_popups.push_back(std::move(popup));
        refreshDisplayState();
    }

    void ImGuiRenderer::drawFinished() {
        for (auto& f : m_runAfterDrawingQueue) {
            f();
        }
        m_runAfterDrawingQueue.clear();
        refreshDisplayState();
    }

    // https://stackoverflow.com/a/70073137/16349466
    void TextCentered(std::string const& text) {
        float win_width = ImGui::GetWindowSize().x;
        float text_width = ImGui::CalcTextSize(text.c_str()).x;

        // calculate the indentation that centers the text on one line, relative
        // to window left, regardless of the `ImGuiStyleVar_WindowPadding` value
        float text_indentation = (win_width - text_width) * 0.5f;

        // if text is too long to be drawn on one line, `text_indentation` can
        // become too small or even negative, so we check a minimum indentation
        float min_indentation = 20.0f;
        if (text_indentation <= min_indentation) {
            text_indentation = min_indentation;
        }

        ImGui::SameLine(text_indentation);
        ImGui::PushTextWrapPos(win_width - text_indentation);
        ImGui::TextWrapped("%s", text.c_str());
        ImGui::PopTextWrapPos();
    }

    void ImGuiRenderer::renderPopups() {
        std::vector<Popup*> toRemove;

        auto scale = ThemeManager::get()->getGlobalScale();
        constexpr float MIN_POPUP_WIDTH = 400.f;
        constexpr float MAX_POPUP_WIDTH = 600.f;
        constexpr float MIN_POPUP_HEIGHT = 1.f;
        constexpr float MAX_POPUP_HEIGHT = 800.f;

        for (auto& popup : m_popups) {
            auto popupName = fmt::format("{}##{}", popup.getTitle(), popup.getId());
            bool isOpen = false;

            ImGui::OpenPopup(popupName.c_str(), ImGuiPopupFlags_NoOpenOverExistingPopup | ImGuiPopupFlags_NoOpenOverItems);
            ImGui::SetNextWindowSizeConstraints(
                {MIN_POPUP_WIDTH * scale, MIN_POPUP_HEIGHT * scale},
                {MAX_POPUP_WIDTH * scale, MAX_POPUP_HEIGHT * scale}
            );
            if (ImGui::BeginPopupModal(popupName.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                isOpen = true;
                // if (keybinds::isKeyPressed(keybinds::Keys::Escape)) {
                //     ImGui::CloseCurrentPopup();
                //     ImGui::EndPopup();
                //     toRemove.push_back(&popup);
                //     continue;
                // }

                // Main render logic

                // center text horizontally


                if (!popup.isPrompt()) {
                    TextCentered(popup.getMessage());
                    if (m_theme->button(popup.getButton1(), false)) {
                        popup.getCallback()(true);
                        toRemove.push_back(&popup);
                        ImGui::CloseCurrentPopup();
                    }
                    if (!popup.getButton2().empty()) {
                        // TODO: Make an option for same-line buttons
                        // ImGui::SameLine(0, 2);
                        if (m_theme->button(popup.getButton2(), false)) {
                            popup.getCallback()(false);
                            toRemove.push_back(&popup);
                            ImGui::CloseCurrentPopup();
                        }
                    }
                } else {
                    TextCentered(popup.getMessage());
                    ImGui::PushItemWidth(ImGui::GetWindowWidth() - 20);
                    ImGui::InputText("##prompt", &popup.getPromptValue());
                    ImGui::PopItemWidth();
                    if (m_theme->button(popup.getButton1(), false)) {
                        popup.getPromptCallback()(true, popup.getPromptValue());
                        toRemove.push_back(&popup);
                        ImGui::CloseCurrentPopup();
                    }
                    if (!popup.getButton2().empty()) {
                        // TODO: Make an option for same-line buttons
                        // ImGui::SameLine(0, 2);
                        if (m_theme->button(popup.getButton2(), false)) {
                            popup.getPromptCallback()(false, popup.getPromptValue());
                            toRemove.push_back(&popup);
                            ImGui::CloseCurrentPopup();
                        }
                    }
                }

                ImGui::EndPopup();
            }

            if (!isOpen) {
                toRemove.push_back(&popup);
            }
        }

        // remove all popups that are done (compare by id)
        m_popups.erase(std::ranges::remove_if(m_popups, [&](Popup const& p) {
            for (auto* r : toRemove) {
                if (r->getId() == p.getId()) return true;
            }
            return false;
        }).begin(), m_popups.end());
    }

    void ImGuiRenderer::refreshDisplayState() const {
        bool wantVisible = m_isOpened;
        if (m_layout) wantVisible |= m_layout->wantStayVisible();
        wantVisible |= !m_popups.empty();
        wantVisible |= life::isOverlayVisible();
        #ifdef REVERB_DEBUG_BUILD
        wantVisible |= isTracingPopupOpen;
        #endif

        ImGuiCocos::get().setVisible(wantVisible);
    }
}
