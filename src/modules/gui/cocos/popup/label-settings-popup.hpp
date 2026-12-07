#pragma once
#include <modules/gui/namespace.hpp>
#include <functional.hpp>

namespace reverb::ui {
    class LabelSettingsComponent;
}

namespace reverb::labels {
    struct LabelEvent;
    struct LabelSettings;
}

namespace reverb::hacks::Labels {
    class SmartLabel;
}

namespace reverb::ui::cocos {
    class LabelSettingsPopup : public geode::Popup {
    protected:
        bool init(LabelSettingsComponent* component);

        CCLayer* createSettingsTab();
        CCLayer* createTextTab();
        CCLayer* createEventsTab();
        CCLayer* createPreviewTab();

        void updatePreview(float dt);

        CCNode* createEventCard(labels::LabelEvent& event, size_t index);

    public:
        static LabelSettingsPopup* create(LabelSettingsComponent* component);
        void selectTab(size_t index);
        void onExport(CCObject*);
        void onChooseImage(CCObject*);
        void onCreateEvent(CCObject*);

        void onAlignButton(CCObject* sender);
        void onFontAlignButton(CCObject* sender);

        ~LabelSettingsPopup() override;

    private:
        LabelSettingsComponent* m_component{};
        std::array<class PopupTab*, 4> m_tabs{};
        CCLayer* m_currentTab = nullptr;
        geode::NineSlice* m_contentBG = nullptr;
        hacks::Labels::SmartLabel* m_previewLabel = nullptr;
        CCContentLayer* m_eventsContentLayer = nullptr;
        std::array<cocos2d::CCSprite*, 9> m_alignButtons{};
        std::array<cocos2d::CCSprite*, 3> m_fontAlignButtons{};
    };
}
