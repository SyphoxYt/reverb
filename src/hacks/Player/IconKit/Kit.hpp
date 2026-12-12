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

    enum class Effect { Solid, RGB, Pastel, Custom, Fade2, Fade3 };
    constexpr int EFFECTS = 6;

    struct ColorChoice {
        Effect effect = Effect::Solid;
        int index = 0;                                  // Solid: GD colour index
        std::array<cocos2d::ccColor3B, 3> colors = {{  // Custom uses the first
            {0, 200, 255}, {255, 90, 200}, {125, 0, 255}
        }};
        float speed = 1.f;
        bool inverted = false;

        [[nodiscard]] cocos2d::ccColor3B at(double seconds) const;
        [[nodiscard]] bool moves() const { return effect != Effect::Solid && effect != Effect::Custom; }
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
        bool glow = false, hasExtra = false, hasWave = false, hasTrail = false;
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

    // Apply.cpp
    // Puts the current look on the players of the running level right away.
    void applyToLevel();
    // The editor's colour for this wave trail, if it has one.
    std::optional<cocos2d::ccColor3B> waveTrailColor(cocos2d::CCNode* trail);

    // Popup.cpp
    void openEditor();
}
