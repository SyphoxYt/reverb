#include "Kit.hpp"
#include "Custom.hpp"

#include <modules/config/config.hpp>
#include <utils.hpp>

#include <Geode/binding/GJRobotSprite.hpp>
#include <Geode/binding/GJSpiderSprite.hpp>
#include <Geode/binding/HardStreak.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

namespace reverb::iconkit {
    namespace {
        constexpr cocos2d::ccColor3B WHITE{255, 255, 255};

        // An icon GD builds sprites for, and the custom one drawn over it.
        struct Built {
            int id = 1;
            IconInfo* custom = nullptr;
            bool operator==(Built const&) const = default;
        };

        // What each player is wearing, so a frame where nothing changed does
        // no work.
        struct Worn {
            PlayerObject* player = nullptr;
            int mode = -1;
            Resolved look;
            bool valid = false;
            // GD builds these two once, with the player. Portals only show
            // them, so another icon has to be built when it is first needed.
            Built robot, spider;
            // Custom trail and ship fire the streaks were built with.
            IconInfo* trail = nullptr;
            IconInfo* fire = nullptr;
        };
        // What GD builds a new player with.
        Built s_gameRobot, s_gameSpider;
        IconInfo* s_gameTrail = nullptr;
        IconInfo* s_gameFire = nullptr;
        std::array<Worn, 2> s_worn;

        int modeOf(PlayerObject* player) {
            if (player->m_isShip) return player->m_isPlatformer ? 2 : 1;
            if (player->m_isBall) return 3;
            if (player->m_isBird) return 4;
            if (player->m_isDart) return 5;
            if (player->m_isRobot) return 6;
            if (player->m_isSpider) return 7;
            if (player->m_isSwing) return 8;
            return 0;
        }

        int indexOf(PlayerObject* player) {
            auto* layer = utils::get<PlayLayer>();
            if (!layer || !player) return -1;
            if (layer->m_player1 == player) return 0;
            if (layer->m_player2 == player) return 1;
            return -1;
        }

        // With GD's "Default Mini Icon" a small cube is GD's own, not ours.
        bool hasDefaultMini(PlayerObject* player) {
            return player->m_defaultMiniIcon && player->m_vehicleSize != 1.f;
        }

        // GD asks for "the icon the user picked" when a portal changes the
        // gamemode. Answer with ours. Any other id, such as the default mini
        // cube, is a deliberate choice by the game and passes through.
        template <class F>
        void replaceIcon(PlayerObject* player, int mode, int id, F&& set) {
            auto const& kit = Kit::get();
            int const index = indexOf(player);
            if (index < 0 || !kit.active()) return set(id);
            int const wanted = kit.icon(index, mode);
            bool const ours = id == wanted || id == gameIcon(mode);
            custom::Override const look(ours ? kit.custom(index, mode) : nullptr, MODE_TYPES[mode], index);
            set(ours ? wanted : id);
        }

        Worn& wornBy(PlayerObject* player, int index) {
            auto& worn = s_worn[index];
            if (worn.player != player) {
                worn = {};
                worn.player = player;
                worn.robot = s_gameRobot;
                worn.spider = s_gameSpider;
                worn.trail = s_gameTrail;
                worn.fire = s_gameFire;
            }
            return worn;
        }

        void wearIcon(PlayerObject* player, int index, int mode) {
            auto const& kit = Kit::get();
            auto& worn = wornBy(player, index);
            int const id = kit.icon(index, mode);
            Built const built{id, mode == 6 || mode == 7 ? kit.custom(index, mode) : nullptr};

            // Vehicles carry the cube, so it has to be updated as well.
            bool const showsCube = mode <= 2 || mode == 4;
            if (showsCube && !hasDefaultMini(player)) player->updatePlayerFrame(kit.icon(index, 0));

            switch (mode) {
                case 1: player->updatePlayerShipFrame(id); break;
                case 2: player->updatePlayerJetpackFrame(id); break;
                case 3: player->updatePlayerRollFrame(id); break;
                case 4: player->updatePlayerBirdFrame(id); break;
                case 5: player->updatePlayerDartFrame(id); break;
                case 6:
                    if (worn.robot != built) player->updatePlayerRobotFrame(id);
                    worn.robot = built;
                    break;
                case 7:
                    if (worn.spider != built) player->updatePlayerSpiderFrame(id);
                    worn.spider = built;
                    break;
                case 8: player->updatePlayerSwingFrame(id); break;
                default: break;
            }
        }

