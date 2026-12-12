#pragma once
#include <Geode/Geode.hpp>
#include <optional>
#include <modules/gui/color.hpp>
#include <modules/gui/cocos/nodes/FallbackBMFont.hpp>
#include <rift.hpp>
#include <modules/labels/setting.hpp>

namespace reverb::hacks::Labels {

    class LabelsContainer;

    /// @brief Label with RIFT scripting support.
    class SmartLabel : public reverb::ui::cocos::EmojiLabel {
    public:
        static SmartLabel* create(std::string_view text, std::string const& font) {
            auto ret = new SmartLabel();
            if (ret->init(text, font)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        /// @brief Initialize the label with the specified text and font.
        bool init(std::string_view text, std::string const& font);

        /// @brief Set the parent container of the label.
        void setParentContainer(LabelsContainer* container) { m_parentContainer = container; }

        /// @brief Set the height multiplier.
        void setHeightMultiplier(float multiplier) { m_heightMultiplier = multiplier; }

        /// @brief Set the custom position of the label.
        void setCustomPosition(const cocos2d::CCPoint& position) { m_customPosition = position; }

        /// @brief Set the settings associated with the label.
        void setSettings(labels::LabelSettings* settings) { m_settings = settings; }

        /// @brief Get the custom position of the label.
        [[nodiscard]] cocos2d::CCPoint getCustomPosition() const { return m_customPosition; }

        /// @brief Update the label.
        void update();
        bool setImage(std::string const& path, float cornerRadius);

    private:
        /// @brief Shrink the box to the visible glyphs (cheat indicator).
        void tightenToGlyphs();

        /// @brief Find where the visible glyphs start and end inside the label.
        /// @return Lowest and highest point, unscaled, or nullopt without any.
        [[nodiscard]] std::optional<std::pair<float, float>> getGlyphRange() const;

        /// @brief How far the text reaches past its box on the side the labels
        /// line up on, in screen units. Depends on the font's own spacing.
        [[nodiscard]] float getSideOverhang() const;

        /// @brief Line the text up with the cheat indicator.
        void alignToIndicator();

        /// @brief Measure the empty space of the next label on the side that
        /// faces this one.
        /// @return True if it changed.
        bool measureNeighbour();

    public:

    private:
        cocos2d::CCPoint m_customPosition = {0, 0};
        float m_heightMultiplier = 1.0f;
        std::unique_ptr<rift::Script> m_script = nullptr;
        std::string m_error;
        labels::LabelSettings const* m_settings = nullptr;

        // Used to check if the label should call updateLayout on the parent container
        float m_lastHeight = 0.f;
        float m_lastScale = -1.f;
        // Height multiplier bookkeeping (cheat indicator). m_naturalHeight is
        // the label's own unscaled height, m_tightenedHeight what we set.
        float m_naturalHeight = 0.f;
        float m_tightenedHeight = -1.f;
        float m_tightenedScale = 0.f;
        // The label next to the cheat indicator. m_neighbourMargin is the
        // empty space at its edge, the smallest seen so far, so the layout
        // stays still while its text changes.
        SmartLabel* m_neighbour = nullptr;
        float m_neighbourScale = 0.f;
        float m_neighbourMargin = 0.f;
        // Largest overhang seen so far, so the label stays still while its
        // text changes, and the font and scale it belongs to.
        float m_sideOverhang = 0.f;
        float m_sideScale = 0.f;
        BMFontConfiguration const* m_sideFont = nullptr;
        bool m_wasVisible = false;
        LabelsContainer* m_parentContainer = nullptr;
        cocos2d::CCNode* m_imageNode = nullptr;
        cocos2d::CCSprite* m_imageSprite = nullptr;
    };

}
