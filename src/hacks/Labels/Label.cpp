#include "Label.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include <modules/config/config.hpp>
#include <modules/labels/variables.hpp>
#include <hacks/Global/SafeMode.hpp>
#include "LabelContainer.hpp"

namespace reverb::hacks::Labels {

    bool SmartLabel::init(std::string_view text, std::string const& font) {
        if (!EmojiLabel::init("", font))
            return false;

        auto res = rift::compile(text);
        if (res.isErr()) {
            m_error = res.unwrapErr().message();
            m_script = nullptr;
        } else {
            m_script = std::move(res.unwrap());
        }

        return true;
    }

    static void updateCheatIndicator(SmartLabel* label) {
        bool visible = config::get<"labels.cheat-indicator.visible">(false);

        if (!visible) {
            label->setVisible(false);
            return;
        }

        auto indicatorStatus = Global::getCheatIndicatorStatus();
        bool hasTripped = config::getTemp<"trippedSafeMode">(false);
        bool showOnlyCheating = config::get<"labels.cheat-indicator.only-cheating">(false);

        if (showOnlyCheating && indicatorStatus == 0 && !hasTripped) {
            label->setVisible(false);
            return;
        }

        label->setVisible(true);
        auto scale = static_cast<float>(config::get<"labels.cheat-indicator.scale", double>(1.0f));
        if (!std::isfinite(scale)) scale = 1.f;
        label->setScale(std::clamp(scale, 0.1f, 2.f));
        auto opacity = static_cast<float>(config::get<"labels.cheat-indicator.opacity", double>(0.35f));
        if (!std::isfinite(opacity)) opacity = 0.35f;
        label->setOpacity(static_cast<GLubyte>(std::clamp(opacity, 0.f, 1.f) * 255.f));

        // Cheating - Red, Tripped - Orange, Normal - Green
        auto color = indicatorStatus == 2 ? reverb::ui::Colors::RED : (indicatorStatus == 1 || hasTripped)
                                ? reverb::ui::Color{1.f, 0.48f, 0.08f}
                                : reverb::ui::Colors::GREEN;
        label->setColor(color.toCCColor3B());
    }

    void SmartLabel::update() {
        if (m_settings) {
            if (m_settings->hasEvents()) {
                auto [visible, scale, color, font] = m_settings->processEvents();
                this->setFont(font);
                this->setScale(scale);
                this->setColor(color.toCCColor3B());
                this->setOpacity(color.getAlphaByte());
                this->setVisible(visible);
            }
        } else {
            updateCheatIndicator(this);
        }

        if (!isVisible()) {
            if (m_wasVisible) {
                m_wasVisible = false;
                if (m_parentContainer) m_parentContainer->invalidate();
            }
            return;
        }

        // Absolute labels are positioned from the live design size. This also
        // makes edits to offsets/alignment and runtime resolution changes take
        // effect without rebuilding the UILayer.
        if (m_settings && m_settings->absolutePosition) {
            if (auto* director = cocos2d::CCDirector::sharedDirector())
                updateAbsolutePosition(director->getWinSize());
        }

        if (m_settings && m_settings->imageLabel && m_imageSprite) {
            m_imageSprite->setColor(getColor());
            m_imageSprite->setOpacity(getOpacity());
        }

        if (!m_wasVisible) {
            m_wasVisible = true;
            if (m_parentContainer) m_parentContainer->invalidate();
        }

        // Re-evaluate the script
        if (m_settings && m_settings->imageLabel) {
            // Image labels have no expression string; their sprite still uses
            // the same parent scale, opacity, and alignment layout as text.
        } else if (m_script) {
            auto res = m_script->run(labels::VariableManager::get().getVariables());
            if (res.isOk()) {
                auto text = res.unwrap();
                this->setString(text);
            } else {
                this->setString(res.unwrapErr().message());
            }
        } else {
            this->setString(m_error);
        }

        auto size = this->getContentSize();
        size.height *= m_fScaleY;

        // Scale changes affect the label's occupied space even when its text
        // dimensions stay constant. Invalidate the alignment layout when that
        // happens so a live Cheat Indicator edit cannot overlap or drift away.
        auto const currentScale = this->getScale();
        if (std::abs(currentScale - m_lastScale) > 0.001f) {
            m_lastScale = currentScale;
            if (m_parentContainer) m_parentContainer->invalidate();
        }

        // If the height has changed, update the container
        if (size.height != m_lastHeight) {
            if (m_heightMultiplier != 1.0f) {
                size.height *= m_heightMultiplier;
                this->setContentSize({ size.width, size.height / m_fScaleY });
            }

            m_lastHeight = size.height;
            if (m_parentContainer) {
                m_parentContainer->invalidate();
            }
        }
    }

