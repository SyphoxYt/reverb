#include <modules/gui/namespace.hpp>
#include "window.hpp"
#include <algorithm>
#include <cmath>
#include <modules/config/config.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/theming/manager.hpp>
#include <imgui_internal.h>

namespace reverb::ui::imgui {

    float Window::getResponsiveWidth(float scale, float screenWidth, float margin) {
        auto const baseWidth = MAX_SIZE.x * scale;
        // The nine-column layout should use the actual available width. Capping
        // panels at the 1080p width leaves large unused gutters on ultrawide
        // displays and makes the menu look shifted into the center.
        if (screenWidth < 1200.f) return baseWidth;
        auto const availableColumn = (screenWidth - margin * 10.f) / 9.f;
        return std::max(100.f, availableColumn);
    }

    Window::Window(std::string title, Function<void()>&& onDraw) {
        m_title = std::move(title);
        m_drawCallback = std::move(onDraw);
        m_position = ImVec2(0, 0);
        m_drawPosition = m_position;
        m_size = ImVec2(MIN_SIZE);
        m_isOpen = true;
    }

    void Window::draw(bool isAnimating, bool inPlace) {
        m_handle = nullptr;
        auto screenSize = ImGui::GetIO().DisplaySize;

        // Self-heal if a window's saved resting position ended up off-screen
        // (e.g., from an earlier bug or resolution change).
        if (!isAnimating && Engine::get().isToggled() && screenSize.x > 0.f && screenSize.y > 0.f) {
            constexpr float minVisible = 20.f;
            bool offScreen = m_position.x + m_size.x < minVisible ||
                             m_position.y + m_size.y < minVisible ||
                             m_position.x > screenSize.x - minVisible ||
                             m_position.y > screenSize.y - minVisible;
            if (offScreen) {
                m_position.x = std::clamp(m_position.x, 0.f, std::max(0.f, screenSize.x - m_size.x));
                m_position.y = std::clamp(m_position.y, 0.f, std::max(0.f, screenSize.y - m_size.y));
                m_drawPosition = m_position;
                m_restorePosition = true;
            }
        }

        // The hidden first-launch measurement pass must render even saved
        // off-screen panels so Auto Sort has their real expanded dimensions.
        if (!m_restorePosition && !isAnimating && !isOnScreen())
            return;

        auto tm = ThemeManager::get();
        auto scale = tm->getGlobalScale();

        // Bound each window to the visible area before measuring it. Without
        // this, the first hidden layout pass can size windows taller than the
        // screen; the auto-stack then uses stale heights and places panels on
        // top of each other after they are clamped back on-screen.
        auto bottomMargin = tm->getWindowMargin();
        auto safeTop = isAnimating && !inPlace ? 0.f :
            std::clamp(m_position.y, 0.f, std::max(0.f, screenSize.y - bottomMargin));
        auto availableHeight = std::max(MIN_SIZE.y * scale, screenSize.y - safeTop - bottomMargin);
        auto maxSizeH = std::min(MAX_SIZE.y * scale, availableHeight);

        auto const windowWidth = tm->getLayoutMode() == LayoutMode::Tabbed
            ? getResponsiveWidth(scale, screenSize.x, bottomMargin * scale)
            : MAX_SIZE.x * scale;
        ImGui::SetNextWindowSizeConstraints({windowWidth, MIN_SIZE.y * scale},
                                            {windowWidth, maxSizeH});

        // Apply positions while animating, closing, or restoring. Forcing a
        // position every frame in steady state overrides ImGui's title-bar drag.
        bool forcePosition = isAnimating || m_restorePosition || m_wasAnimating || !Engine::get().isToggled();
        if (forcePosition)
            ImGui::SetNextWindowPos(m_drawPosition, ImGuiCond_Always);
        ImGui::SetNextWindowCollapsed(!m_isOpen, ImGuiCond_Always);


        auto visible = ImGuiRenderer::get()->beginWindow(m_title);
        if (auto* current = ImGui::GetCurrentWindowRead()) m_handle = current->RootWindow;
        m_restorePosition = false;
        if (visible) {
            m_drawCallback();
        }

        // Only record user drag when the menu is open, settled, and not animating,
        // so in-flight or closing animations never overwrite m_position.
        if (!forcePosition) {
            auto actualPosition = ImGui::GetWindowPos();
            auto movedX = actualPosition.x - m_position.x;
            auto movedY = actualPosition.y - m_position.y;
            bool movedByUser = std::abs(movedX) > 0.5f || std::abs(movedY) > 0.5f;
            if (movedByUser) {
                m_position = actualPosition;
                m_drawPosition = actualPosition;
                config::setTemp("draggingWindow", true);
            }
        }
        m_wasAnimating = isAnimating;

        // Keep the last expanded size when a window is collapsed. Auto Sort
        // and collision checks need the full content height or collapsed tabs
        // can be packed together and overlap as soon as the user opens them.
        m_isOpen = !ImGui::IsWindowCollapsed();
        if (m_isOpen) m_size = ImGui::GetWindowSize();

        ImGuiRenderer::get()->endWindow();
    }

