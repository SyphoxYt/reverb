#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <random>

namespace reverb::hacks::Player {
    class $hack(IconRandomiser) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.player");
            tab->addToggle("player.iconrandomiser")
               ->handleKeybinds()
               ->setDescription()
               ->addOptions([](reverb::ui::MenuTab* options) {
                   options->addToggle("player.iconrandomiser.colors");
               });
        }

        [[nodiscard]] const char* getId() const override { return "Icon Randomiser"; }
    };

    REGISTER_HACK(IconRandomiser)

    class $modify(IconRandomiserPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.iconrandomiser")

        void resetLevel() override {
            auto* gm = GameManager::get();
            if (gm) {
                static std::mt19937 rng{std::random_device{}()};
                auto randIcon = [&](IconType type) {
                    int maxId = std::max(1, gm->countForType(type));
                    return std::uniform_int_distribution<int>(1, maxId)(rng);
                };

                gm->setPlayerFrame(randIcon(IconType::Cube));
                gm->setPlayerShip(randIcon(IconType::Ship));
                gm->setPlayerBall(randIcon(IconType::Ball));
                gm->setPlayerBird(randIcon(IconType::Ufo));
                gm->setPlayerDart(randIcon(IconType::Wave));
                gm->setPlayerRobot(randIcon(IconType::Robot));
                gm->setPlayerSpider(randIcon(IconType::Spider));
                gm->setPlayerSwing(randIcon(IconType::Swing));
                gm->setPlayerJetpack(randIcon(IconType::Jetpack));

                if (config::get<bool>("player.iconrandomiser.colors", false)) {
                    std::uniform_int_distribution<int> cdist(0, 106);
                    gm->setPlayerColor(cdist(rng));
                    gm->setPlayerColor2(cdist(rng));
                    gm->setPlayerColor3(cdist(rng));
                }

                auto apply = [&](PlayerObject* plr) {
                    if (!plr) return;
                    auto c1 = gm->colorForIdx(gm->getPlayerColor());
                    auto c2 = gm->colorForIdx(gm->getPlayerColor2());
                    plr->setColor(c1);
                    plr->setSecondColor(c2);
                    plr->updatePlayerFrame(gm->getPlayerFrame());
                    if (plr->m_isShip) plr->updatePlayerShipFrame(gm->getPlayerShip());
                    else if (plr->m_isBall) plr->updatePlayerRollFrame(gm->getPlayerBall());
                    else if (plr->m_isBird) plr->updatePlayerBirdFrame(gm->getPlayerBird());
                    else if (plr->m_isDart) plr->updatePlayerDartFrame(gm->getPlayerDart());
                    else if (plr->m_isRobot) plr->updatePlayerRobotFrame(gm->getPlayerRobot());
                    else if (plr->m_isSpider) plr->updatePlayerSpiderFrame(gm->getPlayerSpider());
                    else if (plr->m_isSwing) plr->updatePlayerSwingFrame(gm->getPlayerSwing());
                    plr->updatePlayerArt();
                };
                apply(m_player1);
                apply(m_player2);
            }
            PlayLayer::resetLevel();
        }
    };
}
