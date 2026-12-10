#include <modules/gui/namespace.hpp>
#include "theme.hpp"

#include <imgui-cocos.hpp>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/theming/manager.hpp>
#include <modules/i18n/translations.hpp>
#include <modules/labels/setting.hpp>
#include <modules/labels/variables.hpp>
#include <unordered_map>
#include <string>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <array>

#include <modules/gui/components/button.hpp>
#include <modules/gui/components/color.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/gui/components/filesystem-combo.hpp>
#include <modules/gui/components/float-toggle.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/input-int.hpp>
#include <modules/gui/components/input-text.hpp>
#include <modules/gui/components/int-toggle.hpp>
#include <modules/gui/components/keybind.hpp>
#include <modules/gui/components/label-settings.hpp>
#include <modules/gui/components/label.hpp>
#include <modules/gui/components/radio.hpp>
#include <modules/gui/components/slider.hpp>
#include <modules/gui/components/toggle.hpp>

std::pair<std::optional<std::string>, float> truncateString(std::string_view str, float availWidth, bool canDelete = false) {
    auto labelMaxWidth = availWidth * (canDelete ? 0.5f : 0.6f);
    auto labelSize = ImGui::CalcTextSize(str.data());

    if (labelSize.x > labelMaxWidth) {
        auto labelEnd = 0;

        while (labelEnd != str.size()) {
            auto labelStr = fmt::format("{}...", str.substr(0, labelEnd));
            auto newSize = ImGui::CalcTextSize(labelStr.c_str());

            if (newSize.x > labelMaxWidth - 20)
                break;

            labelEnd++;
        }

        return {
            fmt::format("{}...", str.substr(0, labelEnd)),
            labelMaxWidth
        };
    }

    return { std::nullopt, labelMaxWidth };
}

namespace reverb::ui::imgui {

    namespace {
        struct SettingsPopupPosition {
            ImVec2 ownerPosition{};
            ImVec2 popupPosition{};
            bool active = false;
        };

        std::unordered_map<ImGuiID, SettingsPopupPosition> s_settingsPopupPositions;
        std::array<float, 43> s_lastStyleInputs{};
        bool s_hasStyleInputs = false;
    }

    bool beginAnimatedSettingsPopup(std::string const& popupName) {
        auto* renderer = ImGuiRenderer::get();
        auto const id = ImGui::GetID(popupName.c_str());
        auto const ownerPosition = ImGui::GetWindowPos();
        auto isOpen = ImGui::IsPopupOpen(popupName.c_str());
        auto stateIt = s_settingsPopupPositions.find(id);

        bool const followingOwner = renderer && renderer->isClosing() && isOpen &&
            stateIt != s_settingsPopupPositions.end() && stateIt->second.active;
        if (followingOwner) {
            auto const delta = ImVec2(ownerPosition.x - stateIt->second.ownerPosition.x,
                                      ownerPosition.y - stateIt->second.ownerPosition.y);
            ImGui::SetNextWindowPos(ImVec2(stateIt->second.popupPosition.x + delta.x,
                                           stateIt->second.popupPosition.y + delta.y), ImGuiCond_Always);
        }

        bool const isLabelPopup = popupName.starts_with("label-setting-");
        auto const* viewport = ImGui::GetMainViewport();
        auto const workPos = viewport ? viewport->WorkPos : ImVec2(0.f, 0.f);
        auto const workSize = viewport ? viewport->WorkSize : ImGui::GetIO().DisplaySize;
        auto const uiScale = std::max(ThemeManager::get()->getGlobalScale(), 0.5f);
        if (isLabelPopup) {
            // Apply the cap before BeginPopup calculates its auto-fit size.
            // Resizing after drawing only clips the settings page and does not
            // give ImGui a chance to create a scrollable viewport.
            auto const edge = 16.f * uiScale;
            auto const maxWidth = std::max(1.f,
                std::min(420.f * uiScale, workSize.x - edge));
            auto const maxHeight = std::max(1.f,
                std::min(720.f * uiScale, workSize.y - edge));
            ImGui::SetNextWindowSizeConstraints(
                ImVec2(std::min(260.f * uiScale, maxWidth), 120.f * uiScale),
                ImVec2(maxWidth, maxHeight),
                nullptr
            );
        }

        auto begun = ImGui::BeginPopup(
            popupName.c_str(),
            isLabelPopup ? ImGuiWindowFlags_AlwaysVerticalScrollbar : ImGuiWindowFlags_None
        );
        if (begun && followingOwner) {
            // Closing: ride along with the window that owns this popup. The
            // on-screen clamp below used to run here too and pinned wide popups
            // (label settings) to the screen edge while their window flew off,
            // then they vanished all at once. Keep the last open position as the
            // reference so the offset stays the same for the whole animation.
            return true;
        }
        if (begun) {
            // Popups are allowed to auto-size from their contents. Keep their
            // final rectangle inside the actual viewport even when a long
            // localized label or a tall Events page asks for more room than
            // the opening anchor can provide.
            auto const displaySize = workSize;
            auto popupSize = ImGui::GetWindowSize();
            auto const edge = 8.f * uiScale;
            auto const maxWidth = std::min((isLabelPopup ? 420.f : 480.f) * uiScale,
                                           std::max(120.f * uiScale, displaySize.x - edge * 2.f));
            auto const maxHeight = std::max(100.f * uiScale, displaySize.y - edge * 2.f);
            if (popupSize.x > maxWidth || popupSize.y > maxHeight) {
                popupSize.x = std::min(popupSize.x, maxWidth);
                popupSize.y = std::min(popupSize.y, maxHeight);
                ImGui::SetWindowSize(popupSize, ImGuiCond_Always);
            }
            auto popupPosition = ImGui::GetWindowPos();
            popupPosition.x = std::clamp(popupPosition.x, workPos.x + edge,
                std::max(workPos.x + edge, workPos.x + displaySize.x - popupSize.x - edge));
            popupPosition.y = std::clamp(popupPosition.y, workPos.y + edge,
                std::max(workPos.y + edge, workPos.y + displaySize.y - popupSize.y - edge));
            ImGui::SetWindowPos(popupPosition, ImGuiCond_Always);
            auto& state = s_settingsPopupPositions[id];
            state.ownerPosition = ownerPosition;
            state.popupPosition = popupPosition;
            state.active = true;
        } else if (!ImGui::IsPopupOpen(popupName.c_str())) {
            if (stateIt != s_settingsPopupPositions.end())
                s_settingsPopupPositions.erase(stateIt);
        }
        return begun;
    }

    void resetAnimatedSettingsPopups() {
        s_settingsPopupPositions.clear();
    }

    static std::string s_pendingKeybindCapture;

    static float acceleratedDragSpeed(float baseSpeed) {
        auto const& io = ImGui::GetIO();
        if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left) || io.DeltaTime <= 0.f) return baseSpeed;
        // Scale per-pixel drag speed with cursor velocity so a quick sweep changes
        // large ranges faster, while slow movement remains precise. Cap at 8x.
        auto pixelsPerSecond = std::abs(io.MouseDelta.x) / io.DeltaTime;
        auto factor = 1.f + std::min(pixelsPerSecond / 1200.f, 7.f);
        return baseSpeed * factor;
    }

    std::vector<std::string> THEME_NAMES = { "Violet Current" };
    std::vector<ComponentTheme> THEME_VALUES = { ComponentTheme::MegaHack };

    void Theme::visit(Component* component) const {

#define CASE(x) case ComponentType::x: \
    this->visit##x(static_cast<x##Component*>(component)); break

        bool dimForSearch = config::getTemp<bool>("search.active", false) &&
            !(component->getFlags() & ComponentFlags::SearchedFor) &&
            component->getId() != "search";
        if (dimForSearch) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.34f);
        ImGui::PushID(component->getId().c_str());
        switch (component->getType()) {
            default: break;
            CASE(Label); CASE(Toggle);
            CASE(RadioButton); CASE(Combo);
            CASE(Slider); CASE(InputFloat);
            CASE(InputInt); CASE(FloatToggle);
            CASE(InputText); CASE(Color);
            CASE(Button); CASE(Keybind);
            CASE(LabelSettings); CASE(FilesystemCombo);
            CASE(IntToggle);
        }
        ImGui::PopID();
        if (dimForSearch) ImGui::PopStyleVar();