        // Trails and ship fire are built once when the player is created. To
        // change them, drop the old ones and let GD build them again.
        void wearStreaks(PlayerObject* player, int index) {
            auto const& kit = Kit::get();
            auto* gm = GameManager::get();
            int const trail = std::clamp(kit.trail(index), 1, 7);
            int const fire = std::clamp(kit.shipFire(index), 1, 6);
            auto& worn = wornBy(player, index);
            auto* customTrail = custom::active(IconType::Special, index == 1);
            auto* customFire = custom::active(IconType::ShipFire, index == 1);
            if (player->m_playerStreak == trail && static_cast<int>(player->m_shipStreakType) == fire &&
                worn.trail == customTrail && worn.fire == customFire) return;
            if (!player->m_parentLayer || !player->m_regularTrail) return;
            worn.trail = customTrail;
            worn.fire = customFire;

            bool const wasShowing = player->m_fadeOutStreak;
            player->m_regularTrail->removeFromParentAndCleanup(true);
            player->m_regularTrail = nullptr;
            if (player->m_shipStreak) {
                player->m_shipStreak->removeFromParentAndCleanup(true);
                player->m_shipStreak = nullptr;
            }
            player->m_disableStreakTint = false;
            player->m_alwaysShowStreak = false;

            // setupStreak reads the choice from GameManager and also makes a
            // new wave trail. Keep the one that is already drawn.
            int const savedTrail = gm->getPlayerStreak();
            int const savedFire = gm->getPlayerShipFire();
            auto* wave = player->m_waveTrail;
            player->m_fadeOutStreak = false;
            gm->setPlayerStreak(trail);
            gm->setPlayerShipStreak(fire);
            player->setupStreak();
            gm->setPlayerStreak(savedTrail);
            gm->setPlayerShipStreak(savedFire);
            if (wave && player->m_waveTrail != wave) {
                player->m_waveTrail->removeFromParentAndCleanup(true);
                player->m_waveTrail = wave;
            }

            player->m_regularTrail->setPosition(player->getPosition());
            if (player->m_shipStreak) player->m_shipStreak->setPosition(player->getPosition());
            if (wasShowing) {
                player->m_fadeOutStreak = true;
                player->m_regularTrail->resumeStroke();
            }
        }

        void wearExtra(PlayerObject* player, cocos2d::ccColor3B color) {
            for (auto* sprite : {player->m_iconSpriteWhitener, player->m_vehicleSpriteWhitener})
                if (sprite) sprite->setColor(color);
            for (GJRobotSprite* robot : {player->m_robotSprite, static_cast<GJRobotSprite*>(player->m_spiderSprite)})
                if (robot && robot->m_extraSprite) robot->m_extraSprite->setColor(color);
        }

        void wearColors(PlayerObject* player, Worn const& worn) {
            auto const& look = worn.look;
            player->m_playerColor1 = look.col1;
            player->m_playerColor2 = look.col2;
            player->setColor(look.col1);
            player->setSecondColor(look.col2);

            // The Custom Glow hack has its own colours and runs every frame.
            if (!config::get<bool>("player.customglow", false)) {
                player->m_hasGlow = look.glow;
                player->m_hasCustomGlowColor = look.glow;
                player->m_glowColor = look.glowColor;
            }
            player->updateGlowColor();
            player->updatePlayerGlow();
        }

