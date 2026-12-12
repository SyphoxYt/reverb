#pragma once

#include <Geode/Geode.hpp>

class IconInfo;

// Custom icons. They are loaded by the More Icons mod, which is what people
// already use for them. Without it everything here says "none".

namespace reverb::iconkit::custom {
    [[nodiscard]] bool available();
    // Opens More Icons' page in the mod list, where it can be installed.
    void openModPage();
    void openFolder(IconType type);

    [[nodiscard]] std::vector<IconInfo*> list(IconType type);
    [[nodiscard]] IconInfo* find(std::string const& name, IconType type);
    [[nodiscard]] std::string nameOf(IconInfo* icon);

    // The one More Icons itself shows, in the garage and on player 1.
    [[nodiscard]] IconInfo* active(IconType type, bool second = false);
    void setActive(IconInfo* icon, IconType type);

    void wear(SimplePlayer* player, IconInfo* icon);
    // The picture for a trail, ship fire or death effect.
    cocos2d::CCSprite* picture(IconInfo* icon);

    // More Icons puts its active icon on a player whenever the game changes
    // the player's icon. While one of these lives, that is `icon` instead,
    // where nullptr stands for the game's own.
    class Override {
    public:
        Override(IconInfo* icon, IconType type, int player);
        ~Override();
        Override(Override const&) = delete;
        Override& operator=(Override const&) = delete;

    private:
        IconType m_type;
        bool m_second = false;
        bool m_changed = false;
        IconInfo* m_previous = nullptr;
    };
}
