#pragma once
#include <modules/gui/namespace.hpp>

namespace reverb::ui {
    class MenuTab;
}

namespace reverb::ui::cocos {
    class ContentView;

    /// @brief A popup with a ContentView for displaying extra hack options.
    class OptionsPopup : public geode::Popup {
    protected:
        bool init(MenuTab const& tab);
        void onExit() override;

    public:
        static OptionsPopup* create(MenuTab const& tab);

    protected:
        geode::NineSlice* m_contentBG = nullptr;
        ContentView* m_contentView = nullptr;
    };
}