        void wear(PlayerObject* player, int index, bool force) {
            if (!player) return;
            auto const& kit = Kit::get();
            auto& worn = wornBy(player, index);
            int const mode = modeOf(player);
            auto const look = kit.resolve(index, mode, now());

            if (worn.mode != mode && (mode == 6 || mode == 7)) wearIcon(player, index, mode);
            bool const fresh = force || !worn.valid || worn.mode != mode;
            bool const hadExtra = worn.valid && worn.look.hasExtra;
            bool const hadWave = worn.valid && worn.look.hasWave;
            bool const hadGradient = worn.valid && (worn.look.gradient1.on || worn.look.gradient2.on);
            bool const changed = fresh || !(worn.look == look);
            if (changed) {
                worn.mode = mode;
                worn.look = look;
                worn.valid = true;
                wearColors(player, worn);
                if (look.hasExtra) wearExtra(player, look.extra);
                else if (hadExtra) wearExtra(player, WHITE);
            }

            // GD puts the drawn icon back whenever it changes one.
            bool const vehicle = mode == 1 || mode == 2 || mode == 4;
            bool const defaultCube = (vehicle || mode == 0) && hasDefaultMini(player);
            if (!defaultCube && (vehicle ? look.recolorCube : look.recolor))
                unpaint(player->m_iconSprite, player->m_iconSpriteSecondary, player->m_iconSpriteWhitener, index, vehicle ? 0 : mode, false);
            if (vehicle && look.recolor)
                unpaint(player->m_vehicleSprite, player->m_vehicleSpriteSecondary, player->m_vehicleSpriteWhitener, index, mode, false);

            paintIcon(player, look);

            // GD tints these while the level runs, so ours go on every frame.
            if (player->m_waveTrail) {
                if (look.hasWave) player->m_waveTrail->setColor(look.wave);
                else if (look.gradient1.on || look.gradient2.on || hadWave || hadGradient)
                    player->m_waveTrail->setColor(plainWaveColor(player));
            }
            if (look.hasTrail && player->m_regularTrail) player->m_regularTrail->setColor(look.trail);
        }

        bool s_wasActive = false;

        void wearProgressBar(PlayLayer* layer, bool active) {
            // The fill uses player 1's main colour. With an animated colour it
            // would stay on whichever one the level started with.
            if (!layer->m_progressFill || !active) return;
            auto const color = s_worn[0].look.col1;
            auto const shown = layer->m_progressFill->getColor();
            if (shown.r != color.r || shown.g != color.g || shown.b != color.b) layer->m_progressFill->setColor(color);
        }

        void dress(PlayLayer* layer, bool force, bool icons) {
            bool const active = Kit::get().active();
            // One last pass after switching off puts GD's own look back.
            if (!active && !s_wasActive) return;
            if (active != s_wasActive) force = icons = true;
            s_wasActive = active;

            int index = 0;
            for (auto* player : {layer->m_player1, layer->m_player2}) {
                if (player && !player->m_isDead) {
                    if (icons) {
                        wearIcon(player, index, modeOf(player));
                        wearStreaks(player, index);
                    }
                    wear(player, index, force);
                }
                ++index;
            }
            wearProgressBar(layer, active);
        }
    }

    void applyToLevel() {
        auto* layer = utils::get<PlayLayer>();
        if (!layer) return;
        auto* gm = GameManager::get();
        for (auto* player : {layer->m_player1, layer->m_player2}) {
            if (!player) continue;
            player->m_defaultMiniIcon = gm->getGameVariable(GameVar::DefaultMiniIcon);
            player->m_switchDashFireColor = gm->getGameVariable(GameVar::SwitchDashFireCol);
            player->m_switchWaveTrailColor = gm->getGameVariable(GameVar::SwitchWaveTrailCol);
        }
        dress(layer, true, true);
    }

    std::optional<cocos2d::ccColor3B> waveTrailColor(cocos2d::CCNode* trail) {
        if (!Kit::get().active()) return std::nullopt;
        for (auto const& worn : s_worn)
            if (worn.valid && worn.look.hasWave && worn.player->m_waveTrail == trail) return worn.look.wave;
        return std::nullopt;
    }

    cocos2d::ccColor3B plainWaveColor(PlayerObject* player) {
        bool const second = player->m_switchWaveTrailColor;
        if (Kit::get().active())
            for (auto const& worn : s_worn)
                if (worn.valid && worn.player == player) return second ? worn.look.trail2 : worn.look.trail1;
        return second ? player->m_playerColor2 : player->getColor();
    }

    class $modify(IconKitWaveTrailHook, HardStreak) {
        void updateStroke(float dt) {
            HardStreak::updateStroke(dt);
            if (!m_drawStreak || !waveTrailColor(this)) return;
            for (auto const& worn : s_worn) {
                if (!worn.valid || worn.player->m_waveTrail != this) continue;
                // About what shows behind the player at normal zoom.
                paintTrail(this, m_currentPoint.x - this->getPositionX(), 200.f, worn.look.gradientWave, this->getColor(), this->getOpacity());
            }
        }
    };

