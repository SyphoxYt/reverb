#pragma once
#include <modules/gui/namespace.hpp>
#include "layout.hpp"
#include "../core/tab.hpp"
#include <chrono>

namespace reverb::ui::imgui {

    class PanelLayout : public Layout {
    public:
        PanelLayout() { m_mode = LayoutMode::Panel; }
        ~PanelLayout() override = default;

        void init() override;
        void draw() override;
        void toggle(bool state) override;
        [[nodiscard]] bool wantStayVisible() const override { return m_animProgress > 0.005f; }

    public:
        static void recalculateSize();

        std::vector<Tab> m_tabs;
        unsigned int m_selectedTab = 0;
        float m_animProgress = 0.f;
        float m_animStartProgress = 0.f;
        float m_animTarget = 0.f;
        float m_animDuration = 0.f;
        float m_animElapsed = 0.f;
        float m_indicatorY = 0.f;
        float m_time = 0.f;
        bool m_dragging = false;
        bool m_indicatorInitialized = false;
        float m_hoverY = 0.f;
        bool m_hoverInitialized = false;
        float m_contentTransition = 1.f;
    };

}