#undef CASE
    }

    void Theme::handleTooltip(std::string const& text) {
        if (text.empty()) return;
        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) return;

        auto* tm = ThemeManager::get();
        auto const scale = std::max(tm->getGlobalScale(), 0.5f);
        auto const displaySize = ImGui::GetIO().DisplaySize;
        auto const margin = 8.f * scale;
        auto const padding = 8.f * scale;
        auto const maxWidth = std::max(80.f, std::min(420.f * scale, displaySize.x - margin * 2.f));
        auto const maxTextWidth = std::max(48.f, maxWidth - padding * 2.f);
        auto const translated = i18n::get(text);
        auto const measured = ImGui::CalcTextSize(translated.data(), nullptr, false, maxTextWidth);
        auto const tooltipWidth = std::min(maxWidth, measured.x + padding * 2.f);
        auto const tooltipHeight = std::min(displaySize.y - margin * 2.f, measured.y + padding * 2.f);
        auto const mouse = ImGui::GetMousePos();
        auto const gap = 12.f * scale;
        auto x = mouse.x + gap;
        auto y = mouse.y + gap;
        if (x + tooltipWidth > displaySize.x - margin) x = mouse.x - gap - tooltipWidth;
        if (y + tooltipHeight > displaySize.y - margin) y = mouse.y - gap - tooltipHeight;
        x = std::clamp(x, margin, std::max(margin, displaySize.x - tooltipWidth - margin));
        y = std::clamp(y, margin, std::max(margin, displaySize.y - tooltipHeight - margin));

        ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
        ImGui::SetNextWindowSizeConstraints(ImVec2(0.f, 0.f), ImVec2(maxWidth, displaySize.y - margin * 2.f));
        ImGui::SetNextWindowBgAlpha(0.97f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));
        ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(tm->getForegroundColor()));
        if (ImGui::BeginTooltip()) {
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + maxTextWidth);
            ImGui::TextWrapped("%s", translated.data());
            ImGui::PopTextWrapPos();
            auto const actual = ImGui::GetWindowSize();
            auto const actualPos = ImGui::GetWindowPos();
            auto const fitX = std::clamp(actualPos.x, margin, std::max(margin, displaySize.x - actual.x - margin));
            auto const fitY = std::clamp(actualPos.y, margin, std::max(margin, displaySize.y - actual.y - margin));
            if (fitX != actualPos.x || fitY != actualPos.y)
                ImGui::SetWindowPos(ImVec2(fitX, fitY), ImGuiCond_Always);
            ImGui::EndTooltip();
        }
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
    }

    void Theme::handleKeybindMenu(std::string_view id) {
        auto popupId = fmt::format("##context-menu-{}", id);
        if (
            ImGui::IsItemClicked(1) ||
            (ImGui::IsItemClicked(0) && (keybinds::getCurrentModifiers() & geode::KeyboardModifier::Shift))
        ) {
            ImGui::OpenPopup(popupId.c_str());
        }

        if (ImGui::BeginPopup(popupId.c_str())) {
            auto keybinds = keybinds::Manager::get();
            auto keybind = keybinds->getKeybind(id);

            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));

            if (keybind.has_value()) {
                auto& keybindRef = keybind->get();
                auto settingKey = fmt::format("keybind.{}.key", id);
                auto current = keybinds::keyToString(config::get<keybinds::KeybindProps>(settingKey, keybinds::Keys::None));
                if (keybindRef.isInitialized()) {
                    auto currentLabel = fmt::format("Current: {}", current);
                    ImGui::MenuItem(currentLabel.c_str(), nullptr, false, false);
                    if (ImGui::MenuItem("Change Keybind...")) {
                        s_pendingKeybindCapture = settingKey;
                        auto emptyKey = keybinds::KeybindProps(keybinds::Keys::None);
                        config::set<keybinds::KeybindProps>(settingKey, emptyKey);
                        keybindRef.setKey(emptyKey);
                    }
                    if (ImGui::MenuItem(i18n::get("keybinds.remove").data())) {
                        keybinds->setKeybindState(id, false);
                    }
                } else if (ImGui::MenuItem(i18n::get("keybinds.add").data())) {
                    keybinds->setKeybindState(id, true);
                    s_pendingKeybindCapture = settingKey;
                }
            }
            ImGui::PopStyleColor();

            ImGui::EndPopup();
        }
    }

    void Theme::init() const {
        s_hasStyleInputs = false;
        auto& style = ImGui::GetStyle();
        style.WindowMenuButtonPosition = ImGuiDir_Left;
        style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
    }

    void Theme::update() const {
        auto tm = ThemeManager::get();
        std::array<float, 43> styleInputs{};
        size_t inputIndex = 0;
        auto push = [&](float value) { styleInputs[inputIndex++] = value; };
        auto pushColor = [&](Color const& color) {
            push(color.r); push(color.g); push(color.b); push(color.a);
        };
        push(tm->getGlobalScale());
        push(tm->getWindowPadding());
        push(tm->getWindowRounding());
        push(tm->getFramePadding());
        push(tm->getFrameRounding());
        push(tm->getHorizontalSpacing());
        push(tm->getVerticalSpacing());
        push(tm->getHorizontalInnerSpacing());
        push(tm->getVerticalInnerSpacing());
        push(tm->getIndentSpacing());
        push(tm->getBorderSize());
        pushColor(tm->getBackgroundColor());
        pushColor(tm->getButtonBackgroundColor());
        pushColor(tm->getButtonHoveredBackground());
        pushColor(tm->getBorderColor());
        pushColor(tm->getForegroundColor());
        pushColor(tm->getTitleBackgroundColor());
        pushColor(tm->getCheckboxCheckmarkColor());
        pushColor(tm->getFrameBackground());

        // Most frames keep the same palette and scale. Avoid rebuilding the
        // complete ImGuiStyle (including its color table) unless an actual
        // theme, scale, or layout metric changed.
        if (s_hasStyleInputs && styleInputs == s_lastStyleInputs) return;
        s_lastStyleInputs = styleInputs;
        s_hasStyleInputs = true;

        auto &style = ImGui::GetStyle();

        ImGui::GetIO().FontGlobalScale = tm->getGlobalScale() * INV_DEFAULT_SCALE;

        style = ImGuiStyle();
        ImGui::StyleColorsDark(&style);

        style.WindowMenuButtonPosition = ImGuiDir_Left;
        style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
        style.DisplaySafeAreaPadding = ImVec2(0, 0);

        // Sizes
        style.WindowPadding = ImVec2(tm->getWindowPadding(), tm->getWindowPadding());
        style.WindowRounding = tm->getWindowRounding();
        style.FramePadding = ImVec2(tm->getFramePadding(), tm->getFramePadding());
        style.FrameRounding = tm->getFrameRounding();
        style.PopupRounding = tm->getFrameRounding();
        style.ItemSpacing = ImVec2(tm->getHorizontalSpacing(), tm->getVerticalSpacing());
        style.ItemInnerSpacing = ImVec2(tm->getHorizontalInnerSpacing(), tm->getVerticalInnerSpacing());
        style.IndentSpacing = tm->getIndentSpacing();
        style.ScrollbarSize = 4.0f;
        style.ScrollbarRounding = 2.0f;
        style.GrabMinSize = 5.0f;
        style.GrabRounding = 3.0f;
        style.WindowBorderSize = tm->getBorderSize();
        style.WindowMinSize = ImVec2(32, 32);
        style.DisplayWindowPadding = ImVec2(0, 0);
        style.ScaleAllSizes(tm->getGlobalScale());
        // ImGui's ScaleAllSizes truncates sub-pixel values. At common DPI
        // scales this turns SeparatorSize into zero, and opening Label
        // Settings then asserts on its first Separator().
        style.SeparatorSize = std::max(1.f, style.SeparatorSize);
        style.SeparatorTextBorderSize = std::max(1.f, style.SeparatorTextBorderSize);

        // Base colors
        auto& colors = style.Colors;
        colors[ImGuiCol_WindowBg] = tm->getBackgroundColor();
        colors[ImGuiCol_PopupBg] = tm->getBackgroundColor();
        colors[ImGuiCol_Button] = tm->getButtonBackgroundColor();
        colors[ImGuiCol_ButtonHovered] = tm->getButtonHoveredBackground();
        colors[ImGuiCol_ButtonActive] = tm->getButtonHoveredBackground();
        colors[ImGuiCol_Border] = tm->getBorderColor();
        colors[ImGuiCol_Text] = tm->getForegroundColor();
        colors[ImGuiCol_TitleBg] = tm->getTitleBackgroundColor();
        colors[ImGuiCol_TitleBgActive] = tm->getTitleBackgroundColor();
        colors[ImGuiCol_TitleBgCollapsed] = tm->getTitleBackgroundColor();
        colors[ImGuiCol_CheckMark] = tm->getCheckboxCheckmarkColor();
        colors[ImGuiCol_FrameBg] = tm->getFrameBackground();
        colors[ImGuiCol_FrameBgHovered] = tm->getFrameBackground();
        colors[ImGuiCol_FrameBgActive] = tm->getFrameBackground();
        colors[ImGuiCol_ScrollbarBg] = ImVec4(0.08f, 0.08f, 0.10f, 1.f);
        colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.36f, 0.37f, 0.42f, 1.f);
        colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.48f, 0.49f, 0.55f, 1.f);
        colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.58f, 0.59f, 0.66f, 1.f);
    }

    bool Theme::beginWindow(std::string const& title) const {
        // Keep the compact dropdown panels wheel-scrollable without showing
        // scrollbar gutters, except for Cosmetic and Level where the reference
        // uses a thin scroll thumb to hint that more modules are available.
        bool const showThinScrollbar = title == "tab.player" || title == "tab.level";
        ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize;
        if (showThinScrollbar) flags |= ImGuiWindowFlags_AlwaysVerticalScrollbar;
        else flags |= ImGuiWindowFlags_NoScrollbar;
        auto tm = ThemeManager::get();
        if (showThinScrollbar)
            ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 4.f * tm->getGlobalScale());
        ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(tm->getTitleForegroundColor()));
        ImGui::PushFont(ImGuiRenderer::get()->getFontManager().getFont().get());
        bool open = ImGui::Begin(i18n::get(title).data(), nullptr, flags);
        if (showThinScrollbar) ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        return open;
    }

    void Theme::endWindow() const {
        ImGui::PopFont();
        ImGui::End();
    }

    void Theme::visitLabel(LabelComponent* label) const {
        if (label->getTitle().empty()) return; // skip empty labels
        if (label->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));
        else
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getForegroundColor()));
        ImGui::TextWrapped("%s", i18n::get(label->getTitle()).data());
        ImGui::PopStyleColor();
    }

    void Theme::visitToggle(ToggleComponent* toggle) const {
        bool toggled = false;
        bool value = toggle->getValue();
        auto title = i18n::get_(toggle->getTitle());

        if (auto options = toggle->getOptions()) {
            toggled = this->checkboxWithSettings(title, value, toggle->getFlags() & ComponentFlags::SearchedFor, [this, options] {
                for (auto& comp : options->getComponents())
                    this->visit(comp.get());
            }, [toggle] {
                handleTooltip(toggle->getDescription());
                if (toggle->hasKeybind())
                    handleKeybindMenu(toggle->getId());
            });
        } else {
            toggled = this->checkbox(title, value, toggle->getFlags() & ComponentFlags::SearchedFor, [toggle] {
                handleTooltip(toggle->getDescription());
                if (toggle->hasKeybind())
                    handleKeybindMenu(toggle->getId());
            });
        }

        if (toggled) {
            toggle->setValue(value);
            toggle->triggerCallback(value);
        }
    }

    void Theme::visitRadioButton(RadioButtonComponent* radio) const {
        int value = radio->getValue();

        if (radio->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        ImGui::PushStyleColor(ImGuiCol_CheckMark, static_cast<ImVec4>(ThemeManager::get()->getCheckboxCheckmarkColor()));
        if (ImGui::RadioButton(i18n::get(radio->getTitle()).data(), &value, radio->getChoice())) {
            radio->setValue(value);
            radio->triggerCallback(value);
        }
        ImGui::PopStyleColor();

        if (radio->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();

        handleTooltip(radio->getDescription());
        if (radio->hasKeybind())
            handleKeybindMenu(fmt::format("{}-{}", radio->getId(), radio->getChoice()));
    }

    void Theme::visitCombo(ComboComponent* combo) const {
        auto& items = combo->getItems();
        int value = combo->getValue();
        auto title = i18n::get(combo->getTitle());

        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * (title.empty() ? .9f : .5f));
        if (value >= items.size()) value = std::clamp(value, 0, static_cast<int>(items.size() - 1));
        auto preview = value < items.size() ? items[value] : "";
        bool themePicker = combo->getId() == "themeIndex";
        static int themeKeyboardTarget = -1;
        static bool themeKeyboardTargetNeedsScroll = false;
        auto uiScale = ThemeManager::get()->getGlobalScale();
        if (themePicker) {
            // Theme rows are deliberately scaled with the selected interface
            // scale; fixed pixel constraints made the popup tiny on HiDPI.
            ImGui::SetNextWindowSizeConstraints(
                ImVec2(250.f * uiScale, 180.f * uiScale), ImVec2(380.f * uiScale, 440.f * uiScale)
            );
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.f * uiScale, 7.f * uiScale));
        }
        auto comboFlags = themePicker ? ImGuiComboFlags_HeightLarge : ImGuiComboFlags_None;
        if (ImGui::BeginCombo(fmt::format("##{}", title).c_str(), preview.c_str(), comboFlags)) {
            static const std::vector<ThemeMeta> themePreviews = ThemeManager::listAvailableThemes();
            if (themePicker) {
                // The visible theme names are custom-drawn over hidden Selectable
                // IDs, so ImGui's built-in list type-to-select cannot inspect them.
                // Keep a short prefix here and cycle repeated letters from the
                // currently selected theme, which makes N, N, N browse N themes.
                static std::string typedPrefix;
                static double lastTypeTime = 0.0;
                static int lastTypedLetter = 0;
                auto const now = ImGui::GetTime();
                if (ImGui::IsWindowAppearing()) {
                    themeKeyboardTarget = value;
                    themeKeyboardTargetNeedsScroll = false;
                    typedPrefix.clear();
                    lastTypedLetter = 0;
                }
                if (now - lastTypeTime > 0.85) {
                    typedPrefix.clear();
                    lastTypedLetter = 0;
                }

                auto& input = ImGui::GetIO().InputQueueCharacters;
                int matched = -1;
                bool cycleRepeatedLetter = false;
                for (int c = 0; c < input.Size; ++c) {
                    auto const codepoint = input[c];
                    if (codepoint > 0x7f || !std::isalpha(static_cast<unsigned char>(codepoint))) continue;
                    auto const letter = std::tolower(static_cast<unsigned char>(codepoint));
                    cycleRepeatedLetter = typedPrefix.size() == 1 &&
                        typedPrefix.front() == letter && lastTypedLetter == letter &&
                        now - lastTypeTime <= 0.85;
                    if (cycleRepeatedLetter) {
                        typedPrefix.assign(1, static_cast<char>(letter));
                    } else {
                        typedPrefix.push_back(static_cast<char>(letter));
                    }
                    lastTypedLetter = letter;
                    lastTypeTime = now;

                    auto const count = static_cast<int>(items.size());
                    int const start = cycleRepeatedLetter && count > 0
                        ? ((themeKeyboardTarget >= 0 ? themeKeyboardTarget : value) + 1) % count : 0;
                    for (int offset = 0; offset < count; ++offset) {
                        auto const index = (start + offset) % count;
                        auto const& item = items[index];
                        if (item.size() < typedPrefix.size()) continue;
                        bool prefixMatches = true;
                        for (size_t j = 0; j < typedPrefix.size(); ++j) {
                            auto const itemChar = std::tolower(static_cast<unsigned char>(item[j]));
                            if (itemChar != typedPrefix[j]) {
                                prefixMatches = false;
                                break;
                            }
                        }
                        if (prefixMatches) {
                            matched = index;
                            break;
                        }
                    }
                }
                if (matched >= 0 && matched != themeKeyboardTarget) {
                    themeKeyboardTarget = matched;
                    themeKeyboardTargetNeedsScroll = true;
                }
            }
            for (int n = 0; n < items.size(); n++) {
                bool const is_selected = (value == n);
                bool const is_keyboard_target = themePicker && themeKeyboardTarget == n;
                bool clicked = false;
                if (themePicker) {
                    auto rowStart = ImGui::GetCursorScreenPos();
                    auto rowHeight = ImGui::GetTextLineHeight() + 12.f * uiScale;
                    auto rowWidth = ImGui::GetContentRegionAvail().x;
                    clicked = ImGui::Selectable(fmt::format("##theme-row-{}", n).c_str(),
                        is_selected || is_keyboard_target, 0, ImVec2(rowWidth, rowHeight));
                    if (is_keyboard_target && themeKeyboardTargetNeedsScroll) {
                        ImGui::SetScrollHereY(0.5f);
                        themeKeyboardTargetNeedsScroll = false;
                    }
                    auto* draw = ImGui::GetWindowDrawList();
                    auto main = n < static_cast<int>(themePreviews.size()) ? static_cast<ImU32>(themePreviews[n].mainColor) : IM_COL32(17, 27, 48, 255);
                    auto accent = n < static_cast<int>(themePreviews.size()) ? static_cast<ImU32>(themePreviews[n].accentColor) : IM_COL32(70, 170, 255, 255);
                    auto scale = uiScale;
                    auto swatchSize = 14.f * scale;
                    auto swatchGap = 4.f * scale;
                    auto right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x - 8.f * scale;
                    auto swatchY = rowStart.y + (rowHeight - swatchSize) * 0.5f;
                    auto first = ImVec2(right - swatchSize * 2.f - swatchGap, swatchY);
                    auto second = ImVec2(right - swatchSize, swatchY);
                    auto frame = IM_COL32(255, 255, 255, 190);
                    draw->AddRectFilled(first, ImVec2(first.x + swatchSize, first.y + swatchSize), main, 3.f * scale);
                    draw->AddRectFilled(second, ImVec2(second.x + swatchSize, second.y + swatchSize), accent, 3.f * scale);
                    draw->AddRect(first, ImVec2(first.x + swatchSize, first.y + swatchSize), frame, 3.f * scale);
                    draw->AddRect(second, ImVec2(second.x + swatchSize, second.y + swatchSize), frame, 3.f * scale);
                    auto textY = rowStart.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f;
                    draw->AddText(ImVec2(rowStart.x + 8.f * scale, textY), ImGui::GetColorU32(ImGuiCol_Text), items[n].c_str());
                } else {
                    clicked = ImGui::Selectable(items[n].c_str(), is_selected);
                }
                if (clicked) {
                    combo->setValue(n);
                    combo->triggerCallback(n);
                    if (themePicker) themeKeyboardTarget = n;
                }

                if (is_selected || is_keyboard_target) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (themePicker) ImGui::PopStyleVar();
        ImGui::PopItemWidth();

        ImGui::SetNextItemWidth(5.f);
        ImGui::SameLine();

        if (combo->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        ImGui::TextWrapped("%s", title.data());

        if (combo->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();

        handleTooltip(combo->getDescription());
    }

    void Theme::visitFilesystemCombo(FilesystemComboComponent* combo) const {
        std::filesystem::path value = combo->getValue();
        auto title = i18n::get(combo->getTitle());

        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * (title.empty() ? .9f : .5f));
        if (ImGui::BeginCombo(fmt::format("##{}", title).c_str(), value.empty() ? "None" : geode::utils::string::pathToString(value.filename().stem()).c_str())) {
            combo->refresh();
            auto const& items = combo->getItems();
            value = combo->getValue();
            ImGui::InputText("##search", combo->getSearchBuffer());
            for (size_t n = 0; n < items.size(); n++) {
                std::string option = geode::utils::string::pathToString(items[n].filename().stem());
                if(geode::utils::string::toLower(option).find(geode::utils::string::toLower(*combo->getSearchBuffer())) != std::string::npos) {
                    bool const is_selected = (value == items[n]);
                    if (ImGui::Selectable(option.c_str(), is_selected)) {
                        auto const index = static_cast<int>(n);
                        combo->setValue(index);
                        combo->triggerCallback(index);
                    }

                    if (is_selected) ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::PopItemWidth();

        ImGui::SetNextItemWidth(5.f);
        ImGui::SameLine();

        if (combo->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        ImGui::TextWrapped("%s", title.data());

        if (combo->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();
    }

    void Theme::visitSlider(SliderComponent* slider) const {
        auto value = slider->getValue();

        if (slider->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.35f);
        if (ImGui::DragFloat(i18n::get(slider->getTitle()).data(), &value, acceleratedDragSpeed(0.01f), slider->getMin(), slider->getMax(), slider->getFormat().c_str(), ImGuiSliderFlags_AlwaysClamp)) {
            slider->setValue(value);
            slider->triggerCallback(value);
        }

        if (slider->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();

        auto description = slider->getDescription();
        handleTooltip(description.empty()
            ? "Drag horizontally; move faster for larger changes. Ctrl-click to type an exact value."
            : description + "\nDrag faster for larger changes; Ctrl-click to type an exact value.");
        ImGui::PopItemWidth();
    }

    void Theme::visitInputFloat(InputFloatComponent* inputFloat) const {
        auto value = inputFloat->getValue();
        auto title = i18n::get(inputFloat->getTitle());
        bool const isScaleControl = inputFloat->getId() == "uiScale";
        bool const isFontSizeControl = inputFloat->getId() == "fontSize";
        bool const isMultiplierControl = inputFloat->getId() == "global.speedhack" ||
            inputFloat->getId() == "global.audiospeed";
        static bool editingScale = false;
        static float scaleEditValue = 1.f;
        static bool focusScaleEditor = false;
        bool const wasDraggingScale = isScaleControl && config::getTemp<bool>("interface.ui-scale.dragging", false);

        // Give number drags a useful hit area in narrow dropdown columns. The
        // old 35% width was too small to adjust precisely, especially at high DPI.
        auto const scale = ThemeManager::get()->getGlobalScale();
        auto const availableWidth = ImGui::GetContentRegionAvail().x;
        ImGui::PushItemWidth(std::min(availableWidth * 0.52f, 112.f * scale));
        auto const controlId = fmt::format("##{}", title);
        bool changed = false;
        if (isScaleControl && editingScale) {
            if (focusScaleEditor) {
                ImGui::SetKeyboardFocusHere();
                focusScaleEditor = false;
            }
            changed = ImGui::InputFloat(controlId.c_str(), &scaleEditValue, 0.f, 0.f, "%.2f",
                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                editingScale = false;
                ImGui::ClearActiveID();
            } else if (changed) {
                value = scaleEditValue;
                editingScale = false;
                focusScaleEditor = false;
            }
        } else {
            changed = ImGui::DragFloat(controlId.c_str(), &value, acceleratedDragSpeed(0.01f),
                inputFloat->getMin(), inputFloat->getMax(), inputFloat->getFormat().c_str(), ImGuiSliderFlags_AlwaysClamp);
            if (isScaleControl && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                editingScale = true;
                focusScaleEditor = true;
                scaleEditValue = value;
            }
        }
        if (changed) {
            value = std::clamp(value, inputFloat->getMin(), inputFloat->getMax());
            inputFloat->setValue(value);
            inputFloat->triggerCallback(value);
            if (isScaleControl) config::setTemp("interface.ui-scale.pending-save", true);
            if (isFontSizeControl) config::setTemp("interface.font-size.pending-reload", true);
        }

        bool const itemActive = ImGui::IsItemActive();
        bool const drawCompactValue = (isScaleControl && !editingScale && !itemActive) ||
            (isMultiplierControl && !itemActive);
        if (isScaleControl) {
            config::setTemp("interface.ui-scale.dragging", itemActive);
            if ((wasDraggingScale || config::getTemp<bool>("interface.ui-scale.pending-save", false)) && !itemActive) {
                ThemeManager::get()->saveTheme();
                config::setTemp("interface.ui-scale.pending-save", false);
            }
        }
        // Rebuild ImGui's font atlas after the drag/edit completes, rather
        // than once per mouse movement. The queued reload is safe after the
        // current draw call and the theme write keeps the choice across runs.
        if (isFontSizeControl && !itemActive &&
            config::getTemp<bool>("interface.font-size.pending-reload", false)) {
            config::setTemp("interface.font-size.pending-reload", false);
            ThemeManager::get()->saveTheme();
            Engine::queueAfterDrawing([] {
                if (auto renderer = ImGuiRenderer::get()) renderer->reload();
            });
        }
        if (drawCompactValue) {
            auto const min = ImGui::GetItemRectMin();
            auto const max = ImGui::GetItemRectMax();
            auto const rounding = ImGui::GetStyle().FrameRounding;
            auto* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(min, max, ImGui::GetColorU32(ImGuiCol_FrameBg), rounding);
            draw->AddRect(min, max, ImGui::GetColorU32(ImGuiCol_Border), rounding);
            std::string displayValue;
            if (isScaleControl) {
                displayValue = fmt::format("x{:.0f}", value);
            } else {
                displayValue = fmt::format("{:.2f}", value);
                while (displayValue.size() > 1 && displayValue.back() == '0') displayValue.pop_back();
                if (!displayValue.empty() && displayValue.back() == '.') displayValue.pop_back();
            }
            auto const textSize = ImGui::CalcTextSize(displayValue.c_str());
            auto const textPos = ImVec2(min.x + ImGui::GetStyle().FramePadding.x,
                min.y + (max.y - min.y - textSize.y) * 0.5f);
            draw->AddText(textPos, ImGui::GetColorU32(ImGuiCol_Text), displayValue.c_str());
        }

        ImGui::SameLine();

        if (inputFloat->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        ImGui::TextWrapped("%s", title.data());

        if (inputFloat->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();

        auto description = inputFloat->getDescription();
        handleTooltip(description.empty()
            ? "Drag horizontally; move faster for larger changes. Ctrl-click to type an exact value."
            : description + "\nDrag faster for larger changes; Ctrl-click to type an exact value.");
        ImGui::PopItemWidth();
    }

    void Theme::visitInputInt(InputIntComponent* inputInt) const {
        auto value = inputInt->getValue();
        auto title = i18n::get(inputInt->getTitle());

        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.35f);
        if (ImGui::DragInt(fmt::format("##{}", title).c_str(), &value, acceleratedDragSpeed(1.f),
                inputInt->getMin(), inputInt->getMax(), "%d", ImGuiSliderFlags_AlwaysClamp)) {
            value = std::clamp(value, inputInt->getMin(), inputInt->getMax());
            inputInt->setValue(value);
            inputInt->triggerCallback(value);
        }

        ImGui::SameLine();

        if (inputInt->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        ImGui::TextWrapped("%s", title.data());

        if (inputInt->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();

        auto description = inputInt->getDescription();
        handleTooltip(description.empty()
            ? "Drag horizontally; move faster for larger changes. Ctrl-click to type an exact value."
            : description + "\nDrag faster for larger changes; Ctrl-click to type an exact value.");
        ImGui::PopItemWidth();
    }

    void Theme::visitIntToggle(IntToggleComponent* intToggle) const {
        auto value = intToggle->getValue();
        auto state = intToggle->getState();
        auto title = i18n::get_(intToggle->getTitle());

        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.35f);
        if (ImGui::DragInt(fmt::format("##{}", title).c_str(), &value, acceleratedDragSpeed(1.f),
                intToggle->getMin(), intToggle->getMax(), "%d", ImGuiSliderFlags_AlwaysClamp)) {
            value = std::clamp(value, intToggle->getMin(), intToggle->getMax());
            intToggle->setValue(value);
            intToggle->triggerCallback(value);
        }
        ImGui::PopItemWidth();

        ImGui::SameLine(0, 1);

        auto description = intToggle->getDescription();
        handleTooltip(description.empty()
            ? "Drag horizontally; move faster for larger changes. Ctrl-click to type an exact value."
            : description + "\nDrag faster for larger changes; Ctrl-click to type an exact value.");

        if (this->checkbox(title, state, intToggle->getFlags() & ComponentFlags::SearchedFor, [intToggle] {
            handleTooltip(intToggle->getDescription());
            if (intToggle->hasKeybind())
                handleKeybindMenu(intToggle->getId());
        })) {
            intToggle->setState(state);
            intToggle->triggerCallback(value);
        }
    }

    void Theme::visitFloatToggle(FloatToggleComponent* floatToggle) const {
        auto value = floatToggle->getValue();
        auto state = floatToggle->getState();
        auto title = i18n::get_(floatToggle->getTitle());

        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.35f);
        if (ImGui::DragFloat(fmt::format("##{}", title).c_str(), &value, acceleratedDragSpeed(0.01f),
                floatToggle->getMin(), floatToggle->getMax(), floatToggle->getFormat().c_str(), ImGuiSliderFlags_AlwaysClamp)) {
            value = std::clamp(value, floatToggle->getMin(), floatToggle->getMax());
            floatToggle->setValue(value);
            floatToggle->triggerCallback(value);
        }
        ImGui::PopItemWidth();

        auto description = floatToggle->getDescription();
        handleTooltip(description.empty()
            ? "Drag horizontally; move faster for larger changes. Ctrl-click to type an exact value."
            : description + "\nDrag faster for larger changes; Ctrl-click to type an exact value.");

        ImGui::SameLine(0, 1);

        auto postDraw = [floatToggle] {
            handleTooltip(floatToggle->getDescription());
            if (floatToggle->hasKeybind())
                handleKeybindMenu(floatToggle->getId());
        };
        bool toggled = false;
        if (auto options = floatToggle->getOptions()) {
            toggled = this->checkboxWithSettings(title, state, floatToggle->getFlags() & ComponentFlags::SearchedFor, [this, options] {
                for (auto& comp : options->getComponents())
                    this->visit(comp.get());
            }, postDraw);
        } else {
            toggled = this->checkbox(title, state, floatToggle->getFlags() & ComponentFlags::SearchedFor, postDraw);
        }
        if (toggled) {
            floatToggle->setState(state);
            floatToggle->triggerCallback(value);
        }
    }

    void Theme::visitInputText(InputTextComponent* inputText) const {
        auto value = inputText->getValue();
        auto title = i18n::get(inputText->getTitle());

        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
        if (ImGui::InputText(fmt::format("##{}", inputText->getTitle()).c_str(), &value)) {
            inputText->setValue(value);
            inputText->triggerCallback(value);
        }
        ImGui::PopItemWidth();

        if (inputText->getFlags() & ComponentFlags::StartWithKeyboardFocus && ImGuiRenderer::get()->getLayout()->canForceKeyboardFocus())
            ImGui::SetKeyboardFocusHere(-1);

        ImGui::SameLine();

        if (inputText->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        // ImGui::PushTextWrapPos(0.0f);
        ImGui::Text("%s", title.data());
        // ImGui::PopTextWrapPos();

        if (inputText->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();

        handleTooltip(inputText->getDescription());
    }

    void Theme::visitColor(ColorComponent* color) const {
        auto value = color->getValue();
        bool changed = false;
        auto title = i18n::get(color->getTitle());

        if (color->hasOpacity()) {
            changed = ImGui::ColorEdit4(fmt::format("##{}", title).c_str(), value.data(), ImGuiColorEditFlags_NoInputs);
        } else {
            changed = ImGui::ColorEdit3(fmt::format("##{}", title).c_str(), value.data(), ImGuiColorEditFlags_NoInputs);
        }

        ImGui::SameLine();

        if (color->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        ImGui::TextWrapped("%s", title.data());

        if (color->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PopStyleColor();

        if (changed) {
            color->setValue(value);
            color->triggerCallback(value);
        }
        handleTooltip(color->getDescription());
    }

    void Theme::visitButton(ButtonComponent* button) const {
        auto title = i18n::get_(button->getTitle());
        if (auto options = button->getOptions()) {
            auto tm = ThemeManager::get();
            // Keep this a single normal action row; the small marker only indicates
            // that the row also opens settings, rather than creating a second button.
            bool open = this->button(title, button->getFlags() & ComponentFlags::SearchedFor);
            if (button->hasOptionsIndicator()) {
                auto const min = ImGui::GetItemRectMin();
                auto const max = ImGui::GetItemRectMax();
                auto const midY = (min.y + max.y) * 0.5f;
                auto const markerSize = 5.f * tm->getGlobalScale();
                ImGui::GetWindowDrawList()->AddTriangleFilled(
                    ImVec2(max.x - 7.f * tm->getGlobalScale(), midY - markerSize),
                    ImVec2(max.x - 7.f * tm->getGlobalScale(), midY + markerSize),
                    ImVec2(max.x - 2.f * tm->getGlobalScale(), midY),
                    ImGui::GetColorU32(ImGuiCol_TextDisabled)
                );
            }
            auto popupName = fmt::format("##{}", button->getId());
            if (open) ImGui::OpenPopup(popupName.c_str());
            ImGui::SetNextWindowSizeConstraints(ImVec2(240 * tm->getGlobalScale(), 0), ImVec2(FLT_MAX, FLT_MAX));
            if (beginAnimatedSettingsPopup(popupName)) {
                for (auto& comp : options->getComponents()) this->visit(comp.get());
                ImGui::EndPopup();
            }
        } else if (this->button(title, button->getFlags() & ComponentFlags::SearchedFor)) {
            button->triggerCallback();
        }

        handleTooltip(button->getDescription());
        if (button->hasKeybind())
            handleKeybindMenu(fmt::format("button.{}", button->getId()));
    }

    void Theme::visitKeybind(KeybindComponent* keybind) const {
        static std::string recentlySetId;
        static std::string recentlySetName;
        static double recentlySetAt = 0.0;
        auto title = i18n::get(keybind->getTitle());
        auto canDelete = keybind->canDelete();

        ImGui::PushID(title.c_str());
        ImGui::PushItemWidth(-1);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
        ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));

        if (keybind->getFlags() & ComponentFlags::SearchedFor)
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ThemeManager::get()->getSearchedColor()));

        auto availWidth = ImGui::GetContentRegionAvail().x;

        // truncate title if it's too long
        auto const& [truncatedLabel, maxWidth] = truncateString(title, availWidth, canDelete);
        if (!truncatedLabel.has_value()) {
            ImGui::Button(title.c_str(), ImVec2(maxWidth, 0));
        } else {
            ImGui::Button(truncatedLabel.value().c_str(), ImVec2(maxWidth, 0));
            handleTooltip(title);
        }

        ImGui::SameLine(0, 2);

        ImGui::PopStyleColor(keybind->getFlags() & ComponentFlags::SearchedFor ? 4 : 3);
        ImGui::PopStyleVar(2);
        ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.5f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0.25f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.07f, 0.07f, 0.07f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.04f, 0.04f, 0.04f, 0.5f));

        auto key = config::get<keybinds::KeybindProps>(keybind->getId(), keybinds::Keys::None);
        auto keyName = keybinds::keyToString(key);
        bool changed = ImGui::Button(keyName.c_str(), ImVec2(availWidth * 0.38f, 0));
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar();

        auto popupName = fmt::format("##{}-popup", keybind->getId());
        if (s_pendingKeybindCapture == keybind->getId()) {
            ImGui::OpenPopup(popupName.c_str());
            s_pendingKeybindCapture.clear();
        }
        if (changed) ImGui::OpenPopup(popupName.c_str());

        static std::string activeKeybindId;
        static keybinds::KeybindProps capturedKey;
        static bool hasCaptured = false;
        static bool listenerRegistered = false;

        if (ImGui::BeginPopup(popupName.c_str())) {
            ImGuiCocos::get().setInputMode(ImGuiCocos::InputMode::Blocking);
            ImGui::Text("Current: %s", keyName.c_str());
            ImGui::Separator();
            ImGui::Text("%s", i18n::get("keybinds.press-key").c_str());
            ImGui::Separator();

            ImGui::Text("%s", i18n::get("keybinds.press-esc").c_str());

            if (!listenerRegistered) {
                listenerRegistered = true;
                keybinds::Manager::get()->registerGlobalListener([](keybinds::KeyEvent event) {
                    if (activeKeybindId.empty()) return false;
                    if (event.props.key == keybinds::Keys::MouseLeft) return false; // ignore mouse clicks
                    if (event.props.key == keybinds::Keys::Escape) return true;

                    auto k = event.props.key;
                    bool isModifier = k == keybinds::Keys::LeftShift || k == keybinds::Keys::RightShift ||
                                      k == keybinds::Keys::LeftControl || k == keybinds::Keys::RightControl ||
                                      k == keybinds::Keys::LeftAlt || k == keybinds::Keys::RightAlt ||
                                      k == keybinds::Keys::LeftSuper || k == keybinds::Keys::RightSuper;

                    if (event.down && !isModifier) {
                        capturedKey = event.props;
                        hasCaptured = true;
                    } else if (!event.down && isModifier && !hasCaptured) {
                        capturedKey = event.props;
                        hasCaptured = true;
                    }

                    return true;
                });
            }

            if (activeKeybindId != keybind->getId()) {
                activeKeybindId = keybind->getId();
                capturedKey = {};
                hasCaptured = false;
            }

            if (keybinds::isKeyDown(keybinds::Keys::Escape)) {
                ImGui::CloseCurrentPopup();
                activeKeybindId.clear();
                capturedKey = {};
                hasCaptured = false;
            } else if (hasCaptured && capturedKey.key != keybinds::Keys::None) {
                config::set<keybinds::KeybindProps>(keybind->getId(), capturedKey);
                keybind->triggerCallback(capturedKey);
                recentlySetId = keybind->getId();
                recentlySetName = keybinds::keyToString(capturedKey);
                recentlySetAt = ImGui::GetTime();
                ImGui::CloseCurrentPopup();
                capturedKey = {};
                hasCaptured = false;
                activeKeybindId.clear();
            }

            ImGui::EndPopup();
        } else if (activeKeybindId == keybind->getId()) {
            // Popup was closed externally (e.g., clicking outside); release input capture
            activeKeybindId.clear();
            capturedKey = {};
            hasCaptured = false;
        }

        if (recentlySetId == keybind->getId() && ImGui::GetTime() - recentlySetAt < 2.0) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.35f, 0.9f, 0.65f, 1.f), "Set: %s", recentlySetName.c_str());
        }

        if (canDelete) {
            ImGui::SameLine(0, 0);
            ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.5f, 0.5f));
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.07f, 0.07f, 0.07f, 0.5f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.04f, 0.04f, 0.04f, 0.5f));
            bool deleteClicked = ImGui::Button("X", ImVec2(availWidth * 0.1f, 0));
            ImGui::PopStyleColor(3);
            ImGui::PopStyleVar();
            if (deleteClicked) {
                config::set<keybinds::KeybindProps>(keybind->getId(), keybinds::Keys::None);
                keybind->triggerCallback(keybinds::Keys::None);
                ImGui::CloseCurrentPopup();
            }
        }

        ImGui::PopItemWidth();
        ImGui::PopID();
    }

    void Theme::visitLabelSettings(LabelSettingsComponent* labelSettings) const {
        auto* settings = labelSettings->getSettings();
        auto const isSearched = labelSettings->getFlags() & ComponentFlags::SearchedFor;

        if (this->checkboxWithSettings(settings->name, settings->visible, isSearched, [this, settings, labelSettings] {
            auto* theme = ThemeManager::get();
            auto const scale = theme->getGlobalScale();
            auto const accent = static_cast<ImVec4>(theme->getTitleBackgroundColor());
            auto const surface = static_cast<ImVec4>(theme->getFrameBackground());
            auto const raisedSurface = static_cast<ImVec4>(theme->getBackgroundColor().lighten(0.08f));
            auto const hoverAccent = static_cast<ImVec4>(theme->getTitleBackgroundColor().lighten(0.12f));

            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f * scale);
            ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 5.f * scale);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.f * scale, 3.f * scale));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(5.f * scale, 3.f * scale));
            ImGui::PushStyleColor(ImGuiCol_FrameBg, surface);
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, raisedSurface);
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, raisedSurface);
            ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(accent.x, accent.y, accent.z, 0.38f));
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(hoverAccent.x, hoverAccent.y, hoverAccent.z, 0.62f));
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(accent.x, accent.y, accent.z, 0.50f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hoverAccent);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, accent);

            ImGui::TextColored(accent, "%s", settings->name.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("REVERB LABEL EDITOR");
            ImGui::Separator();

            if (ImGui::BeginTabBar("##reverb-label-settings", ImGuiTabBarFlags_FittingPolicyScroll)) {
                if (ImGui::BeginTabItem("Content")) {
                    auto& name = settings->name;
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::InputText(i18n::get("labels.name").data(), &name)) {
                        settings->name = name;
                        labelSettings->triggerEditCallback();
                    }

                    if (settings->imageLabel) {
                        std::string currentFile = settings->imagePath.empty()
                            ? "None"
                            : std::filesystem::path(settings->imagePath).filename().string();
                        ImGui::TextWrapped("Image: %s", currentFile.c_str());
                        if (this->button(i18n::get_("labels.change-image"), false)) {
                            geode::utils::file::FilePickOptions::Filter filter;
                            filter.description = "Image files (*.png, *.jpg, *.jpeg)";
                            filter.files = {"*.png", "*.jpg", "*.jpeg"};
                            geode::async::spawn(
                                geode::utils::file::pick(
                                    geode::utils::file::PickMode::OpenFile,
                                    {geode::Mod::get()->getSaveDir(), {std::move(filter)}}
                                ),
                                [settings, labelSettings](geode::utils::file::PickResult result) {
                                    if (!result) return;
                                    auto source = std::move(result).unwrapOr(std::nullopt);
                                    if (!source) return;
                                    auto extension = source->extension().string();
                                    std::ranges::transform(extension, extension.begin(), [](unsigned char ch) {
                                        return static_cast<char>(std::tolower(ch));
                                    });
                                    if (extension != ".png" && extension != ".jpg" && extension != ".jpeg") return;

                                    reverb::ui::Engine::queueAfterDrawing([settings, labelSettings, source = *source, extension] {
                                        auto const directory = geode::Mod::get()->getSaveDir() / "label-images";
                                        std::error_code ec;
                                        std::filesystem::create_directories(directory, ec);
                                        if (ec) return;
                                        auto const nonce = std::chrono::steady_clock::now().time_since_epoch().count();
                                        auto const destination = directory / fmt::format("image-{}-{}{}", settings->id, nonce, extension);
                                        std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing, ec);
                                        if (ec) return;
                                        settings->imageLabel = true;
                                        settings->imagePath = destination.string();
                                        settings->text.clear();
                                        labelSettings->triggerEditCallback();
                                    });
                                }
                            );
                        }
                        ImGui::Spacing();
                        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                        ImGui::TextWrapped("%s", i18n::get("labels.image-help").data());
                        ImGui::PopStyleColor();
                        ImGui::Spacing();
                        if (this->button(i18n::get_("labels.delete"), false)) {
                            labelSettings->triggerDeleteCallback();
                            ImGui::EndTabItem();
                            ImGui::EndTabBar();
                            ImGui::PopStyleColor(8);
                            ImGui::PopStyleVar(4);
                            ImGui::CloseCurrentPopup();
                            return;
                        }
                    } else {
                        ImGui::Text("%s", i18n::get("labels.text").data());
                        if (ImGui::InputTextMultiline("##label-template", &settings->text,
                                ImVec2(-FLT_MIN, 42.f * scale), ImGuiInputTextFlags_AllowTabInput)) {
                            labelSettings->triggerEditCallback();
                        }

                        ImGui::TextDisabled("%s", i18n::get("labels.preview").data());
                        ImGui::PushStyleColor(ImGuiCol_ChildBg, surface);
                        if (ImGui::BeginChild("##label-preview", ImVec2(0.f, 28.f * scale), ImGuiChildFlags_Borders)) {
                            auto preview = rift::format(settings->text, labels::VariableManager::get().getVariables());
                            if (preview.isOk()) ImGui::TextWrapped("%s", preview.unwrap().c_str());
                            else ImGui::TextWrapped("%s", preview.unwrapErr().prettyPrint().c_str());
                        }
                        ImGui::EndChild();
                        ImGui::PopStyleColor();
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Style")) {
                    if (!settings->imageLabel) {
                        int32_t fontIndex = labels::getFontIndex(settings->font);
                        if (ImGui::Combo(i18n::get("labels.font").data(), &fontIndex,
                                labels::fontNames.data(), static_cast<int>(labels::fontNames.size()))) {
                            if (fontIndex >= 0 && fontIndex < static_cast<int>(labels::fontFiles.size())) {
                                settings->font = labels::fontFiles[fontIndex];
                                labelSettings->triggerEditCallback();
                            }
                        }
                    } else {
                        auto cornerRadius = settings->imageCornerRadius;
                        if (ImGui::DragFloat(i18n::get("labels.image-corners").data(), &cornerRadius,
                                acceleratedDragSpeed(0.25f), 0.f, 128.f, "%.1f", ImGuiSliderFlags_AlwaysClamp)) {
                            settings->imageCornerRadius = std::clamp(cornerRadius, 0.f, 128.f);
                            labelSettings->triggerEditCallback();
                        }
                    }

                    auto labelScale = settings->scale;
                    if (ImGui::DragFloat(i18n::get("labels.scale").data(), &labelScale,
                            acceleratedDragSpeed(0.005f), 0.05f, 10.f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
                        settings->scale = std::clamp(labelScale, 0.05f, 10.f);
                        labelSettings->triggerEditCallback();
                    }

                    ImGui::SetNextItemWidth(90.f * scale);
                    if (ImGui::ColorEdit3(i18n::get("labels.color").data(), settings->color.data(), ImGuiColorEditFlags_NoInputs)) {
                        labelSettings->triggerEditCallback();
                    }

                    auto opacityPct = settings->color.a * 100.f;
                    if (ImGui::DragFloat(i18n::get("labels.opacity").data(), &opacityPct,
                            acceleratedDragSpeed(0.5f), 0.f, 100.f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) {
                        settings->color.a = std::clamp(opacityPct / 100.f, 0.f, 1.f);
                        labelSettings->triggerEditCallback();
                    }

                    int screenAlignment = static_cast<int>(settings->alignment);
                    if (ImGui::Combo(i18n::get("labels.alignment").data(), &screenAlignment,
                            labels::alignmentNames.data(), static_cast<int>(labels::alignmentNames.size()))) {
                        settings->alignment = static_cast<labels::LabelsContainer::Alignment>(screenAlignment);
                        labelSettings->triggerEditCallback();
                    }

                    if (!settings->imageLabel) {
                        int fontAlignment = static_cast<int>(settings->fontAlignment);
                        if (ImGui::Combo(i18n::get("labels.font-alignment").data(), &fontAlignment,
                                labels::fontAlignmentNames.data(), static_cast<int>(labels::fontAlignmentNames.size()))) {
                            settings->fontAlignment = static_cast<BMFontAlignment>(fontAlignment);
                            labelSettings->triggerEditCallback();
                        }
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Position")) {
                    int alignment = static_cast<int>(settings->alignment);
                    if (ImGui::Combo(i18n::get("labels.alignment").data(), &alignment,
                            labels::alignmentNames.data(), static_cast<int>(labels::alignmentNames.size()))) {
                        settings->alignment = static_cast<labels::LabelsContainer::Alignment>(alignment);
                        labelSettings->triggerEditCallback();
                    }

                    bool absolute = settings->absolutePosition;
                    if (this->checkbox(i18n::get("labels.absolute").data(), absolute, false)) {
                        settings->absolutePosition = absolute;
                        labelSettings->triggerEditCallback();
                    }

                    if (absolute) {
                        auto offset = settings->offset;
                        if (ImGui::DragFloat2(i18n::get("labels.offset").data(), &offset.x,
                                acceleratedDragSpeed(0.01f), -10000.f, 10000.f, "%.1f", ImGuiSliderFlags_AlwaysClamp)) {
                            settings->offset = offset;
                            labelSettings->triggerEditCallback();
                        }
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Events")) {
                    auto& events = settings->events;
                    std::vector<size_t> deleteIndices;
                    for (size_t index = 0; index < events.size(); ++index) {
                        auto& event = events[index];
                        ImGui::PushID(static_cast<int>(index));
                        ImGui::PushStyleColor(ImGuiCol_ChildBg, surface);
                        if (ImGui::BeginChild("##label-event", ImVec2(0.f, 0.f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
                            bool changed = false;
                            changed |= this->checkbox(i18n::get_("labels.events.enabled"), event.enabled, false);
                            changed |= ImGui::Combo(i18n::get("labels.events.type").data(),
                                reinterpret_cast<int*>(&event.type), labels::eventNames.data(),
                                static_cast<int>(labels::eventNames.size()));

                            if (event.type == labels::LabelEvent::Type::Custom)
                                changed |= ImGui::InputText(i18n::get("labels.events.condition").data(), &event.condition);

                            int visibleState = event.visible.has_value() ? (event.visible.value() ? 1 : 2) : 0;
                            if (ImGui::Combo(i18n::get("labels.events.visible").data(), &visibleState,
                                    labels::visibleNames.data(), static_cast<int>(labels::visibleNames.size()))) {
                                if (visibleState == 0) event.visible.reset();
                                else event.visible = visibleState == 1;
                                changed = true;
                            }

                            bool hasScale = event.scale.has_value();
                            if (this->checkbox(i18n::get_("labels.events.scale"), hasScale, false)) {
                                if (hasScale) event.scale = 1.f;
                                else event.scale.reset();
                                changed = true;
                            }
                            if (hasScale && ImGui::DragFloat(i18n::get("labels.scale").data(), &event.scale.value(),
                                    acceleratedDragSpeed(0.01f), 0.f, 10.f, "%.2f", ImGuiSliderFlags_AlwaysClamp))
                                changed = true;

                            bool hasColor = event.color.has_value();
                            if (this->checkbox(i18n::get_("labels.events.color"), hasColor, false)) {
                                if (hasColor) event.color = Color{1.f, 1.f, 1.f};
                                else event.color.reset();
                                changed = true;
                            }
                            if (hasColor && ImGui::ColorEdit3(i18n::get("labels.color").data(), event.color->data(), ImGuiColorEditFlags_NoInputs))
                                changed = true;

                            bool hasOpacity = event.opacity.has_value();
                            if (this->checkbox(i18n::get_("labels.events.opacity"), hasOpacity, false)) {
                                if (hasOpacity) event.opacity = 1.f;
                                else event.opacity.reset();
                                changed = true;
                            }
                            if (hasOpacity) {
                                float eventOpacityPct = event.opacity.value() * 100.f;
                                if (ImGui::DragFloat(i18n::get("labels.opacity").data(), &eventOpacityPct,
                                        acceleratedDragSpeed(0.5f), 0.f, 100.f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) {
                                    event.opacity = std::clamp(eventOpacityPct / 100.f, 0.f, 1.f);
                                    changed = true;
                                }
                            }

                            bool hasFont = event.font.has_value();
                            if (this->checkbox(i18n::get_("labels.events.font"), hasFont, false)) {
                                if (hasFont) event.font = "bigFont.fnt";
                                else event.font.reset();
                                changed = true;
                            }
                            if (hasFont) {
                                int eventFont = labels::getFontIndex(event.font.value());
                                if (ImGui::Combo(i18n::get("labels.font").data(), &eventFont,
                                        labels::fontNames.data(), static_cast<int>(labels::fontNames.size())) &&
                                    eventFont >= 0 && eventFont < static_cast<int>(labels::fontFiles.size())) {
                                    event.font = labels::fontFiles[eventFont];
                                    changed = true;
                                }
                            }

                            changed |= ImGui::DragFloat(i18n::get("labels.events.delay").data(), &event.delay,
                                acceleratedDragSpeed(0.01f), 0.f, 3600.f, "%.2fs", ImGuiSliderFlags_AlwaysClamp);
                            changed |= ImGui::DragFloat(i18n::get("labels.events.duration").data(), &event.duration,
                                acceleratedDragSpeed(0.01f), 0.f, 3600.f, "%.2fs", ImGuiSliderFlags_AlwaysClamp);
                            changed |= ImGui::DragFloat(i18n::get("labels.events.easing").data(), &event.easing,
                                acceleratedDragSpeed(0.01f), 0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            if (this->button(i18n::get_("labels.events.delete"), false)) deleteIndices.push_back(index);
                            if (changed) labelSettings->triggerEditCallback();
                        }
                        ImGui::EndChild();
                        ImGui::PopStyleColor();
                        ImGui::PopID();
                        ImGui::Spacing();
                    }

                    for (auto it = deleteIndices.rbegin(); it != deleteIndices.rend(); ++it) {
                        if (*it < events.size()) events.erase(events.begin() + static_cast<std::ptrdiff_t>(*it));
                    }
                    if (!deleteIndices.empty()) labelSettings->triggerEditCallback();
                    if (this->button(i18n::get_("labels.events.add"), false)) {
                        events.emplace_back();
                        labelSettings->triggerEditCallback();
                    }
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }

            ImGui::Separator();
            if (ImGui::BeginTable("##label-actions-grid", 2, ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                if (this->button(i18n::get_("labels.move-up"), false)) labelSettings->triggerMoveCallback(true);
                ImGui::TableSetColumnIndex(1);
                if (this->button(i18n::get_("labels.move-down"), false)) labelSettings->triggerMoveCallback(false);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                if (this->button(i18n::get_("labels.export"), false)) labelSettings->triggerExportCallback();
                ImGui::TableSetColumnIndex(1);
                if (this->button(i18n::get_("labels.delete"), false)) {
                    labelSettings->triggerDeleteCallback();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndTable();
            }

            ImGui::PopStyleColor(8);
            ImGui::PopStyleVar(4);
        }, [labelSettings, settings] {
            if (labelSettings->hasKeybind())
                handleKeybindMenu(fmt::format("label.{}", settings->id));
        }, fmt::format("label-setting-{}", settings->id)))
            labelSettings->triggerEditCallback();
    }

    bool Theme::checkbox(std::string const& label, bool& value, bool isSearchedFor, FunctionRef<void()> postDraw) const {
        auto tm = ThemeManager::get();

        ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(isSearchedFor ? tm->getSearchedColor() : tm->getCheckboxForegroundColor()));
        ImGui::PushStyleColor(ImGuiCol_CheckMark, static_cast<ImVec4>(tm->getCheckboxCheckmarkColor()));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, static_cast<ImVec4>(tm->getCheckboxBackgroundColor()));

        bool result = ImGui::Checkbox(label.c_str(), &value);
        postDraw();

        ImGui::PopStyleColor(3);
        return result;
    }

    bool Theme::checkboxWithSettings(
        std::string const& label, bool& value,
        bool isSearchedFor,
        FunctionRef<void()> callback,
        FunctionRef<void()> postDraw,
        std::string const& popupId
    ) const {
        auto tm = ThemeManager::get();

        bool result = this->checkbox(label, value, isSearchedFor, postDraw);

        ImGui::PushItemWidth(-1);
        auto availWidth = ImGui::GetContentRegionAvail().x;
        auto arrowSize = ImVec2(availWidth * 0.18f, 0);
        ImGui::SameLine(availWidth - (arrowSize.x / 2.f), 0);
        ImGui::SetNextItemWidth(arrowSize.x);
        bool openPopup = ImGui::ArrowButton(fmt::format("##open_{}", label).c_str(), ImGuiDir_Right);
        ImGui::PopItemWidth();

        std::string popupName = popupId.empty() ? fmt::format("##{}", label) : popupId;
        if (openPopup)
            ImGui::OpenPopup(popupName.c_str());

        auto const& displaySize = ImGui::GetIO().DisplaySize;
        bool const isLabelSettingsPopup = popupName.starts_with("label-setting-");
        float const maxPopupW = std::min(std::clamp(displaySize.x * 0.28f,
                                                    isLabelSettingsPopup ? 200.f : 220.f,
                                                    isLabelSettingsPopup ? 280.f : 320.f),
                                         std::max(160.f, displaySize.x - 24.f));
        float const maxPopupH = std::min(std::clamp(displaySize.y * 0.68f, 190.f, 520.f),
                                         std::max(100.f, displaySize.y - 24.f));
        if (openPopup) {
            auto const anchor = ImGui::GetItemRectMin();
            float const targetX = (anchor.x + maxPopupW > displaySize.x - 12.f)
                ? std::max(12.f, anchor.x - maxPopupW - 8.f)
                : std::max(12.f, anchor.x);
            float const targetY = std::clamp(anchor.y, 12.f, std::max(12.f, displaySize.y - maxPopupH - 12.f));
            ImGui::SetNextWindowPos(ImVec2(targetX, targetY), ImGuiCond_Appearing);
        }
        ImGui::SetNextWindowSize(ImVec2(maxPopupW, 0.f), ImGuiCond_Appearing);
        ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(190.f, maxPopupW), 0.f), ImVec2(maxPopupW, maxPopupH));
        if (beginAnimatedSettingsPopup(popupName)) {
            callback();
            ImGui::EndPopup();
        }

        return result;
    }

    bool Theme::button(std::string const& text, bool isSearchedFor) const {
        ImGui::PushItemWidth(-1);

        auto tm = ThemeManager::get();

        if (isSearchedFor) {
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(tm->getSearchedColor()));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(tm->getButtonForegroundColor()));
        }

        ImGui::PushStyleColor(ImGuiCol_Button, static_cast<ImVec4>(tm->getButtonBackgroundColor()));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, static_cast<ImVec4>(tm->getButtonHoveredBackground()));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, static_cast<ImVec4>(tm->getButtonActivatedBackground()));

        bool pressed = ImGui::Button(text.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0));

        ImGui::PopStyleColor(4);
        ImGui::PopItemWidth();

        return pressed;
    }
}


