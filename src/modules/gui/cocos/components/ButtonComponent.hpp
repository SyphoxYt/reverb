#pragma once
#include <modules/gui/namespace.hpp>
#include "BaseComponentNode.hpp"

#include <modules/gui/components/button.hpp>
#include <modules/gui/theming/manager.hpp>
#include <modules/gui/cocos/popup/options-popup.hpp>

namespace reverb::ui::cocos {
    class ButtonComponentNode : public BaseComponentNode<ButtonComponentNode, CCMenuItemSpriteExtra, ButtonComponent, float> {
    public:
        void toggled(CCObject*) {
            if (auto options = m_component->getOptions())
                OptionsPopup::create(*options)->show();
            else
                m_component->triggerCallback();
        }

        bool init(float width) {
            auto const tm = ThemeManager::get();

            auto label = TranslatedLabel::create(m_component->getTitle());
            auto bg = geode::NineSlice::create("square.png", { 0.0f, 0.0f, 80.0f, 80.0f });
            if (!bg || !label) return false;

            width *= 0.9f;

            bg->setContentSize({width, 28.f});
            bg->setColor(tm->getButtonBackgroundColor().toCCColor3B());
            label->setColor(tm->getButtonForegroundColor().toCCColor3B());
            bool const showOptionsIndicator = m_component->getOptions() && m_component->hasOptionsIndicator();
            label->limitLabelWidth(width - (showOptionsIndicator ? 32.f : 12.f), 1.f, 0.25f);
            bg->addChildAtPosition(label, geode::Anchor::Center);
            if (showOptionsIndicator) {
                auto marker = cocos2d::CCSprite::createWithSpriteFrameName("settings.png"_spr);
                if (marker) {
                    marker->setScale(0.32f);
                    marker->setColor(tm->getCheckboxCheckmarkColor().toCCColor3B());
                    bg->addChildAtPosition(marker, geode::Anchor::Right, {-10.f, 0.f});
                }
            }
            if (!CCMenuItemSpriteExtra::init(
                bg, nullptr, this,
                menu_selector(ButtonComponentNode::toggled))
            ) return false;

            this->setContentSize({ width, 28.f });
            bg->setPositionX(width / 2.f);
            this->m_scaleMultiplier = 1.1f;

            this->setID(fmt::format("button-{}"_spr, m_component->getId()));

            return true;
        }
    };
}