    void Window::shift(ImVec2 const& offset) const {
        if (!m_handle) return;
        auto const apply = [&](auto const& self, ImGuiWindow* window) -> void {
            for (auto& vertex : window->DrawList->VtxBuffer) {
                vertex.pos.x += offset.x;
                vertex.pos.y += offset.y;
            }
            for (auto& command : window->DrawList->CmdBuffer) {
                command.ClipRect.x += offset.x;
                command.ClipRect.y += offset.y;
                command.ClipRect.z += offset.x;
                command.ClipRect.w += offset.y;
            }
            for (auto* child : window->DC.ChildWindows)
                if (child->Active) self(self, child);
        };
        apply(apply, m_handle);
    }

    bool Window::isOpen() const { return m_isOpen; }

    void Window::setOpen(bool open) { m_isOpen = open; }

    bool Window::isOnScreen() const {
        ImVec2 screenSize = ImGui::GetIO().DisplaySize;
        return m_drawPosition.x + m_size.x >= 0 &&
               m_drawPosition.y + m_size.y >= 0 &&
               m_drawPosition.x < screenSize.x &&
               m_drawPosition.y < screenSize.y;
    }

    std::string const& Window::getTitle() const { return m_title; }

    void Window::setTitle(std::string title) { m_title = std::move(title); }

    ImVec2 const& Window::getPosition() const { return m_position; }

    void Window::setPosition(ImVec2 const& position) { m_position = position; }

    ImVec2 const& Window::getDrawPosition() const { return m_drawPosition; }

    void Window::setDrawPosition(ImVec2 const& position) { m_drawPosition = position; }

    void Window::restorePositionOnNextDraw() { m_restorePosition = true; }

    ImVec2 const& Window::getSize() const { return m_size; }

    void Window::setSize(ImVec2 const& size) { m_size = size; }

    void Window::scaleRememberedSize(float scale) {
        if (!std::isfinite(scale) || scale <= 0.f) return;
        m_size.x = std::max(MIN_SIZE.x * scale, m_size.x * scale);
        m_size.y = std::max(MIN_SIZE.y * scale, m_size.y * scale);
    }

    void Window::applyJson(matjson::Value const& json) {
        if (json.contains("pos")) {
            auto& pos = json["pos"];
            setPosition({
                pos["x"].as<float>().unwrapOrDefault(),
                pos["y"].as<float>().unwrapOrDefault()
            });
        }
        if (json.contains("open")) {
            setOpen(json["open"].as<bool>().unwrapOrDefault());
        }
        if (json.contains("title")) {
            setTitle(json["title"].as<std::string>().unwrapOrDefault());
        }
    }

    std::unique_ptr<animation::MoveAction> Window::animateTo(ImVec2 const& target, double duration, animation::EasingFunction easing, bool useRealPosition) {
        auto action = animation::MoveAction::create(duration, &m_drawPosition, target, easing);

        if (useRealPosition)
            m_position = target;

        return std::move(action);
    }
}

matjson::Value matjson::Serialize<reverb::ui::imgui::Window>::toJson(reverb::ui::imgui::Window const& window) {
    return makeObject({
        {"pos", makeObject({
            {"x", window.getPosition().x},
            {"y", window.getPosition().y}
        })},
        {"open", window.isOpen()},
        {"title", window.getTitle()}
    });
}

geode::Result<reverb::ui::imgui::Window> matjson::Serialize<reverb::ui::imgui::Window>::fromJson(Value const& value) {
    return geode::Err("Use Window::applyJson() instead of deserializing directly");
}
