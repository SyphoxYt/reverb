#include <modules/gui/namespace.hpp>
#include "panel.hpp"

#include <algorithm>
#include <cmath>
#include <Geode/loader/Mod.hpp>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/base-component.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/theming/manager.hpp>
#include <modules/i18n/translations.hpp>

// Panel layout
// ------------
// One floating window: a header you drag by, a navigation rail on the left and
// the selected tab's modules on the right. Everything is drawn from the active
// palette so it follows theme switches without rebuilding anything.
//
// Notes on the old version, so the same bugs don't come back:
//  * It nudged the window position every frame to fake a slide-in. That fought
//    with dragging and slowly walked the window off its spot. Opening now uses
//    only alpha, plus a soft accent glow that grows in.
//  * Dragging was "header hovered + mouse dragging", which also grabbed the
//    panel when you pressed the close button. A drag now starts only from a
//    click on empty header space and lasts until the button is released.

namespace reverb::ui::imgui {
    namespace {
        ImU32 rgba(ImVec4 c, float alpha) {
            return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, std::clamp(alpha, 0.f, 1.f)));
        }

        ImVec4 mix(ImVec4 a, ImVec4 b, float t) {
            return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
        }

        float approach(float current, float target, float speed, float dt) {
            return current + (target - current) * std::min(1.f, dt * speed);
        }

        // Round close button drawn by hand; returns true when clicked.
        bool closeButton(char const* id, float radius, ImVec4 accent, ImVec4 fg, float alpha) {
            auto const pos = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton(id, ImVec2(radius * 2.f, radius * 2.f));
            bool const hovered = ImGui::IsItemHovered();
            bool const held = ImGui::IsItemActive();
            auto* dl = ImGui::GetWindowDrawList();
            ImVec2 const center(pos.x + radius, pos.y + radius);
            dl->AddCircleFilled(center, radius, rgba(accent, (held ? 0.65f : hovered ? 0.45f : 0.18f) * alpha), 24);
            float const arm = radius * 0.38f;
            auto const lineColor = rgba(hovered ? ImVec4(1.f, 1.f, 1.f, 1.f) : fg, 0.92f * alpha);
            dl->AddLine(ImVec2(center.x - arm, center.y - arm), ImVec2(center.x + arm, center.y + arm), lineColor, 1.8f);
            dl->AddLine(ImVec2(center.x - arm, center.y + arm), ImVec2(center.x + arm, center.y - arm), lineColor, 1.8f);
            return ImGui::IsItemClicked(ImGuiMouseButton_Left);
        }
    }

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
        // Ultrawide screens get a wider panel, but never one that is mostly
        // empty space; cap the width relative to the height.
        float const maxWidth = std::min(screenSize.x * 0.90f, screenSize.y * 1.9f);
        auto const scaledSize = ImVec2(
            std::min(920.f * layoutScale, maxWidth),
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
        if (m_animTarget != (isOpen ? 1.f : 0.f)) toggle(isOpen);
        if (!config::get<bool>("menu.animateWindows", true) || m_animDuration <= 0.f) {
            m_animProgress = m_animTarget;
        } else if (m_animElapsed < m_animDuration) {
            m_animElapsed = std::min(m_animDuration, m_animElapsed + dt);
            float const t = m_animElapsed / m_animDuration;
            float const eased = t * t * (3.f - 2.f * t);
            m_animProgress = m_animStartProgress + (m_animTarget - m_animStartProgress) * eased;
        } else {
            m_animProgress = m_animTarget;
        }

        if (m_animProgress <= 0.005f) {
            m_dragging = false;
            return;
        }

        float const eased = std::clamp(m_animProgress, 0.f, 1.f);

        auto* theme = ThemeManager::get();
        auto const scale = theme->getGlobalScale();
        recalculateSize();

        float themeTransition = -1.f;
        if (auto* renderer = ImGuiRenderer::get())
            themeTransition = renderer->updatePanelThemeTransition();

        auto const bg = static_cast<ImVec4>(theme->getBackgroundColor());
        auto const frame = static_cast<ImVec4>(theme->getFrameBackground());
        auto const accent = static_cast<ImVec4>(theme->getTitleBackgroundColor());
        auto const btnHover = static_cast<ImVec4>(theme->getButtonHoveredBackground());
        auto const fg = static_cast<ImVec4>(theme->getForegroundColor());
        auto const muted = static_cast<ImVec4>(theme->getDisabledColor());
        // The shell is a slightly darker, accent-tinted version of the theme
        // background so it reads well over bright levels.
        auto const shell = mix(ImVec4(bg.x * 0.80f, bg.y * 0.80f, bg.z * 0.80f, 1.f), accent, 0.06f);

        m_time += dt;

        auto& style = ImGui::GetStyle();
        float const previousShadowSize = style.WindowShadowSize;
        style.WindowShadowSize = 38.f * scale;
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, eased);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18.f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 13.f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.f * scale, 14.f * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.2f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 6.f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 3.f * scale);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(shell.x, shell.y, shell.z, 0.97f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(accent.x, accent.y, accent.z, 0.42f));
        ImGui::PushStyleColor(ImGuiCol_WindowShadow, ImVec4(0.f, 0.f, 0.f, 0.70f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.f, 0.f, 0.f, 0.f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(accent.x, accent.y, accent.z, 0.35f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(accent.x, accent.y, accent.z, 0.6f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, ImVec4(accent.x, accent.y, accent.z, 0.8f));

        bool opened = ImGui::Begin("##reverb-liquid-panel", nullptr,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

        if (opened) {
            auto winPos = ImGui::GetWindowPos();
            auto winSize = ImGui::GetWindowSize();

            // Header drag (see the note at the top of the file).
            if (m_dragging) {
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    winPos = ImVec2(winPos.x + io.MouseDelta.x, winPos.y + io.MouseDelta.y);
                    ImGui::SetWindowPos(winPos);
                } else {
                    m_dragging = false;
                }
            }

            // Keep at least part of the panel on screen after a resolution
            // change; only correct it when it is actually out of bounds.
            if (io.DisplaySize.x > 0.f && io.DisplaySize.y > 0.f) {
                float const margin = 8.f;
                float const clampedX = std::clamp(winPos.x, margin, std::max(margin, io.DisplaySize.x - winSize.x - margin));
                float const clampedY = std::clamp(winPos.y, margin, std::max(margin, io.DisplaySize.y - winSize.y - margin));
                if (std::abs(clampedX - winPos.x) > 0.5f || std::abs(clampedY - winPos.y) > 0.5f) {
                    winPos = ImVec2(clampedX, clampedY);
                    ImGui::SetWindowPos(winPos);
                }
            }

            auto* dl = ImGui::GetWindowDrawList();
            float const rounding = 18.f * scale;

            // Soft accent halo that fades in with the panel.
            dl->AddRect(ImVec2(winPos.x - 1.f, winPos.y - 1.f),
                ImVec2(winPos.x + winSize.x + 1.f, winPos.y + winSize.y + 1.f),
                rgba(accent, 0.22f * eased * eased), rounding + 1.f, 0, 2.5f * scale);

            // Top sheen.
            dl->AddRectFilledMultiColor(
                winPos, ImVec2(winPos.x + winSize.x, winPos.y + winSize.y * 0.38f),
                rgba(ImVec4(1.f, 1.f, 1.f, 1.f), 0.06f * eased), rgba(btnHover, 0.06f * eased),
                rgba(bg, 0.f), rgba(bg, 0.f));

            // A highlight that slowly travels along the top edge.
            {
                float const span = winSize.x - rounding * 2.f;
                float const t = std::fmod(m_time * 0.18f, 1.f);
                float const center = winPos.x + rounding + span * t;
                float const half = std::max(60.f * scale, span * 0.12f);
                float const y = winPos.y + 1.f;
                dl->AddRectFilledMultiColor(ImVec2(std::max(winPos.x + rounding, center - half), y),
                    ImVec2(center, y + 1.6f), rgba(accent, 0.f), rgba(accent, 0.75f * eased),
                    rgba(accent, 0.75f * eased), rgba(accent, 0.f));
                dl->AddRectFilledMultiColor(ImVec2(center, y),
                    ImVec2(std::min(winPos.x + winSize.x - rounding, center + half), y + 1.6f),
                    rgba(accent, 0.75f * eased), rgba(accent, 0.f), rgba(accent, 0.f), rgba(accent, 0.75f * eased));
            }

            if (themeTransition >= 0.f && themeTransition < 1.f) {
                // The new palette is already live; this sweep just shows the change.
                float const sweepWidth = std::max(90.f * scale, winSize.x * 0.22f);
                float const front = winPos.x - sweepWidth + (winSize.x + sweepWidth * 2.f) * themeTransition;
                float const pulse = std::sin(themeTransition * 3.14159265f);
                auto const glow = rgba(accent, 0.20f * pulse * eased);
                auto const clear = rgba(accent, 0.f);
                dl->PushClipRect(winPos, ImVec2(winPos.x + winSize.x, winPos.y + winSize.y), true);
                dl->AddRectFilledMultiColor(ImVec2(front - sweepWidth * 0.5f, winPos.y),
                    ImVec2(front, winPos.y + winSize.y), clear, glow, glow, clear);
                dl->AddRectFilledMultiColor(ImVec2(front, winPos.y),
                    ImVec2(front + sweepWidth * 0.5f, winPos.y + winSize.y), glow, clear, clear, glow);
                dl->PopClipRect();
            }

            auto& currentTabs = Engine::get().getTabs();
            if (m_selectedTab >= m_tabs.size()) m_selectedTab = 0;
            auto const activeTitle = m_selectedTab < currentTabs.size()
                ? i18n::get_(currentTabs[m_selectedTab].getTitle())
                : m_tabs[m_selectedTab].getTitle();

            // ---- Header ---------------------------------------------------
            float const headerHeight = 46.f * scale;
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(frame.x, frame.y, frame.z, 0.50f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.f, 1.f, 1.f, 0.10f));
            ImGui::BeginChild("##reverb-panel-header", ImVec2(-1.f, headerHeight), true,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            {
                auto const hPos = ImGui::GetWindowPos();
                auto const hSize = ImGui::GetWindowSize();
                auto* hdl = ImGui::GetWindowDrawList();
                hdl->AddRectFilledMultiColor(hPos, ImVec2(hPos.x + hSize.x, hPos.y + hSize.y),
                    rgba(accent, 0.16f * eased), rgba(btnHover, 0.05f * eased), rgba(bg, 0.f), rgba(bg, 0.f));

                // Pulsing status dot.
                float const pulse = 0.5f + 0.5f * std::sin(m_time * 2.4f);
                ImVec2 const dot(hPos.x + 18.f * scale, hPos.y + hSize.y * 0.5f);
                hdl->AddCircleFilled(dot, (6.5f + 2.5f * pulse) * scale, rgba(accent, (0.10f + 0.12f * pulse) * eased), 20);
                hdl->AddCircleFilled(dot, 4.2f * scale, rgba(accent, eased), 20);

                float const padY = (headerHeight - ImGui::GetTextLineHeight()) * 0.5f;
                ImGui::SetCursorPos(ImVec2(32.f * scale, std::max(4.f, padY)));
                ImGui::TextColored(accent, "REVERB");
                ImGui::SameLine(0.f, 6.f * scale);
                ImGui::TextColored(ImVec4(muted.x, muted.y, muted.z, 0.9f), "/");
                ImGui::SameLine(0.f, 6.f * scale);
                ImGui::TextColored(fg, "%s", activeTitle.c_str());

                auto version = geode::Mod::get()->getVersion().toVString();
                if (!version.empty()) version.front() = 'v';
                float const closeRadius = 12.5f * scale;
                float const versionW = ImGui::CalcTextSize(version.c_str()).x;
                float const rightEdge = ImGui::GetWindowContentRegionMax().x;
                float const closeX = rightEdge - closeRadius * 2.f;
                float const versionX = closeX - versionW - 14.f * scale;
                if (versionX > ImGui::GetCursorPosX() + 24.f * scale) {
                    ImGui::SameLine(versionX);
                    ImGui::TextColored(ImVec4(muted.x, muted.y, muted.z, 0.85f), "%s", version.c_str());
                }
                ImGui::SetCursorPos(ImVec2(closeX, (headerHeight - closeRadius * 2.f) * 0.5f));
                if (closeButton("##reverb-panel-close", closeRadius, accent, fg, eased))
                    Engine::get().toggle();

                // Start a drag from empty header space only.
                if (!m_dragging && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() &&
                    ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    m_dragging = true;
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleColor(2);

            ImGui::Dummy(ImVec2(0.f, 4.f * scale));

            auto const available = ImGui::GetContentRegionAvail();
            auto const navWidth = std::clamp(204.f * scale, 148.f * scale, available.x * 0.30f);

            // ---- Navigation rail -----------------------------------------
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(frame.x, frame.y, frame.z, 0.62f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.f, 1.f, 1.f, 0.10f));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.f * scale, 3.f * scale));
            ImGui::BeginChild("##reverb-navigation", ImVec2(navWidth, available.y), true);

            float targetIndicatorY = 0.f;
            float indicatorXMin = 0.f;
            float indicatorXMax = 0.f;
            float targetHoverY = 0.f;
            bool hasHover = false;
            float const rowH = 34.f * scale;
            auto* navDl = ImGui::GetWindowDrawList();

            // Draw the moving highlights first so the labels sit on top of them.
            navDl->ChannelsSplit(2);
            navDl->ChannelsSetCurrent(1);

            for (int i = 0; i < static_cast<int>(m_tabs.size()); ++i) {
                auto const label = i < static_cast<int>(currentTabs.size())
                    ? i18n::get_(currentTabs[i].getTitle()) : m_tabs[i].getTitle();
                bool const selected = m_selectedTab == static_cast<unsigned int>(i);
                bool const searched = i < static_cast<int>(currentTabs.size()) && currentTabs[i].isSearchedFor();

                ImGui::PushID(i);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 9.f * scale);
                ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.f, 0.5f));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(18.f * scale, 0.f));
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.f, 0.f, 0.f, 0.f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.f, 0.f, 0.f, 0.f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.f, 0.f, 0.f, 0.f));
                if (searched) ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(theme->getSearchedColor()));
                else if (selected) ImGui::PushStyleColor(ImGuiCol_Text, fg);
                else ImGui::PushStyleColor(ImGuiCol_Text, muted);

                if (ImGui::Button(label.c_str(), ImVec2(-1.f, rowH)) &&
                    m_selectedTab != static_cast<unsigned int>(i)) {
                    m_selectedTab = static_cast<unsigned int>(i);
                    m_contentTransition = 0.f;
                }

                auto const min = ImGui::GetItemRectMin();
                auto const max = ImGui::GetItemRectMax();
                if (ImGui::IsItemHovered()) {
                    targetHoverY = min.y;
                    hasHover = true;
                }
                if (searched) {
                    navDl->AddCircleFilled(ImVec2(max.x - 10.f * scale, (min.y + max.y) * 0.5f), 3.f * scale,
                        rgba(static_cast<ImVec4>(theme->getSearchedColor()), eased), 12);
                }

                ImGui::PopStyleColor(4);
                ImGui::PopStyleVar(3);

                if (selected) {
                    targetIndicatorY = min.y;
                    indicatorXMin = min.x;
                    indicatorXMax = max.x;
                }
                ImGui::PopID();
            }

            navDl->ChannelsSetCurrent(0);
            if (hasHover && indicatorXMax > indicatorXMin) {
                m_hoverY = m_hoverInitialized ? approach(m_hoverY, targetHoverY, 20.f, dt) : targetHoverY;
                m_hoverInitialized = true;
                navDl->AddRectFilled(ImVec2(indicatorXMin, m_hoverY), ImVec2(indicatorXMax, m_hoverY + rowH),
                    rgba(ImVec4(1.f, 1.f, 1.f, 1.f), 0.06f * eased), 9.f * scale);
            } else {
                m_hoverInitialized = false;
            }

            if (indicatorXMax > indicatorXMin) {
                m_indicatorY = m_indicatorInitialized ? approach(m_indicatorY, targetIndicatorY, 16.f, dt) : targetIndicatorY;
                m_indicatorInitialized = true;
                ImVec2 const pMin(indicatorXMin, m_indicatorY);
                ImVec2 const pMax(indicatorXMax, m_indicatorY + rowH);
                navDl->AddRectFilledMultiColor(pMin, pMax,
                    rgba(accent, 0.34f * eased), rgba(accent, 0.10f * eased),
                    rgba(accent, 0.10f * eased), rgba(accent, 0.34f * eased));
                navDl->AddRect(pMin, pMax, rgba(accent, 0.45f * eased), 9.f * scale, 0, 1.f);
                navDl->AddRectFilled(ImVec2(pMin.x + 5.f * scale, pMin.y + 8.f * scale),
                    ImVec2(pMin.x + 8.f * scale, pMax.y - 8.f * scale), rgba(accent, eased), 2.f * scale);
            }
            navDl->ChannelsMerge();

            ImGui::EndChild();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);

            ImGui::SameLine(0.f, 10.f * scale);
            auto const contentWidth = std::max(100.f, ImGui::GetContentRegionAvail().x);

            // ---- Content stage -------------------------------------------
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(frame.x, frame.y, frame.z, 0.55f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.f, 1.f, 1.f, 0.10f));
            ImGui::BeginChild("##reverb-module-content", ImVec2(contentWidth, available.y), true);
            {
                // Section title with an accent underline that grows on tab change.
                m_contentTransition = std::min(1.f, m_contentTransition + dt * 6.f);
                float const contentEase = 1.f - std::pow(1.f - m_contentTransition, 3.f);

                ImGui::TextColored(fg, "%s", activeTitle.c_str());
                auto const titleMin = ImGui::GetItemRectMin();
                auto const titleMax = ImGui::GetItemRectMax();
                float const lineW = (titleMax.x - titleMin.x) * contentEase;
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(titleMin.x, titleMax.y + 3.f * scale),
                    ImVec2(titleMin.x + lineW, titleMax.y + 5.f * scale),
                    rgba(accent, 0.9f * eased), 1.f * scale);
                ImGui::Dummy(ImVec2(0.f, 8.f * scale));

                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, eased * contentEase);
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (1.f - contentEase) * 8.f * scale);
                m_tabs[m_selectedTab].draw();
                ImGui::PopStyleVar();
            }
            ImGui::EndChild();
            ImGui::PopStyleColor(2);
        }

        ImGui::End();
        ImGui::PopStyleColor(7);
        ImGui::PopStyleVar(7);
        style.WindowShadowSize = previousShadowSize;
    }

    void PanelLayout::toggle(bool state) {
        m_animStartProgress = m_animProgress;
        m_animTarget = state ? 1.f : 0.f;
        m_animElapsed = 0.f;
        m_animDuration = config::get<bool>("menu.animateWindows", true)
            ? static_cast<float>(std::clamp(config::get("menu.animationDuration", 0.3), 0.0, 10.0))
            : 0.f;
        if (m_animDuration <= 0.f) m_animProgress = m_animTarget;
        if (!state) m_dragging = false;
    }
}
