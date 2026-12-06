#pragma once
#include <modules/gui/namespace.hpp>
#include <modules/gui/popup.hpp>

namespace reverb::ui::cocos {

    class ModalPopup : public geode::Popup {
    protected:
        bool init(reverb::Popup settings);
        void onExit() override;
        cocos2d::CCNode* createButtonSprite(geode::ZStringView text) const;
        void keyBackClicked() override;

        void onBtn1(cocos2d::CCObject* sender);
        void onBtn2(cocos2d::CCObject* sender);

        bool m_cancelable = true;
        reverb::Popup m_settings;
    public:
        static ModalPopup* create(reverb::Popup&& settings);
    };
}
