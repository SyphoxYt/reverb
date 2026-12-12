#include <modules/gui/namespace.hpp>
#include "tabbed.hpp"
#include <utils.hpp>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/base-component.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/theming/manager.hpp>
#include <Geode/loader/Mod.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace reverb::ui::imgui {
    namespace {
        constexpr std::string_view DEFAULT_LAYOUT_REVISION = "reverb-v1-status-editor-theme-layout-14";
    }

    void TabbedLayout::init() {
        m_windows.clear();
        m_actions.clear();
        m_wasDraggingWindow = false;

        // Load tabs
        auto& tabs = Engine::get().getTabs();
        m_windows.reserve(tabs.size());
        for (auto& tab : tabs) {
            m_windows.emplace_back(tab.getTitle(), [tab = &tab] {
                for (auto& component : tab->getComponents()) {
                    if (component->getFlags() & ComponentFlags::DisableTabbed) continue;
                    ImGuiRenderer::get()->visitComponent(component.get());
                }
            });
        }

        // Load saved window states
        {
            auto windowStates = config::get("windows", std::vector<matjson::Value>());
            // Re-sort once for each installed mod version. This makes an update
            // pick up new panels and changed sizes using the same routine as the
            // user's Auto Sort button, while preserving manual moves afterward.
            auto const installedVersion = geode::Mod::get()->getVersion().toVString();
            constexpr auto layoutRevision = DEFAULT_LAYOUT_REVISION;
            m_needsInitialStack =
                config::get<std::string>("menu.lastAutoSortedVersion", "") != installedVersion ||
                config::get<std::string>("menu.lastAutoSortedLayoutRevision", "") != layoutRevision;
            for (auto &windowState: windowStates) {
                auto title = windowState["title"].as<std::string>().unwrapOrDefault();
                auto window = std::ranges::find_if(m_windows, [&title](Window const& w) {
                    return w.getTitle() == title;
                });
                if (window != m_windows.end()) {
                    window->applyJson(windowState);
                    window->setDrawPosition(window->getPosition());
                }
            }
        }

        // Even with window animations disabled, measure all panels once before
        // the first display so Auto Sort uses their real sizes on migration.
        m_preloadStep = (config::get("menu.animateWindows", true) || m_needsInitialStack) ? 0 : 3;
    }

    bool TabbedLayout::shouldRender() const {
        return Engine::get().isToggled() || wantStayVisible();
    }

    bool TabbedLayout::wantStayVisible() const {
        return !m_actions.empty() || m_preloadStep < 3 || m_transition > 0.f;
    }

    void TabbedLayout::draw() {
        switch (m_preloadStep) {
            case 0:
                // Late-initialized feature modules register some of their
                // controls after the renderer is constructed. Apply the same
                // canonical component ordering immediately before the first
                // layout measurement so startup cannot preserve registration
                // order that differs from the Auto Sort action.
                if (m_needsInitialStack)
                    Engine::get().sortComponentsToDefaultOrder();

                // Render windows once, to get the correct size
                ImGui::GetStyle().Alpha = 0.f;
                ImGui::GetStyle().WindowShadowSize = 0.f;
                for (auto &window: m_windows) {
                    // Measure every panel expanded, including panels saved as
                    // collapsed. Auto Sort needs the expanded dimensions.
                    window.setOpen(true);
                    window.draw(true);
                }
                // ImGui resolves AlwaysAutoResize at End(), after Window::draw
                // records its current size. Measure once more on the next
                // frame so attached panels use their real parent height rather
                // than the initial 32 px placeholder that caused collisions.
                m_preloadStep = 1;
                return;
            case 1:
                ImGui::GetStyle().Alpha = 0.f;
                ImGui::GetStyle().WindowShadowSize = 0.f;
                for (auto &window: m_windows) {
                    window.setOpen(true);
                    window.draw(true);
                }
                // Load saved window states
                {
                    auto screenSize = ImGui::GetIO().DisplaySize;
                    bool hasCorruptedPosition = false;
                    bool hasOverlappingWindows = false;
                    auto windowStates = config::get("windows", std::vector<matjson::Value>());
                    for (auto& windowState: windowStates) {
                        auto title = windowState["title"].as<std::string>().unwrapOrDefault();
                        auto window = std::ranges::find_if(m_windows, [&title](Window const& window) {
                            return window.getTitle() == title;
                        });
                        if (window != m_windows.end()) {
                            window->applyJson(windowState);
                            auto pos = window->getPosition();
                            auto size = window->getSize();
                            if (screenSize.x > 0.f && screenSize.y > 0.f &&
                                (pos.x + size.x < 20.f || pos.y + size.y < 20.f ||
                                 pos.x > screenSize.x - 20.f || pos.y > screenSize.y - 20.f)) {
                                hasCorruptedPosition = true;
                            }
                            window->setDrawPosition(window->getPosition());
                        }
                    }
                    // Existing configs can contain saved positions from an
                    // earlier first-run pass where all panels were measured
                    // at their default origin. Detect substantial intersections
                    // and repair that layout once instead of preserving the
                    // pile-up forever.
                    for (size_t i = 0; i < m_windows.size() && !hasOverlappingWindows; ++i) {
                        auto const& a = m_windows[i];
                        if (!a.isOpen()) continue;
                        for (size_t j = i + 1; j < m_windows.size(); ++j) {
                            auto const& b = m_windows[j];
                            if (!b.isOpen()) continue;
                            auto const& aPos = a.getPosition();
                            auto const& bPos = b.getPosition();
                            auto overlapX = std::min(aPos.x + a.getSize().x, bPos.x + b.getSize().x) - std::max(aPos.x, bPos.x);
                            auto overlapY = std::min(aPos.y + a.getSize().y, bPos.y + b.getSize().y) - std::max(aPos.y, bPos.y);
                            if (overlapX > 12.f && overlapY > 12.f) {
                                hasOverlappingWindows = true;
                                break;
                            }
                        }
                    }
                    if (screenSize.x > 0.f && screenSize.y > 0.f &&
                        (hasCorruptedPosition || hasOverlappingWindows || m_needsInitialStack)) {
                        // Call the exact same operation as the Auto Sort Tabs
                        // button so first launch cannot drift from its layout.
                        resetWindowPositions();
                    }
                }
                m_preloadStep = 2;
                return;
            case 2:
                // One more hidden pass at the final positions, then the normal
                // open animation starts from nothing.
                ImGui::GetStyle().Alpha = 0.f;
                ImGui::GetStyle().WindowShadowSize = 0.f;
                for (auto& window : m_windows) {
                    window.setDrawPosition(window.getPosition());
                    window.draw(true);
                }
                ImGui::GetStyle().Alpha = 1.f;
                m_preloadStep = 3;
                m_actions.clear();
                m_transition = 0.f;
                m_lastDisplaySize = ImGui::GetIO().DisplaySize;
                m_lastGlobalScale = ThemeManager::get()->getGlobalScale();
                m_hasLayoutMetrics = m_lastDisplaySize.x > 0.f && m_lastDisplaySize.y > 0.f;
                return;
            default:
                break;
        }

        // Run move actions
        auto const displaySize = ImGui::GetIO().DisplaySize;
        auto const globalScale = ThemeManager::get()->getGlobalScale();
        if (displaySize.x > 0.f && displaySize.y > 0.f) {
            if (m_hasLayoutMetrics &&
                (std::abs(displaySize.x - m_lastDisplaySize.x) > 1.f ||
                 std::abs(displaySize.y - m_lastDisplaySize.y) > 1.f ||
                 std::abs(globalScale - m_lastGlobalScale) > 0.01f)) {
                if (std::abs(globalScale - m_lastGlobalScale) > 0.01f && m_lastGlobalScale > 0.f) {
                    m_restackAfterScaleChange = true;
                    auto const scaleRatio = globalScale / m_lastGlobalScale;
                    for (auto& window : m_windows) {
                        if (!window.isOpen()) window.scaleRememberedSize(scaleRatio);
                    }
                }
                m_validateLayoutAfterMetricChange = true;
            }
            m_lastDisplaySize = displaySize;
            m_lastGlobalScale = globalScale;
            m_hasLayoutMetrics = true;
        }
        bool hadActions = !m_actions.empty();
        auto deltaTime = ImGui::GetIO().DeltaTime;
        for (auto const& action : m_actions)
            action->update(deltaTime);

        // Remove finished actions
        std::erase_if(m_actions, [](auto& action) {
            return action->isFinished();
        });

        if (!shouldRender()) return;

        drawWindows(hadActions);
        drawWatermark();

        // Arrange panels once for a fresh layout. Re-stacking every frame makes
        // manually dragged windows snap back as soon as the mouse is released.
        auto isDragging = config::getTemp<"draggingWindow">(false);
        bool const isScaleDragging = config::getTemp<bool>("interface.ui-scale.dragging", false);
        if (m_restackAfterScaleChange && m_actions.empty() && !isDragging && !isScaleDragging) {
            if (resetWindowPositions()) {
                m_restackAfterScaleChange = false;
                m_validateLayoutAfterMetricChange = false;
            }
        }
        if (m_needsInitialStack && m_actions.empty() && !isDragging) {
            // Fallback for a display size that was unavailable during the
            // hidden measurement pass. Still share the button's exact path.
            if (resetWindowPositions()) {
                // resetWindowPositions persists the current version marker.
            }
        }

        // A resolution, DPI, or UI Scale change can make previously valid
        // positions overlap after ImGui recomputes each panel's size. Keep the
        // user's arrangement when it still fits; re-run the shared Auto Sort
        // algorithm only if the changed dimensions make it invalid.
        if (m_validateLayoutAfterMetricChange && m_actions.empty() && !isDragging) {
            auto const screen = ImGui::GetIO().DisplaySize;
            bool invalid = false;
            for (size_t i = 0; i < m_windows.size() && !invalid; ++i) {
                auto const& a = m_windows[i];
                auto const& ap = a.getPosition();
                auto const& as = a.getSize();
                if (ap.x < 0.f || ap.y < 0.f || ap.x + as.x > screen.x || ap.y + as.y > screen.y) {
                    invalid = true;
                    break;
                }
                for (size_t j = i + 1; j < m_windows.size(); ++j) {
                    auto const& b = m_windows[j];
                    auto const& bp = b.getPosition();
                    auto const& bs = b.getSize();
                    if (std::min(ap.x + as.x, bp.x + bs.x) - std::max(ap.x, bp.x) > 12.f &&
                        std::min(ap.y + as.y, bp.y + bs.y) - std::max(ap.y, bp.y) > 12.f) {
                        invalid = true;
                        break;
                    }
                }
            }
            if (invalid) resetWindowPositions();
            m_validateLayoutAfterMetricChange = false;
        }

        // Persist a completed move immediately, not only when the menu closes.
        if (m_wasDraggingWindow && !isDragging) {
            std::vector<matjson::Value> windowStates;
            windowStates.reserve(m_windows.size());
            for (auto& window : m_windows) windowStates.push_back(window);
            config::set("windows", std::move(windowStates));
            config::save();
        }
        m_wasDraggingWindow = isDragging;

        // Reset dragging state
        // Window::draw only sets this flag when a drag really occurs. Avoid
        // replacing the temporary JSON value on every idle menu frame.
        if (config::getTemp<bool>("draggingWindow", false))
            config::setTemp("draggingWindow", false);

        if (m_actions.empty()) {
            m_canForceKeyboardFocus = false;
        }
    }

    // Every window comes from outside a random side of the screen.
    void TabbedLayout::chooseFlights() {
        auto const screen = ImGui::GetIO().DisplaySize;
        m_flights.clear();
        for (auto const& window : m_windows) {
            auto const at = window.getPosition();
            auto const size = window.getSize();
            // Along the edge it enters from, it starts somewhere else too.
            auto const acrossX = utils::random(std::max(1.f, screen.x - size.x)) - at.x;
            auto const acrossY = utils::random(std::max(1.f, screen.y - size.y)) - at.y;
            switch (utils::random(4)) {
                case 0: m_flights.emplace_back(acrossX, -size.y - at.y); break;
                case 1: m_flights.emplace_back(acrossX, screen.y - at.y); break;
                case 2: m_flights.emplace_back(-size.x - at.x, acrossY); break;
                default: m_flights.emplace_back(screen.x - at.x, acrossY); break;
            }
        }
    }

    // Windows fly in and slow down as they reach their place. Closing sends
    // them off again, and toggling halfway turns them around in mid-air.
    void TabbedLayout::drawWindows(bool moving) {
        auto const& io = ImGui::GetIO();
        bool const open = Engine::get().isToggled();
        if (open && m_transition >= 1.f) {
            for (auto& window : m_windows) window.draw(moving);
            return;
        }

        float const duration = config::get<bool>("menu.animateWindows", true)
            ? static_cast<float>(std::clamp(config::get("menu.animationDuration", 0.25), 0.0, 10.0))
            : 0.f;
        // The first frame after opening can be a slow one. It must not eat
        // the animation.
        float const step = duration > 0.f ? (open ? std::min(io.DeltaTime, 1.f / 30.f) : io.DeltaTime) / duration : 1.f;
        m_transition = std::clamp(m_transition + (open ? step : -step), 0.f, 1.f);
        if (m_transition < 0.001f) {
            m_transition = 0.f;
            return;
        }

        if (m_flights.size() != m_windows.size()) chooseFlights();
        auto const easing = animation::getEasingFunction(
            config::get("menu.animationEasingType", animation::Easing::Cubic),
            config::get("menu.animationEasingMode", animation::EasingMode::EaseOut));
        float const left = 1.f - static_cast<float>(easing(m_transition));
        for (size_t i = 0; i < m_windows.size(); ++i) {
            m_windows[i].draw(true, !moving);
            m_windows[i].shift({m_flights[i].x * left, m_flights[i].y * left});
        }
    }

    // Bottom-right version stamp. It slides in from the right edge and fades
    // up when the menu opens, an accent underline draws itself in after the
    // text, and the whole thing plays backwards when the menu closes. It uses
    // the same duration setting as the windows so both finish together.
    void TabbedLayout::drawWatermark() {
        auto const& io = ImGui::GetIO();
        bool const open = Engine::get().isToggled();
        bool const animate = config::get<bool>("menu.animateWindows", true);
        float const duration = animate
            ? static_cast<float>(std::clamp(config::get("menu.animationDuration", 0.25), 0.05, 10.0)) * 1.15f
            : 0.f;
        float const step = duration > 0.f ? std::clamp(io.DeltaTime, 0.f, 0.05f) / duration : 1.f;
        m_watermarkProgress = std::clamp(m_watermarkProgress + (open ? step : -step), 0.f, 1.f);
        if (m_watermarkProgress <= 0.001f) return;

        // Opening eases out (fast then settles); closing eases in, so the
        // stamp leaves quickly instead of lingering behind the windows.
        float const p = m_watermarkProgress;
        float const ease = open ? 1.f - std::pow(1.f - p, 3.f) : p * p * p;
        float const lineEase = std::clamp((p - 0.35f) / 0.65f, 0.f, 1.f);
        float const lineT = 1.f - std::pow(1.f - lineEase, 3.f);

        auto const markScale = ThemeManager::get()->getGlobalScale();
        auto versionText = geode::Mod::get()->getVersion().toVString();
        if (!versionText.empty()) versionText.front() = 'v';
        auto const fontSize = std::clamp(ThemeManager::get()->getFontSize() * markScale * 5.8f, 68.f, 116.f);
        auto const baseFontSize = std::max(ImGui::GetFontSize(), 1.f);
        auto const textSize = ImGui::CalcTextSize(versionText.c_str());
        auto const textWidth = textSize.x * (fontSize / baseFontSize);
        auto const padX = 16.f * markScale;
        auto const padY = 9.f * markScale;
        auto const width = std::min(std::max(0.f, io.DisplaySize.x - 12.f * markScale), textWidth + padX * 2.f);
        auto const height = fontSize + padY * 2.f;
        float const slide = (1.f - ease) * 48.f * markScale;
        auto const min = ImVec2(std::max(6.f * markScale, io.DisplaySize.x - width - 8.f * markScale) + slide,
                                std::max(6.f * markScale, io.DisplaySize.y - height - 8.f * markScale));
        auto const max = ImVec2(min.x + width, min.y + height);
        auto const alpha = [ease](int value) { return static_cast<int>(static_cast<float>(value) * ease); };

        auto* watermark = ImGui::GetForegroundDrawList();
        watermark->AddRectFilled(min, max, IM_COL32(18, 19, 28, alpha(92)), 6.f * markScale);
        // A restrained eight-pass offset gives the version mark a bold weight
        // even when a bold font atlas is not available in the active theme.
        constexpr std::array<ImVec2, 8> boldOffsets = {{
            {1.f, 0.f}, {-1.f, 0.f}, {0.f, 1.f}, {0.f, -1.f},
            {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}
        }};
        for (auto const& offset : boldOffsets) {
            watermark->AddText(nullptr, fontSize,
                ImVec2(min.x + padX + offset.x, min.y + padY + offset.y),
                IM_COL32(196, 197, 207, alpha(32)), versionText.c_str());
        }
        watermark->AddText(nullptr, fontSize, ImVec2(min.x + padX, min.y + padY),
                           IM_COL32(196, 197, 207, alpha(112)), versionText.c_str());

        if (lineT > 0.f) {
            auto accent = static_cast<ImVec4>(ThemeManager::get()->getTitleBackgroundColor());
            accent.w = 0.55f * ease;
            float const lineY = max.y - 4.f * markScale;
            float const lineX0 = min.x + padX;
            float const lineW = (width - padX * 2.f) * lineT;
            watermark->AddRectFilled(ImVec2(lineX0, lineY), ImVec2(lineX0 + lineW, lineY + 2.f * markScale),
                ImGui::GetColorU32(accent), 1.f * markScale);
        }
    }

    void TabbedLayout::toggle(bool state) {
        m_canForceKeyboardFocus = state;

        if (!state && m_preloadStep >= 3) {
            // Save window states
            std::vector<matjson::Value> windowStates;
            for (auto& window : m_windows) {
                windowStates.push_back(window);
            }
            config::set("windows", windowStates);
        }

        // Cancel any in-flight open/close animations so rapid toggling doesn't
        // leave competing MoveActions mutating m_drawPosition simultaneously.
        m_actions.clear();

        for (auto& window : m_windows) {
            window.setDrawPosition(window.getPosition());
            window.restorePositionOnNextDraw();
        }
        // New directions each time, but not in the middle of a flight.
        if (m_transition <= 0.f || m_transition >= 1.f) chooseFlights();
        // Without an animation there is no closing frame to run it down.
        if (!state && (!config::get<bool>("menu.animateWindows", true) ||
                       config::get("menu.animationDuration", 0.25) <= 0.0)) m_transition = 0.f;
    }

    void TabbedLayout::restoreWindowPositions() {
        for (auto& window : m_windows)
            window.restorePositionOnNextDraw();
    }

    /// @brief Auto-stacks windows on screen.
    std::vector<std::pair<Window*, ImVec2>> TabbedLayout::getStackedPositions() {
        auto firstColumnLock = config::get<"menu.lockFirstColumn", bool>(false);
        constexpr std::array<std::string_view, 2> BuiltInWindows = {"tab.reverb", "tab.keybinds"};
        static constexpr std::array<std::array<std::string_view, 3>, 9> groups = {{
            {"tab.reverb", "tab.keybinds", ""},
            {"tab.bypass", "tab.interface", ""},
            {"tab.creator", "tab.screenshot", ""},
            {"tab.player", "", ""},
            {"tab.level", "", ""},
            {"tab.labels", "", ""},
            {"tab.global", "tab.recorder", ""},
            {"tab.safety", "tab.shortcuts", ""},
            {"tab.display", "tab.speedhack", ""}
        }};

        auto tm = ThemeManager::get();
        auto const scale = tm->getGlobalScale();
        auto margin = tm->getWindowMargin() * scale;
        // Keep the main panels at their previous top alignment. Only the
        // attached utility panels get a wider gap from their parent.
        constexpr std::array<std::string_view, 5> attachedPanels = {
            "tab.keybinds", "tab.interface", "tab.screenshot", "tab.recorder", "tab.shortcuts"
        };
        auto const secondaryGap = 0.f * scale;
        ImVec2 screenSize = ImGui::GetIO().DisplaySize;

        float windowWidth = Window::getResponsiveWidth(scale, screenSize.x, margin);
        auto columns = screenSize.x >= 1200.f ? 9 :
            std::max(1, static_cast<int>((screenSize.x - margin) / (windowWidth + margin)));
        columns = std::min(columns, static_cast<int>(groups.size()));
        float builtInColumnHeight = margin;
        for (auto title : BuiltInWindows) {
            auto it = std::ranges::find_if(m_windows, [&title](Window const& window) {
                return window.getTitle() == title;
            });
            if (it != m_windows.end()) {
                auto const extraGap = title == "tab.keybinds" ? secondaryGap : 0.f;
                builtInColumnHeight += it->getSize().y + margin + extraGap;
            }
        }
        // Keep the Reverb and Keybinds panels together in column one only when
        // both expanded windows fit. Otherwise they would push the lower one
        // past the screen at large UI scales.
        bool const lockBuiltInColumn = firstColumnLock && columns > 1 &&
            builtInColumnHeight <= screenSize.y;

        float freeSpace = margin;
        if (config::get<"menu.horizontallyCenter", bool>(true)) {
            freeSpace += (screenSize.x - margin - (columns * (windowWidth + margin))) * 0.5f;
        }

        std::vector<std::pair<Window*, ImVec2>> positions;
        positions.reserve(m_windows.size());

        // Keep each Reverb category and its attached panel together on wide and
        // compact layouts. Compact screens place groups in the shortest column.
        std::vector<float> heights(static_cast<size_t>(columns), margin);
        size_t firstAvailableColumn = 0;
        auto const bottomLimit = std::max(margin, screenSize.y - margin);
        auto chooseColumn = [&](size_t preferred, float windowHeight) {
            if (preferred < heights.size() && heights[preferred] + windowHeight <= bottomLimit)
                return preferred;
            size_t best = preferred < heights.size() ? preferred : 0;
            bool foundFit = false;
            for (size_t column = firstAvailableColumn; column < heights.size(); ++column) {
                if (heights[column] + windowHeight > bottomLimit) continue;
                if (!foundFit || heights[column] < heights[best]) best = column;
                foundFit = true;
            }
            if (foundFit) return best;
            auto begin = heights.begin() + static_cast<std::ptrdiff_t>(firstAvailableColumn);
            return static_cast<size_t>(std::distance(heights.begin(), std::ranges::min_element(begin, heights.end())));
        };
        auto placeGroup = [&](size_t groupIndex, size_t preferredColumn) {
            for (auto title : groups[groupIndex]) {
                if (title.empty()) continue;
                auto it = std::ranges::find_if(m_windows, [title](Window const& window) {
                    return window.getTitle() == title;
                });
                if (it == m_windows.end()) continue;
                auto const attached = std::ranges::find(attachedPanels, title) != attachedPanels.end();
                auto const extraGap = attached ? secondaryGap : 0.f;
                auto column = chooseColumn(preferredColumn, it->getSize().y + margin + extraGap);
                auto const y = heights[column] + extraGap;
                positions.emplace_back(&*it,
                    ImVec2(freeSpace + static_cast<float>(column) * (windowWidth + margin), y));
                heights[column] = y + it->getSize().y + margin;
            }
        };

        size_t firstGroup = 0;
        if (lockBuiltInColumn) {
            placeGroup(0, 0);
            firstGroup = 1;
            firstAvailableColumn = 1;
        }

        if (screenSize.x >= 1200.f) {
            for (size_t group = firstGroup; group < groups.size(); ++group)
                placeGroup(group, group);
        } else {
            for (size_t group = firstGroup; group < groups.size(); ++group) {
                auto begin = heights.begin() + static_cast<std::ptrdiff_t>(firstAvailableColumn);
                auto column = static_cast<size_t>(std::distance(heights.begin(), std::ranges::min_element(begin, heights.end())));
                placeGroup(group, column);
            }
        }

        // Any add-on tabs not in the stock map still participate in Auto Sort.
        std::vector<bool> placed(m_windows.size(), false);
        for (auto const& entry : positions) {
            auto index = static_cast<size_t>(std::distance(m_windows.data(), entry.first));
            if (index < placed.size()) placed[index] = true;
        }
        for (size_t i = 0; i < m_windows.size(); ++i) {
            if (placed[i]) continue;
            auto begin = heights.begin() + static_cast<std::ptrdiff_t>(firstAvailableColumn);
            auto column = static_cast<size_t>(std::distance(heights.begin(), std::ranges::min_element(begin, heights.end())));
            auto const shortcutsNudge = m_windows[i].getTitle() == "tab.shortcuts"
                ? std::min(8.f * scale, margin * 0.5f) : 0.f;
            positions.emplace_back(&m_windows[i], ImVec2(
                freeSpace + static_cast<float>(column) * (windowWidth + margin), heights[column] + shortcutsNudge));
            heights[column] += m_windows[i].getSize().y + margin + shortcutsNudge;
        }

        // Keep the compact Shortcuts panel on the same visual rhythm as nearby
        // windows after all grouped positions are finalized.
        auto shortcuts = std::ranges::find_if(positions, [](auto const& entry) {
            return entry.first->getTitle() == "tab.shortcuts";
        });
        if (shortcuts != positions.end()) {
            auto const alignmentNudge = std::min(8.f * scale, margin * 0.5f);
            shortcuts->second.x = std::max(margin, shortcuts->second.x - alignmentNudge);
            shortcuts->second.y += alignmentNudge;
        }

        return positions;
    }

    void TabbedLayout::stackWindows() {
        double duration = config::get<"menu.animationDuration", double>(0.25);
        auto easingType = config::get<"menu.animationEasingType", animation::Easing>(animation::Easing::Cubic);
        auto easingMode = config::get<"menu.animationEasingMode", animation::EasingMode>(animation::EasingMode::EaseOut);
        auto easing = animation::getEasingFunction(easingType, easingMode);

        for (auto& [window, target] : getStackedPositions()) {
            // Check if the window is already in the correct position
            if (window->getPosition().x == target.x && window->getPosition().y == target.y)
                continue;

            m_actions.push_back(window->animateTo(target, duration, easing, true));
        }
    }

    bool TabbedLayout::resetWindowPositions() {
        auto const screenSize = ImGui::GetIO().DisplaySize;
        if (screenSize.x <= 0.f || screenSize.y <= 0.f || m_windows.empty()) return false;

        m_actions.clear();
        for (auto& [window, target] : getStackedPositions()) {
            window->setPosition(target);
            window->setDrawPosition(target);
            window->restorePositionOnNextDraw();
        }

        std::vector<matjson::Value> windowStates;
        windowStates.reserve(m_windows.size());
        for (auto& window : m_windows) windowStates.push_back(window);
        config::set("windows", std::move(windowStates));
        config::set("menu.lastAutoSortedVersion", geode::Mod::get()->getVersion().toVString());
        config::set("menu.lastAutoSortedLayoutRevision", DEFAULT_LAYOUT_REVISION);
        config::save();
        m_needsInitialStack = false;
        return true;
    }
}
