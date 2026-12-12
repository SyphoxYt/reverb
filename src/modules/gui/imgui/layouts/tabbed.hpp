#pragma once
#include <modules/gui/namespace.hpp>
#include "layout.hpp"
#include "../core/window.hpp"
#include "../animation/move-action.hpp"

namespace reverb::ui::imgui {
    class TabbedLayout : public Layout {
    public:
        TabbedLayout() { m_mode = LayoutMode::Tabbed; }
        ~TabbedLayout() override = default;

        void init() override;
        void draw() override;
        void toggle(bool state) override;
        void restoreWindowPositions() override;
        bool wantStayVisible() const override;

    public:
        bool shouldRender() const;
        std::vector<std::pair<Window*, ImVec2>> getStackedPositions();
        void stackWindows();
        bool resetWindowPositions();

    private:
        std::vector<Window> m_windows;
        std::vector<std::unique_ptr<animation::MoveAction>> m_actions;
        uint8_t m_preloadStep = 0;
        bool m_needsInitialStack = false;
        bool m_wasDraggingWindow = false;
        bool m_hasLayoutMetrics = false;
        bool m_validateLayoutAfterMetricChange = false;
        bool m_restackAfterScaleChange = false;
        ImVec2 m_lastDisplaySize{};
        float m_lastGlobalScale = 1.f;
        // 0 = hidden, 1 = fully shown. Drives the version watermark's
        // open/close animation alongside the windows.
        float m_watermarkProgress = 0.f;
        // The same for the windows, see drawWindows().
        float m_transition = 0.f;
        // How far off screen each window flies in from.
        std::vector<ImVec2> m_flights;

        void drawWindows(bool moving);
        void chooseFlights();
        void drawWatermark();
    };
}
