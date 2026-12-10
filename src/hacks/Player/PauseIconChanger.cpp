#include <utils.hpp>

#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/GJGarageLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/SimplePlayer.hpp>
#include <Geode/modify/CCLayer.hpp>
#include <Geode/modify/CharacterColorPage.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

namespace reverb::hacks::Player {
    namespace {
        PlayerObject* getTargetPlayer(PlayLayer* pl) {
            if (!pl) return nullptr;
            auto* plr = pl->m_player1;
            if (auto* sep = geode::Loader::get()->getLoadedMod("weebify.separate_dual_icons")) {
                if (sep->getSavedValue<bool>("2pselected")) {
                    plr = pl->m_player2;
                }
            }
            return plr;
        }

        void syncPlayerFromGameManager(PlayerObject* plr, GameManager* gm) {
            if (!plr || !gm) return;

            if (plr->m_isShip) {
                if (plr->m_isPlatformer) {
                    int id = gm->getPlayerJetpack();
                    gm->loadIcon(id, static_cast<int>(IconType::Jetpack), -1);
                    plr->updatePlayerJetpackFrame(id);
                } else {
                    int id = gm->getPlayerShip();
                    gm->loadIcon(id, static_cast<int>(IconType::Ship), -1);
                    plr->updatePlayerShipFrame(id);
                }
            } else if (plr->m_isBall) {
                int id = gm->getPlayerBall();
                gm->loadIcon(id, static_cast<int>(IconType::Ball), -1);
                plr->updatePlayerRollFrame(id);
            } else if (plr->m_isBird) {
                int id = gm->getPlayerBird();
                gm->loadIcon(id, static_cast<int>(IconType::Ufo), -1);
                plr->updatePlayerBirdFrame(id);
            } else if (plr->m_isDart) {
                int id = gm->getPlayerDart();
                gm->loadIcon(id, static_cast<int>(IconType::Wave), -1);
                plr->updatePlayerDartFrame(id);
            } else if (plr->m_isRobot) {
                int id = gm->getPlayerRobot();
                gm->loadIcon(id, static_cast<int>(IconType::Robot), -1);
                plr->updatePlayerRobotFrame(id);
            } else if (plr->m_isSpider) {
                int id = gm->getPlayerSpider();
                gm->loadIcon(id, static_cast<int>(IconType::Spider), -1);
                plr->updatePlayerSpiderFrame(id);
            } else if (plr->m_isSwing) {
                int id = gm->getPlayerSwing();
                gm->loadIcon(id, static_cast<int>(IconType::Swing), -1);
                plr->updatePlayerSwingFrame(id);
            } else {
                int id = gm->getPlayerFrame();
                gm->loadIcon(id, static_cast<int>(IconType::Cube), -1);
                plr->updatePlayerFrame(id);
            }

            auto c1 = gm->colorForIdx(gm->getPlayerColor());
            auto c2 = gm->colorForIdx(gm->getPlayerColor2());
            auto glowCol = gm->colorForIdx(gm->getPlayerGlowColor());

            plr->setColor(c1);
            plr->m_playerColor1 = c1;
            plr->setSecondColor(c2);
            plr->m_playerColor2 = c2;
            plr->m_hasGlow = gm->getPlayerGlow();
            plr->setGlowColor(glowCol);
            plr->m_glowColor = glowCol;
            plr->m_playerStreak = gm->getPlayerStreak();
            plr->updatePlayerGlow();
        }

        // Set once the icon kit is used from the pause menu. The level keeps
        // its own copy of the colours it started with and puts them back on
        // every reset, so after an edit we re-apply ours each new attempt.
        bool s_iconsEditedInLevel = false;

        void syncPlayLayerPlayers() {
            auto* pl = PlayLayer::get();
            auto* gm = GameManager::get();
            if (!pl || !gm) return;
            syncPlayerFromGameManager(pl->m_player1, gm);
            if (pl->m_player2) {
                syncPlayerFromGameManager(pl->m_player2, gm);
            }
        }

