#pragma once
#include <modules/gui/namespace.hpp>

#include <modules/gui/imgui/components/theme.hpp>

namespace reverb::ui::imgui::themes {
    /// Reverb's native control language: quiet rows, compact switch capsules,
    /// and a clear settings affordance. It deliberately uses the shared palette
    /// so user themes remain compatible without inheriting another menu's layout.
    class Reverb final : public Theme {
    public:
        void update() const override;
        bool beginWindow(std::string const& title) const override;
        bool checkbox(
            std::string const& label, bool& value, bool isSearchedFor,
            FunctionRef<void()> postDraw
        ) const override;
        bool checkboxWithSettings(
            std::string const& label, bool& value, bool isSearchedFor,
            FunctionRef<void()> callback, FunctionRef<void()> postDraw,
            std::string const& popupId
        ) const override;
        bool button(std::string const& text, bool isSearchedFor) const override;

        ComponentTheme getTheme() const override { return ComponentTheme::Reverb; }
    };

    inline static constexpr Reverb REVERB_THEME;
}
