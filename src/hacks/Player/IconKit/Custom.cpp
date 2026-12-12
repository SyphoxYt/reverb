#include "Custom.hpp"

#include <Geode/loader/Dispatch.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/utils/file.hpp>

// Calls go through Geode events, so Reverb also runs without More Icons.
#define MORE_ICONS_EVENTS
#include <more_icons/MoreIcons.hpp>

namespace reverb::iconkit::custom {
    namespace {
        constexpr auto MOD_ID = "hiimjustin000.more_icons";
        // Only used to make More Icons load a death effect's frames.
        constexpr int DEATH_REQUEST = 0x52564b;
    }

    bool available() {
        static bool const s_loaded = geode::Loader::get()->isModLoaded(MOD_ID);
        return s_loaded;
    }

    void openModPage() { (void)geode::openInfoPopup(std::string(MOD_ID)); }

    void openFolder(IconType type) {
        auto* mod = geode::Loader::get()->getInstalledMod(MOD_ID);
        if (!mod) return;
        auto const path = mod->getConfigDir() / std::string(more_icons::saveKey(type));
        (void)geode::utils::file::createDirectoryAll(path);
        geode::utils::file::openFolder(path);
    }

    std::vector<IconInfo*> list(IconType type) {
        std::vector<IconInfo*> out;
        if (!available()) return out;
        if (auto* icons = more_icons::getIcons(type))
            for (auto& icon : *icons) out.push_back(&icon);
        return out;
    }

    IconInfo* find(std::string const& name, IconType type) {
        return name.empty() || !available() ? nullptr : more_icons::getIcon(name, type);
    }

    std::string nameOf(IconInfo* icon) { return icon ? icon->getName() : std::string(); }

    IconInfo* active(IconType type, bool second) {
        return available() ? more_icons::activeIcon(type, second) : nullptr;
    }

    void setActive(IconInfo* icon, IconType type) {
        if (!available()) return;
        if (icon && type == IconType::DeathEffect) {
            // More Icons loads the frames when a level starts. This one is
            // picked in the middle of a level and has to be ready right away.
            more_icons::unloadIcon(icon, DEATH_REQUEST);
            more_icons::loadIcon(icon, DEATH_REQUEST);
            // A broken pack can have none, and the game would crash on death.
            if (icon->getFrameNames().empty()) return;
        }
        if (active(type) != icon) more_icons::setIcon(icon, type);
    }

    void wear(SimplePlayer* player, IconInfo* icon) {
        if (icon && available()) more_icons::updateSimplePlayer(player, icon);
    }

    cocos2d::CCSprite* picture(IconInfo* icon) {
        for (auto const& path : {icon->getIconString(), icon->getTextureString()}) {
            if (path.empty()) continue;
            auto* sprite = cocos2d::CCSprite::create(path.c_str());
            if (sprite && !sprite->isUsingFallback()) return sprite;
        }
        return cocos2d::CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png");
    }

    Override::Override(IconInfo* icon, IconType type, int player) : m_type(type) {
        if (!available()) return;
        // Player 2 only has an icon of its own there with this mod.
        static bool const s_separate = geode::Loader::get()->isModLoaded("weebify.separate_dual_icons");
        m_second = player == 1 && s_separate;
        m_previous = more_icons::activeIcon(type, m_second);
        if (m_previous == icon) return;
        m_changed = true;
        more_icons::setIcon(icon, type, m_second);
    }

    Override::~Override() {
        if (m_changed) more_icons::setIcon(m_previous, m_type, m_second);
    }
}
