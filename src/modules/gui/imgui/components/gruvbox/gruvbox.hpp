#pragma once
#include <modules/gui/namespace.hpp>
#include <modules/gui/imgui/components/theme.hpp>

namespace reverb::ui::imgui::themes {
    class Gruvbox final : public Theme {
        bool checkbox(
            std::string const& label, bool& value, bool isSearchedFor,
            FunctionRef<void()> postDraw
        ) const override;

        ComponentTheme getTheme() const override { return ComponentTheme::Gruvbox; }
    };

    inline static constexpr Gruvbox GRUVBOX_THEME;
}
