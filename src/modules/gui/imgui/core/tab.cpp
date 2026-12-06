#include <modules/gui/namespace.hpp>
#include "tab.hpp"
#include <modules/config/config.hpp>

namespace reverb::ui::imgui {

    Tab::Tab(std::string title, Function<void()>&& onDraw) {
        m_title = std::move(title);
        m_drawCallback = std::move(onDraw);
        m_isOpen = false;
    }

    void Tab::draw() {
        ImGui::Columns(1, nullptr, false);

        ImGui::PushStyleVar(7, 15.f);
        // Route wheel movement directly to the hovered tab child. Native ImGui
        // wheel routing intentionally ignores Ctrl+wheel and can retain a
        // wheeling-window lock across menu animations/Auto Sort. The menu has
        // no Ctrl+wheel zoom behavior, so handle the child scroll explicitly.
        bool const visible = ImGui::BeginChild(
            (m_title + "-tab").c_str(),
            ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y),
            false,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse
        );
        ImGui::PopStyleVar();

        if (visible) {
            auto& io = ImGui::GetIO();
            if (ImGui::IsWindowHovered()) {
                auto const step = ImGui::GetFontSize() * 5.f;
                if (io.MouseWheel != 0.f && ImGui::GetScrollMaxY() > 0.f) {
                    ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseWheel * step);
                }
                if (io.MouseWheelH != 0.f && ImGui::GetScrollMaxX() > 0.f) {
                    ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseWheelH * step);
                }
            }
            m_drawCallback();
        }

        ImGui::EndChild();
    }

    bool Tab::isOpen() const { return m_isOpen; }

    void Tab::setOpen(bool open) { m_isOpen = open; }

    std::string const& Tab::getTitle() const { return m_title; }

    void Tab::setTitle(std::string title) { m_title = std::move(title); }
}
