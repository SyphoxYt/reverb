#include <modules/gui/namespace.hpp>
#include "panel.hpp"

#include <algorithm>
#include <cmath>
#include <modules/config/config.hpp>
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
        auto const screenSize = ImGui::GetIO().DisplaySize;
        if (screenSize.x <= 0.f || screenSize.y <= 0.f) return;

        auto const scale = ThemeManager::get()->getGlobalScale();
        auto const layoutScale = scale * 1.45f;
        auto const scaledSize = ImVec2(
            std::min(920.f * layoutScale, screenSize.x * 0.90f),
            std::min(640.f * layoutScale, screenSize.y * 0.88f)
        );
        ImGui::SetNextWindowSize(scaledSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(
            ImVec2((screenSize.x - scaledSize.x) * 0.5f, (screenSize.y - scaledSize.y) * 0.5f),
            ImGuiCond_FirstUseEver
        );
        ImGui::SetNextWindowSizeConstraints(
            ImVec2(std::min(560.f * scale, screenSize.x * 0.8f), std::min(380.f * scale, screenSize.y * 0.7f)),
            ImVec2(screenSize.x * 0.96f, screenSize.y * 0.94f)
        );
    }

    void PanelLayout::draw() {
        if (m_tabs.empty()) return;

        bool const isOpen = Engine::get().isToggled();
        auto const& io = ImGui::GetIO();
        float const dt = std::clamp(io.DeltaTime, 0.001f, 0.05f);
        bool const animate = config::get<bool>("menu.animateWindows", true);

        if (!animate) {
            m_animProgress = isOpen ? 1.f : 0.f;
        } else {
            float const target = isOpen ? 1.f : 0.f;
            float const speed = 11.f;
            m_animProgress += (target - m_animProgress) * std::min(1.f, dt * speed);
            if (std::abs(target - m_animProgress) < 0.005f) m_animProgress = target;
        }

        if (m_animProgress <= 0.005f) return;

        // Smooth cubic ease-out for alpha & subtle vertical entrance
        float const eased = 1.f - std::pow(1.f - m_animProgress, 3.f);

        auto* theme = ThemeManager::get();
        auto const scale = theme->getGlobalScale();
        recalculateSize();

        auto const bg = static_cast<ImVec4>(theme->getBackgroundColor());
        auto const frame = static_cast<ImVec4>(theme->getFrameBackground());
        auto const accent = static_cast<ImVec4>(theme->getTitleBackgroundColor());
        auto const btnHover = static_cast<ImVec4>(theme->getButtonHoveredBackground());
        auto const btnAccent = static_cast<ImVec4>(theme->getButtonActivatedBackground());
        auto const fg = static_cast<ImVec4>(theme->getForegroundColor());
        auto const muted = static_cast<ImVec4>(theme->getDisabledColor());

        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, eased);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18.f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 13.f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.f * scale, 14.f * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.3f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(bg.x * 0.88f, bg.y * 0.88f, bg.z * 0.88f, 0.78f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.f, 1.f, 1.f, 0.24f));

        // Draggable, resizable Liquid Glass shell
        bool opened = ImGui::Begin("##reverb-liquid-panel", nullptr,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

        if (opened) {
            auto winPos = ImGui::GetWindowPos();
            auto winSize = ImGui::GetWindowSize();
            if (io.DisplaySize.x > 0.f && io.DisplaySize.y > 0.f) {
                float const clampedX = std::clamp(winPos.x, 8.f, std::max(8.f, io.DisplaySize.x - winSize.x - 8.f));
                float const clampedY = std::clamp(winPos.y, 8.f, std::max(8.f, io.DisplaySize.y - winSize.y - 8.f));
                if (std::abs(clampedX - winPos.x) > 1.f || std::abs(clampedY - winPos.y) > 1.f) {
                    ImGui::SetWindowPos(ImVec2(clampedX, clampedY));
                    winPos = ImVec2(clampedX, clampedY);
                }
            }

            // Layered Liquid Glass sheen + specular top/bottom edge reflections
            auto* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilledMultiColor(
                winPos,
                ImVec2(winPos.x + winSize.x, winPos.y + winSize.y * 0.42f),
                ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.08f * eased)),
                ImGui::GetColorU32(ImVec4(btnHover.x, btnHover.y, btnHover.z, 0.07f * eased)),
                ImGui::GetColorU32(ImVec4(0.f, 0.f, 0.f, 0.f)),
                ImGui::GetColorU32(ImVec4(0.f, 0.f, 0.f, 0.f))
            );
            dl->AddLine(
                ImVec2(winPos.x + 22.f * scale, winPos.y + 1.5f),
                ImVec2(winPos.x + winSize.x - 22.f * scale, winPos.y + 1.5f),
                ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.42f * eased)),
                1.6f
            );

            float const t = static_cast<float>(ImGui::GetTime());
            auto* winDl = ImGui::GetWindowDrawList();
            winDl->PushClipRect(winPos, ImVec2(winPos.x + winSize.x, winPos.y + winSize.y), true);
            {
                ImVec2 const orb1(
                    winPos.x + winSize.x * (0.18f + 0.06f * std::sin(t * 0.55f)),
                    winPos.y + winSize.y * (0.24f + 0.05f * std::cos(t * 0.42f))
                );
                ImVec2 const orb2(
                    winPos.x + winSize.x * (0.82f + 0.06f * std::cos(t * 0.48f)),
                    winPos.y + winSize.y * (0.76f + 0.06f * std::sin(t * 0.52f))
                );
                float const r1 = std::min(winSize.x, winSize.y) * 0.34f;
                float const r2 = std::min(winSize.x, winSize.y) * 0.38f;
                winDl->AddCircleFilled(orb1, r1, ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.050f * eased)), 36);
                winDl->AddCircleFilled(orb1, r1 * 0.55f, ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.060f * eased)), 32);
                winDl->AddCircleFilled(orb2, r2, ImGui::GetColorU32(ImVec4(btnHover.x, btnHover.y, btnHover.z, 0.045f * eased)), 36);
                winDl->AddCircleFilled(orb2, r2 * 0.52f, ImGui::GetColorU32(ImVec4(btnHover.x, btnHover.y, btnHover.z, 0.055f * eased)), 32);
            }
            winDl->PopClipRect();

            auto& currentTabs = Engine::get().getTabs();
            if (m_selectedTab >= m_tabs.size()) m_selectedTab = 0;
            auto const activeTitle = m_selectedTab < currentTabs.size()
                ? i18n::get_(currentTabs[m_selectedTab].getTitle())
                : m_tabs[m_selectedTab].getTitle();

            // Draggable Liquid Glass Header Bar
            float const headerHeight = 44.f * scale;
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(frame.x, frame.y, frame.z, 0.56f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.f, 1.f, 1.f, 0.16f));
            ImGui::BeginChild("##reverb-panel-header", ImVec2(-1.f, headerHeight), true,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            {
                auto const hPos = ImGui::GetWindowPos();
                auto const hSize = ImGui::GetWindowSize();
                ImGui::GetWindowDrawList()->AddRectFilledMultiColor(
                    hPos, ImVec2(hPos.x + hSize.x, hPos.y + hSize.y),
                    ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.14f * eased)),
                    ImGui::GetColorU32(ImVec4(btnHover.x, btnHover.y, btnHover.z, 0.08f * eased)),
                    ImGui::GetColorU32(ImVec4(0.f, 0.f, 0.f, 0.f)),
                    ImGui::GetColorU32(ImVec4(0.f, 0.f, 0.f, 0.f))
                );

                auto* hdrDl = ImGui::GetWindowDrawList();
                float const pulse = 0.55f + 0.45f * std::sin(t * 2.6f);
                ImVec2 const dotCenter(hPos.x + 14.f * scale, hPos.y + hSize.y * 0.5f);
                hdrDl->AddCircleFilled(dotCenter, 7.5f * scale, ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.24f * pulse * eased)), 16);
                hdrDl->AddCircleFilled(dotCenter, 4.0f * scale, ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, eased)), 16);
                hdrDl->AddLine(
                    ImVec2(hPos.x + 10.f * scale, hPos.y + hSize.y - 1.f),
                    ImVec2(hPos.x + hSize.x - 10.f * scale, hPos.y + hSize.y - 1.f),
                    ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.34f * eased)),
                    1.0f
                );

                float const padY = (headerHeight - ImGui::GetTextLineHeight()) * 0.5f;
                ImGui::SetCursorPos(ImVec2(26.f * scale, std::max(4.f, padY)));
                ImGui::TextColored(accent, "REVERB");
                ImGui::SameLine(0.f, 8.f * scale);
                ImGui::TextColored(fg, "%s", activeTitle.c_str());

                auto const badgeText = "Liquid Glass  ·  Drag header";
                float const badgeW = ImGui::CalcTextSize(badgeText).x + 16.f * scale;
                float const rightX = ImGui::GetWindowContentRegionMax().x - badgeW;
                if (rightX > ImGui::GetCursorPosX() + 20.f) {
                    ImGui::SameLine(rightX);
                    ImGui::TextDisabled("%s", badgeText);
                }

                if (ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                    ImGui::SetWindowPos("##reverb-liquid-panel",
                        ImVec2(winPos.x + io.MouseDelta.x, winPos.y + io.MouseDelta.y));
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleColor(2);

            ImGui::Spacing();

            auto const available = ImGui::GetContentRegionAvail();
            auto const navWidth = std::clamp(204.f * scale, 148.f * scale, available.x * 0.30f);

            // Left Liquid Glass Navigation Rail with smooth sliding indicator pill
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(frame.x, frame.y, frame.z, 0.48f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.f, 1.f, 1.f, 0.14f));
            ImGui::BeginChild("##reverb-navigation", ImVec2(navWidth, available.y), true,
                              ImGuiWindowFlags_AlwaysVerticalScrollbar);

            float targetIndicatorY = 0.f;
            float indicatorXMin = 0.f;
            float indicatorXMax = 0.f;
            float targetHoverY = 0.f;
            bool hasHover = false;
            float const rowH = 34.f * scale;

            for (int i = 0; i < static_cast<int>(m_tabs.size()); ++i) {
                auto const label = i < static_cast<int>(currentTabs.size())
                    ? i18n::get_(currentTabs[i].getTitle()) : m_tabs[i].getTitle();
                bool const selected = m_selectedTab == static_cast<unsigned int>(i);
                bool const searched = i < static_cast<int>(currentTabs.size()) && currentTabs[i].isSearchedFor();

                ImGui::PushID(i);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.f * scale);
                ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.12f, 0.5f));
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.f, 0.f, 0.f, 0.f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.f, 0.f, 0.f, 0.f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(btnAccent.x, btnAccent.y, btnAccent.z, 0.24f));
                if (searched) ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(theme->getSearchedColor()));
                else if (selected) ImGui::PushStyleColor(ImGuiCol_Text, fg);
                else ImGui::PushStyleColor(ImGuiCol_Text, muted);

                if (ImGui::Button(label.c_str(), ImVec2(-1.f, rowH)))
                    m_selectedTab = static_cast<unsigned int>(i);

                if (ImGui::IsItemHovered()) {
                    targetHoverY = ImGui::GetItemRectMin().y;
                    hasHover = true;
                }

                ImGui::PopStyleColor(4);
                ImGui::PopStyleVar(2);

                if (selected) {
                    auto const min = ImGui::GetItemRectMin();
                    auto const max = ImGui::GetItemRectMax();
                    targetIndicatorY = min.y;
                    indicatorXMin = min.x;
                    indicatorXMax = max.x;
                }
                ImGui::PopID();
            }

            if (hasHover && indicatorXMax > indicatorXMin) {
                if (!m_hoverInitialized) {
                    m_hoverY = targetHoverY;
                    m_hoverInitialized = true;
                } else {
                    m_hoverY += (targetHoverY - m_hoverY) * std::min(1.f, dt * 18.f);
                }
                auto* navDl = ImGui::GetWindowDrawList();
                navDl->AddRectFilled(
                    ImVec2(indicatorXMin, m_hoverY),
                    ImVec2(indicatorXMax, m_hoverY + rowH),
                    ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.08f * eased)), 10.f * scale
                );
            } else {
                m_hoverInitialized = false;
            }

            if (indicatorXMax > indicatorXMin) {
                if (!m_indicatorInitialized) {
                    m_indicatorY = targetIndicatorY;
                    m_indicatorInitialized = true;
                } else {
                    m_indicatorY += (targetIndicatorY - m_indicatorY) * std::min(1.f, dt * 16.f);
                }
                auto* navDl = ImGui::GetWindowDrawList();
                ImVec2 const pMin(indicatorXMin, m_indicatorY);
                ImVec2 const pMax(indicatorXMax, m_indicatorY + rowH);
                navDl->AddRectFilled(ImVec2(pMin.x - 2.f, pMin.y - 2.f), ImVec2(pMax.x + 2.f, pMax.y + 2.f),
                    ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.10f * eased)), 12.f * scale);
                navDl->AddRectFilled(pMin, pMax,
                    ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.26f * eased)), 10.f * scale);
                navDl->AddRect(pMin, pMax,
                    ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.56f * eased)), 10.f * scale, 0, 1.2f);
                navDl->AddRectFilled(
                    ImVec2(pMin.x + 3.f * scale, pMin.y + 7.f * scale),
                    ImVec2(pMin.x + 6.5f * scale, pMax.y - 7.f * scale),
                    ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, eased)), 2.f * scale);
            }

            ImGui::EndChild();
            ImGui::PopStyleColor(2);

            ImGui::SameLine(0.f, 12.f * scale);
            auto const contentWidth = std::max(100.f, ImGui::GetContentRegionAvail().x);

            // Right Liquid Glass Content Stage
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(frame.x, frame.y, frame.z, 0.42f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.f, 1.f, 1.f, 0.14f));
            ImGui::BeginChild("##reverb-module-content", ImVec2(contentWidth, available.y), true,
                              ImGuiWindowFlags_AlwaysVerticalScrollbar);
            m_tabs[m_selectedTab].draw();
            ImGui::EndChild();
            ImGui::PopStyleColor(2);
        }

        ImGui::End();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(5);
    }

    void PanelLayout::toggle(bool state) {
        if (state && !config::get<bool>("menu.animateWindows", true)) {
            m_animProgress = 1.f;
        }
    }
}