    bool SmartLabel::setImage(std::string const& path, float cornerRadius) {
        if (m_imageClip) {
            m_imageClip->removeFromParentAndCleanup(true);
            m_imageClip = nullptr;
            m_imageSprite = nullptr;
        }

        auto* sprite = cocos2d::CCSprite::create(path.c_str());
        if (!sprite) return false;

        auto const size = sprite->getContentSize();
        if (size.width <= 0.f || size.height <= 0.f) return false;
        auto* stencil = cocos2d::CCDrawNode::create();
        std::vector<cocos2d::CCPoint> points;
        constexpr int segments = 8;
        auto const radius = std::clamp(cornerRadius, 0.f, std::min(size.width, size.height) / 2.f);
        if (radius <= 0.f) {
            points = {{0.f, 0.f}, {size.width, 0.f}, {size.width, size.height}, {0.f, size.height}};
        } else {
            float const corners[4][3] = {
                {size.width - radius, size.height - radius, 0.f},
                {radius, size.height - radius, 90.f},
                {radius, radius, 180.f},
                {size.width - radius, radius, 270.f}
            };
            for (auto const& corner : corners) {
                for (int step = 0; step <= segments; ++step) {
                    float const angle = (corner[2] + 90.f * static_cast<float>(step) / segments) *
                        (std::numbers::pi_v<float> / 180.f);
                    points.push_back({corner[0] + radius * std::cos(angle), corner[1] + radius * std::sin(angle)});
                }
            }
        }
        stencil->drawPolygon(points.data(), static_cast<unsigned int>(points.size()),
            cocos2d::ccColor4F{1.f, 1.f, 1.f, 1.f}, 0.f, cocos2d::ccColor4F{0.f, 0.f, 0.f, 0.f});

        auto* clip = cocos2d::CCClippingNode::create(stencil);
        if (!clip) return false;
        clip->setAlphaThreshold(0.05f);
        clip->setContentSize(size);
        clip->setAnchorPoint({0.f, 0.f});
        sprite->setPosition({size.width / 2.f, size.height / 2.f});
        clip->addChild(sprite);
        addChild(clip);
        setContentSize(size);
        m_imageClip = clip;
        m_imageSprite = sprite;
        return true;
    }

    void SmartLabel::updateAbsolutePosition(cocos2d::CCSize const& winSize) {
        if (!m_settings || !m_settings->absolutePosition) return;
        auto const& offset = m_settings->offset;
        switch (m_settings->alignment) {
            case LabelsContainer::Alignment::TopLeft:
                setAnchorPoint({0, 1}); setPosition(offset.x, winSize.height - offset.y); break;
            case LabelsContainer::Alignment::TopCenter:
                setAnchorPoint({0.5f, 1}); setPosition(winSize.width / 2 + offset.x, winSize.height - offset.y); break;
            case LabelsContainer::Alignment::TopRight:
                setAnchorPoint({1, 1}); setPosition(winSize.width - offset.x, winSize.height - offset.y); break;
            case LabelsContainer::Alignment::CenterLeft:
                setAnchorPoint({0, 0.5f}); setPosition(offset.x, winSize.height / 2 - offset.y); break;
            case LabelsContainer::Alignment::Center:
                setAnchorPoint({0.5f, 0.5f}); setPosition(winSize.width / 2 + offset.x, winSize.height / 2 - offset.y); break;
            case LabelsContainer::Alignment::CenterRight:
                setAnchorPoint({1, 0.5f}); setPosition(winSize.width - offset.x, winSize.height / 2 - offset.y); break;
            case LabelsContainer::Alignment::BottomLeft:
                setAnchorPoint({0, 0}); setPosition(offset.x, offset.y); break;
            case LabelsContainer::Alignment::BottomCenter:
                setAnchorPoint({0.5f, 0}); setPosition(winSize.width / 2 + offset.x, offset.y); break;
            case LabelsContainer::Alignment::BottomRight:
                setAnchorPoint({1, 0}); setPosition(winSize.width - offset.x, offset.y); break;
        }
    }
}
