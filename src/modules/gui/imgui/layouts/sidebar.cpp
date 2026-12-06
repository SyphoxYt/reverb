#include <modules/gui/namespace.hpp>
#include "sidebar.hpp"
#include <algorithm>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/base-component.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/theming/manager.hpp>
#include <modules/i18n/translations.hpp>

namespace reverb::ui::imgui {

    void SidebarLayout::init() {
        m_tabs.clear();

        auto& tabs = Engine::get().getTabs();
        m_tabs.reserve(tabs.size());
        for (auto& tab : tabs) {
            m_tabs.emplace_back(tab.getTitle(), [tab = &tab] {
                for (auto& component : tab->getComponents()) {
                    if (component->getFlags() & ComponentFlags::DisableSidebar) continue;
                    ImGuiRenderer::get()->visitComponent(component.get());
                }
            });
        }
    }

    void SidebarLayout::recalculateSize(bool first) {
        auto screenSize = ImGui::GetIO().DisplaySize;
        if (screenSize.x <= 0.f || screenSize.y <= 0.f) return;

        auto const scale = ThemeManager::get()->getGlobalScale();
        // The layout was authored against 1280x720, while global DPI scaling
        // uses 1920x1080. Convert its reference dimensions into that scale
        // space, then apply the user's UI scale exactly once.
        auto const layoutScale = scale * 1.5f;
        auto const margin = 10.f * scale;
        auto const maxHeight = std::max(120.f, screenSize.y - 2.f * margin);
        auto const height = std::min(700.f * layoutScale, maxHeight);
        auto const leftWidth = std::min(165.f * layoutScale, screenSize.x * 0.32f);
        auto const secondX = leftWidth + 2.f * margin;
        auto const rightWidth = std::max(120.f, std::min(250.f * layoutScale, screenSize.x - secondX - margin));
        auto scaledSize = ImVec2(first ? leftWidth : rightWidth, height);
        ImGui::SetWindowSize(scaledSize);
        ImGui::SetWindowPos(ImVec2(first ? margin : secondX, (screenSize.y - height) * 0.5f));
    }

    void SidebarLayout::draw() {
        if (!Engine::get().isToggled()) return;

        auto tm = ThemeManager::get();
        auto scale = tm->getGlobalScale();
        ImGuiStyle* style = &ImGui::GetStyle();
        style->WindowRounding = 15.f * scale;

        // window beginning
        ImGui::Begin("window1", nullptr,
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
        recalculateSize(true);

        style->Colors[ImGuiCol_WindowShadow] = ImVec4(0.f, 0.f, 0.f, 1.f);
        style->WindowShadowSize = 50.f;

        // Logo (not really)

        ImGui::BeginGroup(); {
            ImGui::BeginChild("Logo", ImVec2(160 * scale, 50 * scale));
            ImGui::SameLine();

            ImGui::SetCursorPosY(11 * scale);
            ImGui::TextUnformatted("Reverb");

            ImGui::EndChild();

            if (ImGui::IsItemClicked(true)) {}

            ImGui::EndGroup();
        }

        ImGui::Spacing();

        // tab buttons

        ImGui::PushStyleColor(ImGuiCol_ChildBg, {0,0,0,0});
        ImGui::BeginChild("tabs");
        ImGui::PopStyleColor();

        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10 * scale);

        auto& currentTabs = Engine::get().getTabs();

        for (int i = 0; i < currentTabs.size(); i++) {
            std::string it = i18n::get_(currentTabs[i].getTitle());
            ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.5, 0.5));
            ImGui::PushStyleColor(ImGuiCol_Button, m_selectedTab == i ? style->Colors[ImGuiCol_Button] : ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_Text, currentTabs[i].isSearchedFor() ? static_cast<ImVec4>(tm->getSearchedColor()) : style->Colors[ImGuiCol_Text]);
            if (ImGui::Button(it.c_str(), ImVec2(160 * scale, 40 * scale))) {
                m_selectedTab = i;
            }
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
            ImGui::PopStyleColor();
        }

        ImGui::PopStyleVar();

        ImGui::EndChild();

        // user thing

        ImGui::Dummy(ImVec2(0.0f, ImGui::GetContentRegionAvail().y - 80 * scale - style->ItemSpacing.y));
        ImGui::BeginChild("User", ImVec2(188, 80));

        ImGui::EndChild();

        ImGui::End();

        // right window

        ImGui::Begin("window2", nullptr,
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
        recalculateSize(false);

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
        ImGui::BeginChild("modules-wrapper", ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y), false);
        ImGui::PopStyleColor();

        // Render tabs
        for (int i = 0; i < m_tabs.size(); i++) {
            if (m_selectedTab == i) m_tabs[i].draw();
        }

        ImGui::EndChild();

        ImGui::End();
    }

    void SidebarLayout::toggle(bool state) {

    }
}