        // Colours only: icon frames survive a reset, and reloading textures
        // on every respawn would add a hitch to each attempt.
        void reapplyPlayerColors(PlayerObject* plr, GameManager* gm) {
            if (!plr || !gm) return;
            auto c1 = gm->colorForIdx(gm->getPlayerColor());
            auto c2 = gm->colorForIdx(gm->getPlayerColor2());
            auto glowCol = gm->colorForIdx(gm->getPlayerGlowColor());
            plr->m_playerColor1 = c1;
            plr->m_playerColor2 = c2;
            plr->setColor(c1);
            plr->setSecondColor(c2);
            plr->m_hasGlow = gm->getPlayerGlow();
            plr->m_glowColor = glowCol;
            plr->setGlowColor(glowCol);
            plr->updatePlayerGlow();
        }
    }

    class $modify(PauseIconKitHook, PauseLayer) {
        void onOpenGarage(cocos2d::CCObject*) {
            if (auto* scene = GJGarageLayer::scene()) {
                cocos2d::CCDirector::get()->pushScene(
                    cocos2d::CCTransitionFade::create(0.5f, scene)
                );
            }
        }

        void onResume(cocos2d::CCObject* sender) {
            syncPlayLayerPlayers();
            PauseLayer::onResume(sender);
        }

        void customSetup() override {
            PauseLayer::customSetup();

            auto* btnSprite = geode::CircleButtonSprite::create(
                nullptr,
                geode::CircleBaseColor::Green,
                geode::CircleBaseSize::Small
            );
            if (!btnSprite) return;

            // SimplePlayer has {0, 0} contentSize, so add it after CircleButtonSprite is created
            // to avoid division-by-zero scaling to infinity (which turns the screen white).
            auto* gm = GameManager::get();
            if (auto* cube = SimplePlayer::create(gm ? gm->getPlayerFrame() : 1)) {
                if (gm) {
                    cube->setColors(
                        gm->colorForIdx(gm->getPlayerColor()),
                        gm->colorForIdx(gm->getPlayerColor2())
                    );
                    if (gm->getPlayerGlow()) {
                        cube->setGlowOutline(gm->colorForIdx(gm->getPlayerGlowColor()));
                    } else {
                        cube->disableGlowOutline();
                    }
                }
                cube->setScale(0.55f);
                cube->setPosition(btnSprite->getContentSize() / 2.f);
                btnSprite->addChild(cube, 1);
            }

            auto* btn = CCMenuItemSpriteExtra::create(
                btnSprite,
                this,
                menu_selector(PauseIconKitHook::onOpenGarage)
            );
            btn->setID("icon-kit-btn"_spr);

            if (auto* leftMenu = this->getChildByID("left-button-menu")) {
                leftMenu->addChild(btn);
                leftMenu->updateLayout();
            } else if (auto* rightMenu = this->getChildByID("right-button-menu")) {
                rightMenu->addChild(btn);
                rightMenu->updateLayout();
            } else {
                auto* menu = cocos2d::CCMenu::create();
                menu->setID("icon-kit-menu"_spr);
                menu->setPosition({36.f, 60.f});
                menu->addChild(btn);
                this->addChild(menu);
            }
        }
    };

    class $modify(PauseIconKitPlayLayerHook, PlayLayer) {
        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            s_iconsEditedInLevel = false;
            return PlayLayer::init(level, useReplay, dontCreateObjects);
        }

