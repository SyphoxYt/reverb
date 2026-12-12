#pragma once

#include <Geode/Geode.hpp>

#include <array>
#include <string>

// The player's look: icons, colours, trails and effects for both players.
//
// Kit.cpp    stores it and works out the colours (RGB, pastel, fades).
// Custom.cpp finds custom icons, through the More Icons mod.
// Apply.cpp  puts it on the players while a level runs.
// Popup.cpp  is the editor opened from the pause screen.

class IconInfo;

namespace reverb::iconkit {
    constexpr int MODES = 9;
    // Same order as the buttons in the editor.
    constexpr std::array<IconType, MODES> MODE_TYPES = {
        IconType::Cube, IconType::Ship, IconType::Jetpack, IconType::Ball, IconType::Ufo,
        IconType::Wave, IconType::Robot, IconType::Spider, IconType::Swing
    };
    constexpr int SHIP_MODE = 1;
    constexpr int WAVE_MODE = 5;

    enum class Effect { Solid, RGB, Pastel, Custom, Fade2, Fade3, Gradient };
    constexpr int EFFECTS = 7;

    // Two colours over the height of the icon, or along the wave trail.
    struct Gradient {
        bool on = false;
        cocos2d::ccColor3B top{}, bottom{};
        bool operator==(Gradient const&) const = default;
    };

    struct ColorChoice {
        Effect effect = Effect::Solid;
        int index = 0;                                  // Solid: GD colour index
        std::array<cocos2d::ccColor3B, 3> colors = {{  // Custom uses the first, Gradient the first two
            {0, 200, 255}, {255, 90, 200}, {125, 0, 255}
        }};
        float speed = 1.f;
        bool inverted = false;

        [[nodiscard]] cocos2d::ccColor3B at(double seconds) const;
        // Things that can only have one colour use the main one, from at().
        [[nodiscard]] Gradient gradient() const {
            return {effect == Effect::Gradient, colors[inverted ? 1 : 0], colors[inverted ? 0 : 1]};
        }
        [[nodiscard]] bool moves() const {
            return effect != Effect::Solid && effect != Effect::Custom && effect != Effect::Gradient;
        }
    };

    enum class Part { Col1, Col2, Glow, Extra, Wave, Trail };
    constexpr int PARTS = 6;

    struct PlayerLook {
        std::array<int, MODES> icons{};
        // Name of a custom icon worn instead, or empty.
        std::array<std::string, MODES> custom{};
        std::array<std::array<ColorChoice, PARTS>, MODES> colors{};
        // Extra, Wave and Trail only apply when switched on; otherwise GD
        // picks the colour as usual.
        std::array<std::array<bool, PARTS>, MODES> overrides{};
        // Col 1 and Col 2 also colour an icon that is a finished picture.
        std::array<bool, MODES> recolor{};
        bool glow = false;
        int trail = 1;
        int shipFire = 1;
    };

    // Everything needed to draw one player at one moment.
    struct Resolved {
        int icon = 1;
        // Goes up when any icon changed, custom ones included.
        unsigned icons = 0;
        cocos2d::ccColor3B col1{}, col2{}, glowColor{}, extra{255, 255, 255}, wave{}, trail{};
        Gradient gradient1, gradient2, gradientGlow, gradientExtra, gradientWave;
        // What the wave trail takes from the icon without a colour of its own.
        // A gradient stays on the icon: the trail keeps the last plain colour.
        cocos2d::ccColor3B trail1{}, trail2{};
        bool glow = false, hasExtra = false, hasWave = false, hasTrail = false;
        // For this gamemode's icon, and for the cube that a vehicle carries.
        bool recolor = false, recolorCube = false;
        bool operator==(Resolved const&) const = default;
    };

    class Kit {
    public:
        static Kit& get();

        std::array<PlayerLook, 2> players;
        // Player 2 copies player 1 with the two main colours swapped, which is
        // what GD does on its own.
        bool linked = true;
        // One set of colours for every gamemode.
        bool sharedColors = true;
        // Nothing is touched in a level until the kit has been used once.
        bool configured = false;

        // Picks up changes made in GD's own icon kit.
        void pullFromGame();
        void save();

        [[nodiscard]] bool active() const;
        [[nodiscard]] Resolved resolve(int player, int mode, double seconds, bool saved = false) const;
        // `saved` ignores the randomiser, for the editor.
        [[nodiscard]] int icon(int player, int mode, bool saved = false) const;
        // The custom icon worn instead of icon(), or nullptr.
        [[nodiscard]] IconInfo* custom(int player, int mode, bool saved = false) const;
        [[nodiscard]] int trail(int player) const;
        [[nodiscard]] int shipFire(int player) const;

        void setIcon(int player, int mode, int id);
        void setCustom(int player, int mode, std::string name);
        void setTrail(int player, int id);
        void setShipFire(int player, int id);
        void setGlow(int player, bool enabled);
        void setColor(int player, int mode, Part part, ColorChoice const& choice);
        void setOverride(int player, int mode, Part part, bool enabled);
        void setRecolor(int player, int mode, bool enabled);
        // The choice behind a swatch, following the link and shared options.
        [[nodiscard]] ColorChoice const& color(int player, int mode, Part part) const;
        [[nodiscard]] bool overridden(int player, int mode, Part part) const;

        void setLinked(bool value);
        void setSharedColors(bool value, int fromMode);
        void swapPlayers();

        // Randomiser: a look for one attempt. The saved look stays as it is.
        void randomise(bool icons, bool colors);
        void clearRandom();
        [[nodiscard]] bool randomisesIcons() const { return m_random.icons; }

    private:
        Kit();
        void pushToGame();

        unsigned m_icons = 0;

        std::array<int, 3> m_gameColors{-1, -1, -1};
        struct Random {
            bool icons = false, colors = false;
            std::array<std::array<int, MODES>, 2> icon{};
            std::array<std::array<int, 3>, 2> color{};
        } m_random;
    };

    double now();
    int gameIcon(int mode);

    // Gradient.cpp
    // Colours one sprite by height: `height` units around the middle of `root`.
    void paintGradient(cocos2d::CCSprite* sprite, cocos2d::CCNode* root, float height, Gradient const& gradient, float shade = 1.f);
    // All colours of an icon that are a gradient. Setting a sprite's colour removes the
    // gradient, so this runs after that, on every frame.
    void paintIcon(SimplePlayer* icon, Resolved const& look);
    void paintIcon(PlayerObject* player, Resolved const& look);
    // From the main colour at headX to the accent `length` units away. Only
    // touches what was drawn in `flat`, not the white middle of the trail.
    void paintTrail(cocos2d::CCDrawNode* node, float headX, float length, Gradient const& gradient, cocos2d::ccColor3B flat, GLubyte opacity);

    // Painted.cpp
    // Whether the icon on these sprites is a picture GD can't colour.
    bool isPainted(cocos2d::CCSprite* first, cocos2d::CCSprite* extra, int player, int mode, bool saved);
    // Makes it one that takes Col 1 and Col 2. Setting the icon again undoes it.
    void unpaint(cocos2d::CCSprite* first, cocos2d::CCSprite* second, cocos2d::CCSprite* extra, int player, int mode, bool saved);

    // Apply.cpp
    // Puts the current look on the players of the running level right away.
    void applyToLevel();
    // The editor's colour for this wave trail, if it has one.
    std::optional<cocos2d::ccColor3B> waveTrailColor(cocos2d::CCNode* trail);
    // The colour the trail gets from the icon otherwise.
    cocos2d::ccColor3B plainWaveColor(PlayerObject* player);

    // Popup.cpp
    void openEditor();
}
