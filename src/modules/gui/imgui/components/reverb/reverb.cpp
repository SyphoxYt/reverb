#include <modules/gui/namespace.hpp>
#include "reverb.hpp"

#include <algorithm>
#include <imgui.h>
#include <cfloat>
#include <fmt/format.h>
#include <modules/gui/theming/manager.hpp>

namespace reverb::ui::imgui::themes {
    namespace {
        void pushRowColors(bool searched, ThemeManager* theme, bool active) {
            auto text = searched ? theme->getSearchedColor()
                : active ? theme->getForegroundColor() : theme->getButtonDisabledForeground();
            ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(text));
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.f, 0.f, 0.f, 0.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.18f, 0.30f, 0.37f, 0.48f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.20f, 0.48f, 0.52f, 0.62f));
        }

        void drawSwitch(ImDrawList* draw, ImVec2 min, ImVec2 max, bool active, float alpha, float scale) {
            auto height = max.y - min.y;
            auto width = height * 1.65f;
            auto right = max.x - 7.f * scale;
            auto left = right - width;
            auto top = min.y + (height - height * 0.62f) * 0.5f;
            auto bottom = top + height * 0.62f;
            auto off = ImGui::GetColorU32(ImVec4(0.25f, 0.31f, 0.36f, alpha));
            auto on = ImGui::GetColorU32(ImVec4(0.20f, 0.78f, 0.77f, alpha));
            draw->AddRectFilled(ImVec2(left, top), ImVec2(right, bottom), active ? on : off,
                                (bottom - top) * 0.5f);
            auto radius = (bottom - top) * 0.36f;
            auto knobX = active ? right - radius - 2.f * scale : left + radius + 2.f * scale;
            draw->AddCircleFilled(ImVec2(knobX, (top + bottom) * 0.5f), radius,
                                  ImGui::GetColorU32(ImVec4(0.94f, 0.98f, 1.f, alpha)));
        }

        void drawRowAccent(ImDrawList* draw, ImVec2 min, ImVec2 max, ThemeManager* theme, float scale) {
            auto color = static_cast<ImVec4>(theme->getButtonBackgroundColor());
            color.w *= ImGui::GetStyle().Alpha;
            draw->AddRectFilled(ImVec2(min.x + 1.f * scale, min.y + 4.f * scale),
                                ImVec2(min.x + 3.f * scale, max.y - 4.f * scale),
                                ImGui::GetColorU32(color), 1.5f * scale);
        }
    }

    void Reverb::update() const {
        Theme::update();
        auto* theme = ThemeManager::get();
        auto& style = ImGui::GetStyle();
        auto scale = theme->getGlobalScale();

        // These are Reverb's control tokens. The user's selected palette still
        // supplies its accent and text colors, while every widget shares one
        // consistent surface treatment.
        auto accent = static_cast<ImVec4>(theme->getButtonBackgroundColor());
        auto accentHover = static_cast<ImVec4>(theme->getButtonHoveredBackground());
        auto accentPressed = static_cast<ImVec4>(theme->getButtonActivatedBackground());
        auto panel = static_cast<ImVec4>(theme->getBackgroundColor());
        auto surface = static_cast<ImVec4>(theme->getFrameBackground());
        auto border = static_cast<ImVec4>(theme->getBorderColor());
        auto text = static_cast<ImVec4>(theme->getForegroundColor());
        auto muted = static_cast<ImVec4>(theme->getDisabledColor());

        style.WindowRounding = std::max(7.f * scale, theme->getWindowRounding());
        style.ChildRounding = 6.f * scale;
        style.FrameRounding = std::max(5.f * scale, theme->getFrameRounding());
        style.PopupRounding = 7.f * scale;
        style.ScrollbarRounding = 8.f * scale;
        style.GrabRounding = 5.f * scale;
        style.TabRounding = 5.f * scale;
        style.WindowBorderSize = std::max(1.f, theme->getBorderSize());
        style.FrameBorderSize = 1.f * scale;
        style.PopupBorderSize = std::max(1.f, theme->getBorderSize());
        style.WindowPadding = ImVec2(10.f * scale, 8.f * scale);
        style.FramePadding = ImVec2(8.f * scale, 5.f * scale);
        style.ItemSpacing = ImVec2(7.f * scale, 5.f * scale);
        style.ItemInnerSpacing = ImVec2(6.f * scale, 4.f * scale);
        style.IndentSpacing = 17.f * scale;
        // Theme::beginWindow narrows the scrollbar in Cosmetic and Level;
        // retain a compact base width in the other renderers as well.
        style.ScrollbarSize = 4.f * scale;
        style.GrabMinSize = 8.f * scale;

        auto& colors = style.Colors;
        colors[ImGuiCol_Text] = text;
        colors[ImGuiCol_TextDisabled] = muted;
        colors[ImGuiCol_WindowBg] = panel;
        colors[ImGuiCol_ChildBg] = ImVec4(panel.x, panel.y, panel.z, panel.w * 0.72f);
        colors[ImGuiCol_PopupBg] = panel;
        colors[ImGuiCol_Border] = border;
        colors[ImGuiCol_BorderShadow] = ImVec4(0.f, 0.f, 0.f, 0.18f);
        colors[ImGuiCol_FrameBg] = surface;
        colors[ImGuiCol_FrameBgHovered] = accentHover;
        colors[ImGuiCol_FrameBgActive] = accentPressed;
        colors[ImGuiCol_TitleBg] = panel;
        colors[ImGuiCol_TitleBgActive] = panel;
        colors[ImGuiCol_TitleBgCollapsed] = panel;
        colors[ImGuiCol_MenuBarBg] = surface;
        colors[ImGuiCol_ScrollbarBg] = ImVec4(panel.x, panel.y, panel.z, 0.35f);
        // A neutral thumb remains visible on the dark panel. Use the violet
        // accent only while interacting so the narrow track stays unobtrusive.
        colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.48f, 0.49f, 0.55f, 0.92f);
        colors[ImGuiCol_ScrollbarGrabHovered] = accentHover;
        colors[ImGuiCol_ScrollbarGrabActive] = accent;
        colors[ImGuiCol_CheckMark] = accent;
        colors[ImGuiCol_SliderGrab] = accent;
        colors[ImGuiCol_SliderGrabActive] = accentHover;
        colors[ImGuiCol_Button] = surface;
        colors[ImGuiCol_ButtonHovered] = accentHover;
        colors[ImGuiCol_ButtonActive] = accentPressed;
        colors[ImGuiCol_Header] = ImVec4(accent.x, accent.y, accent.z, 0.36f);
        colors[ImGuiCol_HeaderHovered] = accentHover;
        colors[ImGuiCol_HeaderActive] = accentPressed;
        colors[ImGuiCol_Separator] = border;
        colors[ImGuiCol_SeparatorHovered] = accentHover;
        colors[ImGuiCol_SeparatorActive] = accent;
        colors[ImGuiCol_ResizeGrip] = ImVec4(accent.x, accent.y, accent.z, 0.22f);
        colors[ImGuiCol_ResizeGripHovered] = accentHover;
        colors[ImGuiCol_ResizeGripActive] = accent;
        colors[ImGuiCol_Tab] = surface;
        colors[ImGuiCol_TabHovered] = accentHover;
        colors[ImGuiCol_TabSelected] = ImVec4(accent.x, accent.y, accent.z, 0.62f);
        colors[ImGuiCol_TabDimmed] = surface;
        colors[ImGuiCol_TabDimmedSelected] = ImVec4(accent.x, accent.y, accent.z, 0.38f);
    }

    bool Reverb::beginWindow(std::string const& title) const {
        auto visible = Theme::beginWindow(title);
        if (visible) {
            // A slim cyan-to-blue rule anchors the dropdown columns and gives
            // Reverb its own frame treatment without changing tab geometry.
            auto pos = ImGui::GetWindowPos();
            auto width = ImGui::GetWindowWidth();
            auto y = pos.y + ImGui::GetFrameHeight() - 1.f;
            auto alpha = ImGui::GetStyle().Alpha;
            ImGui::GetWindowDrawList()->AddRectFilledMultiColor(
                ImVec2(pos.x + 1.f, y), ImVec2(pos.x + width - 1.f, y + 2.f),
                ImGui::GetColorU32(ImVec4(0.13f, 0.79f, 0.83f, alpha)),
                ImGui::GetColorU32(ImVec4(0.22f, 0.49f, 0.96f, alpha)),
                ImGui::GetColorU32(ImVec4(0.22f, 0.49f, 0.96f, alpha)),
                ImGui::GetColorU32(ImVec4(0.13f, 0.79f, 0.83f, alpha))
            );
            // A fine inner stroke gives each dropdown its own surface edge;
            // it is drawn inside the clip rect so it remains clean while the
            // window animates from off-screen.
            auto* draw = ImGui::GetWindowDrawList();
            auto size = ImGui::GetWindowSize();
            auto border = static_cast<ImVec4>(ThemeManager::get()->getBorderColor());
            border.w *= alpha;
            draw->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), ImGui::GetColorU32(border),
                          ImGui::GetStyle().WindowRounding, ImDrawFlags_RoundCornersAll,
                          std::max(1.f, ImGui::GetStyle().WindowBorderSize));
        }
        return visible;
    }

    bool Reverb::checkbox(
        std::string const& label, bool& value, bool isSearchedFor,
        FunctionRef<void()> postDraw
    ) const {
        auto* theme = ThemeManager::get();
        auto scale = theme->getGlobalScale();
        pushRowColors(isSearchedFor, theme, value);
        auto size = ImVec2(ImGui::GetContentRegionAvail().x, 24.f * scale);
        bool changed = ImGui::Button(label.c_str(), size);
        if (changed) value = !value;
        postDraw();
        auto min = ImGui::GetItemRectMin();
        auto max = ImGui::GetItemRectMax();
        auto draw = ImGui::GetWindowDrawList();
        auto alpha = ImGui::GetStyle().Alpha;
        drawRowAccent(draw, min, max, theme, scale);
        drawSwitch(draw, min, max, value, alpha, scale);
        ImGui::PopStyleColor(4);
        return changed;
    }

    bool Reverb::checkboxWithSettings(
        std::string const& label, bool& value, bool isSearchedFor,
        FunctionRef<void()> callback, FunctionRef<void()> postDraw,
        std::string const& popupId
    ) const {
        auto* theme = ThemeManager::get();
        auto scale = theme->getGlobalScale();
        auto available = ImGui::GetContentRegionAvail().x;
        auto rowHeight = 24.f * scale;
        auto settingsWidth = 25.f * scale;
        bool changed = false;

        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.f * scale, ImGui::GetStyle().ItemSpacing.y));
        pushRowColors(isSearchedFor, theme, value);
        changed = ImGui::Button(label.c_str(), ImVec2(available - settingsWidth - 2.f * scale, rowHeight));
        if (changed) value = !value;
        postDraw();
        auto min = ImGui::GetItemRectMin();
        auto max = ImGui::GetItemRectMax();
        drawRowAccent(ImGui::GetWindowDrawList(), min, max, theme, scale);
        drawSwitch(ImGui::GetWindowDrawList(), min, max, value, ImGui::GetStyle().Alpha, scale);

        ImGui::SameLine(0.f, 2.f * scale);
        auto popupName = popupId.empty() ? fmt::format("##{}", label) : popupId;
        bool openPopup = ImGui::Button(fmt::format("...##settings-{}", label).c_str(), ImVec2(settingsWidth, rowHeight));
        if (openPopup) ImGui::OpenPopup(popupName.c_str());
        ImGui::PopStyleColor(4);
        ImGui::PopStyleVar();

        ImGui::SetNextWindowSizeConstraints(
            ImVec2(240.f * scale, 0.f), ImVec2(FLT_MAX, FLT_MAX)
        );
        if (beginAnimatedSettingsPopup(popupName)) {
            callback();
            ImGui::EndPopup();
        }
        return changed;
    }

    bool Reverb::button(std::string const& text, bool isSearchedFor) const {
        auto* theme = ThemeManager::get();
        auto scale = theme->getGlobalScale();
        ImGui::PushItemWidth(-1.f);
        auto foreground = isSearchedFor ? theme->getSearchedColor() : theme->getForegroundColor();
        ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(foreground));
        ImGui::PushStyleColor(ImGuiCol_Button, static_cast<ImVec4>(theme->getFrameBackground()));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, static_cast<ImVec4>(theme->getButtonHoveredBackground()));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, static_cast<ImVec4>(theme->getButtonActivatedBackground()));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f * scale);
        auto pressed = ImGui::Button(text.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 25.f * scale));
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);
        ImGui::PopItemWidth();
        return pressed;
    }
}