        void resetLevel() override {
            PlayLayer::resetLevel();
            if (!s_iconsEditedInLevel) return;
            auto* gm = GameManager::get();
            reapplyPlayerColors(m_player1, gm);
            if (m_player2) reapplyPlayerColors(m_player2, gm);
        }
    };

    class $modify(PauseIconKitCCLayerHook, cocos2d::CCLayer) {
        void onEnter() override {
            if (auto* pl = geode::cast::typeinfo_cast<PlayLayer*>(this)) {
                if (pl->m_isPaused)
                    return;
            }
            CCLayer::onEnter();
        }
    };

    class $modify(PauseIconKitGarageHook, GJGarageLayer) {
        bool init() override {
            auto pre = GameManager::get()->m_sceneEnum;
            bool ret = GJGarageLayer::init();
            if (PlayLayer::get()) {
                GameManager::get()->m_sceneEnum = pre;
            }
            return ret;
        }

        void onBack(cocos2d::CCObject* sender) {
            if (PlayLayer::get()) {
                s_iconsEditedInLevel = true;
                syncPlayLayerPlayers();
                cocos2d::CCDirector::get()->popSceneWithTransition(
                    0.5f,
                    cocos2d::PopTransition::kPopTransitionFade
                );
                return;
            }
            GJGarageLayer::onBack(sender);
        }

        void onSelect(cocos2d::CCObject* sender) {
            GJGarageLayer::onSelect(sender);
            if (!sender) return;

            int id = sender->getTag();
            auto* pl = PlayLayer::get();
            auto* plr = getTargetPlayer(pl);
            if (!plr) return;

            auto* gm = GameManager::get();
            switch (m_selectedIconType) {
                case IconType::Cube: plr->updatePlayerFrame(id); break;
                case IconType::Ship: plr->updatePlayerShipFrame(id); break;
                case IconType::Ball: plr->updatePlayerRollFrame(id); break;
                case IconType::Ufo: plr->updatePlayerBirdFrame(id); break;
                case IconType::Wave: plr->updatePlayerDartFrame(id); break;
                case IconType::Robot: plr->updatePlayerRobotFrame(id); break;
                case IconType::Spider: plr->updatePlayerSpiderFrame(id); break;
                case IconType::Swing: plr->updatePlayerSwingFrame(id); break;
                case IconType::Jetpack: plr->updatePlayerJetpackFrame(id); break;
                default: break;
            }

            if (gm) {
                if (plr->m_isShip) {
                    if (plr->m_isPlatformer)
                        plr->updatePlayerJetpackFrame(gm->getPlayerJetpack());
                    else
                        plr->updatePlayerShipFrame(gm->getPlayerShip());
                } else if (plr->m_isBall) {
                    plr->updatePlayerRollFrame(gm->getPlayerBall());
                } else if (plr->m_isBird) {
                    plr->updatePlayerBirdFrame(gm->getPlayerBird());
                } else if (plr->m_isDart) {
                    plr->updatePlayerDartFrame(gm->getPlayerDart());
                } else if (plr->m_isRobot) {
                    plr->updatePlayerRobotFrame(gm->getPlayerRobot());
                } else if (plr->m_isSpider) {
                    plr->updatePlayerSpiderFrame(gm->getPlayerSpider());
                } else if (plr->m_isSwing) {
                    plr->updatePlayerSwingFrame(gm->getPlayerSwing());
                } else {
                    plr->updatePlayerFrame(gm->getPlayerFrame());
                }
                plr->m_playerStreak = gm->getPlayerStreak();
            }
            syncPlayLayerPlayers();
        }
    };

    class $modify(PauseIconKitColorHook, CharacterColorPage) {
        void onPlayerColor(cocos2d::CCObject* sender) {
            CharacterColorPage::onPlayerColor(sender);
            if (!sender) return;

            auto* gm = GameManager::get();
            auto* plr = getTargetPlayer(PlayLayer::get());
            if (!gm || !plr) return;
            s_iconsEditedInLevel = true;

            auto col = gm->colorForIdx(sender->getTag());
            if (m_colorMode == 0) {
                plr->setColor(col);
                plr->m_playerColor1 = col;
            } else if (m_colorMode == 1) {
                plr->setSecondColor(col);
                plr->m_playerColor2 = col;
            } else if (m_colorMode == 2) {
                plr->setGlowColor(col);
                plr->m_glowColor = col;
                plr->updatePlayerGlow();
            }
        }

        void toggleGlow(cocos2d::CCObject* sender) {
            CharacterColorPage::toggleGlow(sender);
            auto* plr = getTargetPlayer(PlayLayer::get());
            if (!plr || !sender) return;

            plr->m_hasGlow = static_cast<CCMenuItemToggler*>(sender)->isToggled();
            plr->updatePlayerGlow();
        }
    };
}
