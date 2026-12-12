#pragma once
#include <modules/gui/namespace.hpp>

#include <functional.hpp>
#include <string>
#include <functional>
#include <imgui.h>
#include "../animation/easing.hpp"
#include "../animation/move-action.hpp"

struct ImGuiWindow;

namespace reverb::ui::imgui {

    /// @brief A window that can contain components, has its own title and position.
    /// Supports drag and drop, can be minimized, supports animations.
    class Window {
    public:
        static constexpr ImVec2 MIN_SIZE{200, 1}; // Compact width keeps the nine reference columns usable.
        static constexpr ImVec2 MAX_SIZE{200, 1000};
        static float getResponsiveWidth(float scale, float screenWidth, float margin);

    public:
        /// @brief Create new instance of `Window` with default title and draw callback
        Window() : m_title("Window"), m_isOpen(true), m_position(0, 0), m_drawPosition(0, 0), m_size(MIN_SIZE) {}

        /// @brief Create new instance of `Window` with set title and draw callback
        /// @param title Title of the window
        /// @param onDraw Callback which will be called when the window is drawn
        Window(std::string title, Function<void()>&& onDraw);

        /// @brief Draw the window
        /// @param isAnimating The window's position is driven from outside
        /// @param inPlace It animates without leaving its resting position
        void draw(bool isAnimating = false, bool inPlace = false);

        /// @brief Move what was just drawn, children included. Works on the
        /// finished vertices, so the window itself stays at its place and
        /// nothing has to be laid out again.
        void shift(ImVec2 const& offset) const;

        /// @brief Check whether the window is opened
        /// @return True if the window is opened
        [[nodiscard]] bool isOpen() const;

        /// @brief Set whether the window is opened
        /// @param open Whether the window should be opened
        void setOpen(bool open);

        /// @brief Check whether the window is located in the visible area
        /// @return True if the window is located in the visible area
        [[nodiscard]] bool isOnScreen() const;

        [[nodiscard]] std::string const& getTitle() const;
        void setTitle(std::string title);

        [[nodiscard]] ImVec2 const& getPosition() const;
        void setPosition(ImVec2 const& position);

        [[nodiscard]] ImVec2 const& getDrawPosition() const;
        void setDrawPosition(ImVec2 const& position);
        void restorePositionOnNextDraw();

        [[nodiscard]] ImVec2 const& getSize() const;
        void setSize(ImVec2 const& size);
        void scaleRememberedSize(float scale);

        void applyJson(matjson::Value const& json);

        /// @brief Create new `MoveAction` instance for the window
        /// @param target Target position
        /// @param duration How long the animation should last in seconds
        /// @param easing Easing mode (see "animation/easing.hpp")
        /// @param useRealPosition Whether to change the actual position of the window
        std::unique_ptr<animation::MoveAction> animateTo(
            ImVec2 const& target,
                double duration,
                animation::EasingFunction easing,
                bool useRealPosition = false);

    private:
        Function<void()> m_drawCallback; // Callback which will be called when the window is drawn
        std::string m_title; // Window title

        ImVec2 m_position;     // Window position in opened state
        ImVec2 m_drawPosition; // Window position used for drawing (used for animations)
        ImVec2 m_size;         // Window size

        bool m_isOpen;       // Whether the window is collapsed or not
        bool m_restorePosition = false;
        bool m_wasAnimating = false;
        ImGuiWindow* m_handle = nullptr; // Only valid right after draw()
    };
}

template <>
struct matjson::Serialize<reverb::ui::imgui::Window> {
    static Value toJson(reverb::ui::imgui::Window const& window);
    static geode::Result<reverb::ui::imgui::Window> fromJson(Value const& value);
};
