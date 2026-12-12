#pragma once

#include "Kit.hpp"

#include <Geode/binding/SimplePlayer.hpp>

// Building blocks for the icon kit editor.

namespace reverb::iconkit {
    // A swatch in the palette: GD's colour index and its place in the grid.
    struct Swatch { int index; int column; int row; };
    std::vector<Swatch> const& paletteSwatches();

    char const* effectName(Effect effect);

    // A translated label, scaled down to fit.
    cocos2d::CCNode* makeLabel(char const* key, float maxWidth, float height, char const* font = "bigFont.fnt");
    enum class Style { Green, Cyan, Gray, Blue };
    CCMenuItemSpriteExtra* textButton(char const* key, cocos2d::CCSize size, Style style, geode::Function<void()> callback, bool oneLine = false);
    // Gives a text button another colour without making a new one.
    void restyle(CCMenuItemSpriteExtra* button, Style style);
    CCMenuItemSpriteExtra* roundButton(cocos2d::CCNode* icon, bool on, float size, geode::Function<void()> callback);
    // Where an icon's real picture is around its middle. GD's icons are all 30
    // units wide on paper, but the drawings are bigger, smaller or off centre.
    cocos2d::CCRect iconBounds(SimplePlayer* icon, IconType type);
    // Scales an icon to fit `box`, at most `limit`, and centres it on `at`.
    void placeIcon(SimplePlayer* icon, IconType type, cocos2d::CCPoint at, cocos2d::CCSize box, float limit);
    // A trail that fades to the left, starting at x.
    void drawTail(cocos2d::CCDrawNode* node, float x, float length, float width, cocos2d::ccColor3B color, float opacity);
    // Grows a node to the size it has now, with a little bounce.
    void popIn(cocos2d::CCNode* node, float delay);
    cocos2d::CCMenu* addMenu(cocos2d::CCNode* parent, int z = 2);
    void addTo(cocos2d::CCMenu* menu, cocos2d::CCNode* item, float x, float y);
    void addPanel(cocos2d::CCNode* parent, cocos2d::CCRect rect);
    void addCheckbox(cocos2d::CCNode* parent, char const* key, cocos2d::CCPoint at, bool value, geode::Function<void(bool)> callback);

    // Speed, direction and colours of one effect.
    void openEffectSettings(
        ColorChoice const& choice,
        geode::Function<void(ColorChoice const&)> changed,
        geode::Function<void()> closed
    );

    // A live icon: follows the kit, including moving colours.
    class Preview : public cocos2d::CCNode {
    public:
        enum class Style {
            Still,  // Only the icon
            Moving, // Runs, rolls, jumps or flies, standing on y = -15
            Trail   // Moving, with its trail
        };
        static Preview* create(int player, int mode, Style style);
        void update(float dt) override;
        // Turns around, and shows the other player's icon on its back.
        void turnTo(int player, float scale, float delay);
        // Whether the icon is a picture that Col 1 and Col 2 don't reach by
        // themselves.
        [[nodiscard]] bool painted() const { return m_painted; }

    private:
        void wear(Resolved const& look);
        void move(Resolved const& look);

        cocos2d::CCNode* m_body = nullptr;
        SimplePlayer* m_icon = nullptr;
        cocos2d::CCDrawNode* m_trail = nullptr;
        Resolved m_look;
        std::string m_worn;
        bool m_painted = false;
        double m_popped = 0.0;
        int m_player = 0;
        int m_mode = 0;
        Style m_style = Style::Still;
    };

    // A colour square that shows an effect as it moves.
    class LiveSwatch : public cocos2d::CCSprite {
    public:
        static LiveSwatch* create(ColorChoice const& choice, float size);
        void choose(ColorChoice const& choice);
        void update(float dt) override;

    private:
        ColorChoice m_choice;
    };
}
