#include <modules/gui/namespace.hpp>
#include "panel.hpp"

#include <algorithm>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/base-component.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/theming/manager.hpp>
#include <modules/i18n/translations.hpp>

namespace reverb::ui::imgui {

    void PanelLayout::init() {
        m_tabs.clear();

        auto& tabs = Engine::get().getTabs();
        m_tabs.reserve(tabs.size());
        for (auto& tab : tabs) {
            m_tabs.emplace_back(tab.getTitle(), [tab = &tab] {
                for (auto& component : tab->getComponents()) {
                    if (component->getFlags() & ComponentFlags::DisablePanel) continue;
                    ImGuiRenderer::get()->visitComponent(component.get());
                }
            });
        }
        m_selectedTab = std::min<unsigned int>(m_selectedTab,
            m_tabs.empty() ? 0u : static_cast<unsigned int>(m_tabs.size() - 1));
    }

    void PanelLayout::recalculateSize() {
        auto screenSize = ImGui::GetIO().DisplaySize;
        if (screenSize.x <= 0.f || screenSize.y <= 0.f) return;

        auto const scale = ThemeManager::get()->getGlobalScale();
        auto const layoutScale = scale * 1.5f;
        auto const scaledSize = ImVec2(
            std::min(900.f * layoutScale, screenSize.x * 0.94f),
            std::min(650.f * layoutScale, screenSize.y * 0.94f)
        );
        ImGui::SetWindowSize(scaledSize);
        ImGui::SetWindowPos(ImVec2((screenSize.x - scaledSize.x) * 0.5f,
                                   (screenSize.y - scaledSize.y) * 0.5f));
    }

    void PanelLayout::draw() {
        if (!Engine::get().isToggled() || m_tabs.empty()) return;

        auto* theme = ThemeManager::get();
        auto const scale = theme->getGlobalScale();
        auto& style = ImGui::GetStyle();
        style.WindowRounding = 12.f * scale;
        style.ChildRounding = 8.f * scale;

        ImGui::SetNextWindowBgAlpha(0.97f);
        ImGui::Begin("##reverb-main-panel", nullptr,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
        recalculateSize();

        auto const available = ImGui::GetContentRegionAvail();
        auto const navWidth = std::clamp(196.f * scale, 138.f * scale, available.x * 0.32f);
        auto const accent = static_cast<ImVec4>(theme->getButtonBackgroundColor());
        auto const muted = static_cast<ImVec4>(theme->getDisabledColor());

        // Navigation and module content are separate scroll regions. This
        // avoids stealing wheel input from the level's scrollable module list.
        ImGui::PushStyleColor(ImGuiCol_ChildBg, static_cast<ImVec4>(theme->getFrameBackground()));
        ImGui::BeginChild("##reverb-navigation", ImVec2(navWidth, available.y), true,
                          ImGuiWindowFlags_AlwaysVerticalScrollbar);
        ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(theme->getTitleForegroundColor()));
        ImGui::TextUnformatted("REVERB");
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::TextDisabled("v1");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        auto& currentTabs = Engine::get().getTabs();
        for (int i = 0; i < static_cast<int>(m_tabs.size()); ++i) {
            auto const label = i < static_cast<int>(currentTabs.size())
                ? i18n::get_(currentTabs[i].getTitle()) : m_tabs[i].getTitle();
            bool const selected = m_selectedTab == static_cast<unsigned int>(i);
            bool const searched = i < static_cast<int>(currentTabs.size()) && currentTabs[i].isSearchedFor();

            ImGui::PushID(i);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.f * scale);
            ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.f, 0.5f));
            ImGui::PushStyleColor(ImGuiCol_Button, selected
                ? ImVec4(accent.x, accent.y, accent.z, 0.36f)
                : ImVec4(0.f, 0.f, 0.f, 0.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(accent.x, accent.y, accent.z, 0.20f));
            if (searched) ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(theme->getSearchedColor()));
            else if (!selected) ImGui::PushStyleColor(ImGuiCol_Text, muted);

            if (ImGui::Button(label.c_str(), ImVec2(-1.f, 31.f * scale)))
                m_selectedTab = static_cast<unsigned int>(i);

            if (searched || !selected) ImGui::PopStyleColor();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(2);

            if (selected) {
                auto min = ImGui::GetItemRectMin();
                auto max = ImGui::GetItemRectMax();
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(min.x + 2.f * scale, min.y + 5.f * scale),
                    ImVec2(min.x + 4.f * scale, max.y - 5.f * scale),
                    ImGui::GetColorU32(accent), 2.f * scale);
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::SameLine(0.f, 10.f * scale);
        auto const contentWidth = std::max(80.f, ImGui::GetContentRegionAvail().x);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.f, 0.f, 0.f, 0.f));
        ImGui::BeginChild("##reverb-module-content", ImVec2(contentWidth, available.y), false,
                          ImGuiWindowFlags_AlwaysVerticalScrollbar);
        if (m_selectedTab >= m_tabs.size()) m_selectedTab = 0;
        m_tabs[m_selectedTab].draw();
        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::End();
    }

    void PanelLayout::toggle(bool) {}
}
