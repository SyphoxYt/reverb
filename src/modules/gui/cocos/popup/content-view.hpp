#pragma once
#include <modules/gui/namespace.hpp>

namespace reverb::ui {
    class MenuTab;
}

namespace reverb::ui::cocos {
    class ScrollLayer;

    /// @brief A container that displays the current tab components.
    class ContentView : public cocos2d::CCNode {
    protected:
        //geode::ScrollLayer* m_contentLayer = nullptr;
        ScrollLayer* m_contentLayer = nullptr;

    public:
        static ContentView* create(cocos2d::CCSize const& size, MenuTab const& tab);
        void setContent(MenuTab const& tab, bool resetScroll = true) const;

    protected:
        bool init(cocos2d::CCSize const& size, MenuTab const& tab);
        void loadContent(MenuTab const& tab) const;
    };
}