    class $modify(IconKitPlayLayerHook, PlayLayer) {
        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            s_worn = {};
            s_wasActive = false;
            s_gameRobot = {gameIcon(6), custom::active(IconType::Robot)};
            s_gameSpider = {gameIcon(7), custom::active(IconType::Spider)};
            s_gameTrail = custom::active(IconType::Special);
            s_gameFire = custom::active(IconType::ShipFire);
            Kit::get().pullFromGame();
            return PlayLayer::init(level, useReplay, dontCreateObjects);
        }

        void resetLevel() override {
            PlayLayer::resetLevel();
            // GD puts the colours the level started with back on every attempt.
            // Icons stay on through a reset, so only touch them the first time
            // or when the randomiser picked new ones.
            dress(this, true, !s_worn[0].valid || Kit::get().randomisesIcons());
        }

        void postUpdate(float dt) override {
            PlayLayer::postUpdate(dt);
            dress(this, false, false);
        }

        void onQuit() {
            s_worn = {};
            PlayLayer::onQuit();
        }
    };

    class $modify(IconKitPauseLayerHook, PauseLayer) {
        // The level goes away without onQuit when the editor opens from here.
        void goEdit() {
            s_worn = {};
            PauseLayer::goEdit();
        }
    };

    class $modify(IconKitPlayerHook, PlayerObject) {
        static void onModify(auto& self) {
            // Around More Icons, so it already sees our icon as the active one.
            for (auto const* name : {
                "updatePlayerFrame", "updatePlayerShipFrame", "updatePlayerJetpackFrame", "updatePlayerRollFrame",
                "updatePlayerBirdFrame", "updatePlayerDartFrame", "createRobot", "createSpider", "updatePlayerSwingFrame",
                "toggleRobotMode", "toggleSpiderMode"
            }) (void)self.setHookPriorityBeforePre(fmt::format("PlayerObject::{}", name), "hiimjustin000.more_icons");
        }

        void updatePlayerFrame(int id) {
            replaceIcon(this, 0, id, [this](int icon) { PlayerObject::updatePlayerFrame(icon); });
        }
        void updatePlayerShipFrame(int id) {
            replaceIcon(this, 1, id, [this](int icon) { PlayerObject::updatePlayerShipFrame(icon); });
        }
        void updatePlayerJetpackFrame(int id) {
            replaceIcon(this, 2, id, [this](int icon) { PlayerObject::updatePlayerJetpackFrame(icon); });
        }
        void updatePlayerRollFrame(int id) {
            replaceIcon(this, 3, id, [this](int icon) { PlayerObject::updatePlayerRollFrame(icon); });
        }
        void updatePlayerBirdFrame(int id) {
            replaceIcon(this, 4, id, [this](int icon) { PlayerObject::updatePlayerBirdFrame(icon); });
        }
        void updatePlayerDartFrame(int id) {
            replaceIcon(this, 5, id, [this](int icon) { PlayerObject::updatePlayerDartFrame(icon); });
        }
        void createRobot(int id) {
            replaceIcon(this, 6, id, [this](int icon) { PlayerObject::createRobot(icon); });
        }
        void createSpider(int id) {
            replaceIcon(this, 7, id, [this](int icon) { PlayerObject::createSpider(icon); });
        }
        void updatePlayerSwingFrame(int id) {
            replaceIcon(this, 8, id, [this](int icon) { PlayerObject::updatePlayerSwingFrame(icon); });
        }

        // Portals only show the robot and the spider, so build ours first.
        void toggleRobotMode(bool enable, bool noEffects) {
            enter(6, enable, [&] { PlayerObject::toggleRobotMode(enable, noEffects); });
        }
        void toggleSpiderMode(bool enable, bool noEffects) {
            enter(7, enable, [&] { PlayerObject::toggleSpiderMode(enable, noEffects); });
        }

        template <class F>
        void enter(int mode, bool enable, F&& toggle) {
            int const index = indexOf(this);
            auto const& kit = Kit::get();
            if (!enable || index < 0 || !kit.active()) return toggle();
            wearIcon(this, index, mode);
            custom::Override const look(kit.custom(index, mode), MODE_TYPES[mode], index);
            toggle();
        }
    };
}
