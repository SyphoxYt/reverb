#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/keybind.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/keybinds/manager.hpp>

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/UILayer.hpp>
#include <Geode/cocos/actions/CCActionInterval.h>
#include <Geode/utils/cocos.hpp>
#include <modules/labels/variables.hpp>
#include <array>

namespace reverb::hacks::Level {
    static std::vector<StartPosObject*> startPosObjects;
    static bool levelFinishedLoading = false;
    static int32_t currentStartPosIndex = 0;
    // Which way the last switch went: 1 next, -1 previous, 0 none yet.
    static int32_t lastSwitchDirection = 0;
    static cocos2d::CCSequence* startPosSwitcherSequence = nullptr;
    static size_t startPosSwitcherGeneration = 0;

    class $hack(StartPosSwitcher) {
    public:
        void init() override {
            config::setIfEmpty("level.startpos_switcher", false);
            config::setIfEmpty("level.startpos_switcher.reset_camera", false);
            config::setIfEmpty<keybinds::KeybindProps>("level.startpos_switcher.previous", keybinds::Keys::Q);
            config::setIfEmpty<keybinds::KeybindProps>("level.startpos_switcher.next", keybinds::Keys::E);
            config::setIfEmpty("level.startpos_switcher.label", true);
            config::setIfEmpty("label.startpos_switcher.scale", 0.7f);
            config::setIfEmpty("label.startpos_switcher.buttons", true);
            config::setIfEmpty("label.startpos_switcher.color", reverb::ui::Color(1.f, 1.f, 1.f, 0.6f));
            config::setIfEmpty("label.startpos_switcher.alpha_mod", 0.4f);

            auto tab = reverb::ui::MenuTab::find("tab.level");

            tab->addToggle("level.startpos_switcher")
               ->handleKeybinds()->setDescription()
               ->addOptions([](auto options) {
                   options->addKeybind("level.startpos_switcher.previous", "level.startpos_switcher.previous")
                          ->setInternal()->setDefaultKey(keybinds::Keys::Q);
                   options->addKeybind("level.startpos_switcher.next", "level.startpos_switcher.next")
                          ->setInternal()->setDefaultKey(keybinds::Keys::E);
                   options->addToggle("level.startpos_switcher.reset_camera");
                   options->addInputFloat("level.startpos_switcher.delay", 0.f, 10.f, "%.2fs");
                   options->addToggle("level.startpos_switcher.label")
                          ->setDescription()
                          ->addOptions([](auto options) {
                              options->addInputFloat("label.startpos_switcher.scale", 0.1f, 2.f, "%.2fx");
                              options->addInputFloat("label.startpos_switcher.alpha_mod", 0.f, 1.f);
                              options->addColorComponent("label.startpos_switcher.color", true);
                              options->addToggle("label.startpos_switcher.buttons")->setDescription();
                          });
               });

            auto manager = keybinds::Manager::get();
            manager->addListener("level.startpos_switcher.previous", [](auto evt) {
                if (!evt.down) return;
                auto* playLayer = utils::get<PlayLayer>();
                if (!playLayer) return;
                if (!config::get<bool>("level.startpos_switcher", false)) return;
                pickStartPos(playLayer, currentStartPosIndex - 1);
            });
            manager->addListener("level.startpos_switcher.next", [](auto evt) {
                if (!evt.down) return;
                auto* playLayer = utils::get<PlayLayer>();
                if (!playLayer) return;
                if (!config::get<bool>("level.startpos_switcher", false)) return;
                pickStartPos(playLayer, currentStartPosIndex + 1);
            });

            // Number keys select StartPos slots directly; only register them while
            // the Smart StartPos quick-switch option is enabled in a live level.
            constexpr std::array<keybinds::Keys, 9> quickKeys = {
                keybinds::Keys::Num1, keybinds::Keys::Num2, keybinds::Keys::Num3,
                keybinds::Keys::Num4, keybinds::Keys::Num5, keybinds::Keys::Num6,
                keybinds::Keys::Num7, keybinds::Keys::Num8, keybinds::Keys::Num9
            };
            for (size_t i = 0; i < quickKeys.size(); ++i) {
                auto id = fmt::format("level.smartstartpos.quick-switch.{}", i + 1);
                config::setIfEmpty<keybinds::KeybindProps>(id, quickKeys[i]);
                manager->addListener(id, [i](auto evt) {
                    if (!evt.down || !config::get<bool>("level.smartstartpos", false) ||
                        !config::get<bool>("level.smartstartpos.quick-switch", false)) return;
                    auto* playLayer = utils::get<PlayLayer>();
                    if (!playLayer || !levelFinishedLoading || i >= startPosObjects.size()) return;
                    pickStartPos(playLayer, static_cast<int32_t>(i));
                });
            }
        }

        static void pickStartPos(PlayLayer* playLayer, int32_t index) {
            if (!playLayer || startPosObjects.empty() || !levelFinishedLoading) return;

            // Before wrapping around, so going past the last one still counts as next.
            if (index != currentStartPosIndex) lastSwitchDirection = index > currentStartPosIndex ? 1 : -1;

            auto count = static_cast<int32_t>(startPosObjects.size());
            if (index >= count)
                index = -1;
            else if (index < -1)
                index = count - 1;

            currentStartPosIndex = index;
            auto const generation = ++startPosSwitcherGeneration;
            auto func = [index, playLayer, generation] {
                if (generation != startPosSwitcherGeneration || utils::get<PlayLayer>() != playLayer) return;
                startPosSwitcherSequence = nullptr;
                if (!playLayer || (index >= 0 && static_cast<size_t>(index) >= startPosObjects.size())) return;
                playLayer->m_currentCheckpoint = nullptr;

                auto* startPos = index >= 0 ? startPosObjects[index] : nullptr;
                playLayer->setStartPosObject(startPos);
                playLayer->m_isTestMode = index >= 0;

                if (playLayer->m_isPracticeMode)
                    playLayer->resetLevelFromStart();
                else
                    playLayer->resetLevel();

                playLayer->startMusic();
                playLayer->updateTestModeLabel();
            };

            float delay = config::get<double>("level.startpos_switcher.delay", 0.f);
            if (startPosSwitcherSequence) {
                playLayer->stopAction(startPosSwitcherSequence);
                startPosSwitcherSequence = nullptr;
            }
            if(delay <= 0.f) return func();

            startPosSwitcherSequence = cocos2d::CCSequence::createWithTwoActions(
                cocos2d::CCDelayTime::create(delay),
                geode::cocos::CallFuncExt::create(func)
            );
            playLayer->runAction(startPosSwitcherSequence);
        }

        [[nodiscard]] const char* getId() const override { return "StartPos Switcher"; }
    };

    REGISTER_HACK(StartPosSwitcher)

    // The number the switcher's label shows for the StartPos this attempt
    // started from, or 0 without one. Used by Auto Deafen.
    int getStartPosNumber(GJBaseGameLayer* layer) {
        if (!layer || !layer->m_startPosObject) return 0;
        auto const it = std::ranges::find(startPosObjects, layer->m_startPosObject);
        return it == startPosObjects.end() ? 0 : static_cast<int>(it - startPosObjects.begin()) + 1;
    }

    class StartposSwitcherNode : public cocos2d::CCMenu {
    public:
        static StartposSwitcherNode* create(PlayLayer* playLayer) {
            auto* ret = new StartposSwitcherNode;
            if (ret->init(playLayer)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        bool init(PlayLayer* playLayer) {
            if (!CCMenu::init()) return false;

            m_playLayer = playLayer;

            m_previous = CCMenuItemSpriteExtra::create(
                cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png"),
                this, menu_selector(StartposSwitcherNode::onPrevious)
            );
            m_previous->setID("arrow-previous");

            auto* sprite = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
            m_next = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(StartposSwitcherNode::onNext));
            sprite->setFlipX(true);
            m_next->setID("arrow-next");

            m_labelText = fmt::format("{}/{}", currentStartPosIndex + 1, startPosObjects.size());
            m_label = cocos2d::CCLabelBMFont::create(m_labelText.c_str(), "bigFont.fnt");
            m_label->setID("label");

            m_previous->setPosition(-65.0f, 0.0f);
            m_next->setPosition(65.0f, 0.0f);
            m_label->setPosition(0.0f, 0.0f);

            auto scale = config::get<double>("label.startpos_switcher.scale", 0.7f);
            auto winSize = utils::get<cocos2d::CCDirector>()->getWinSize();
            this->setPosition(winSize.width / 2.f, 30.f * scale);
            this->setAnchorPoint({0.f, 0.f});

            this->addChild(m_previous);
            this->addChild(m_next);
            this->addChild(m_label);

            auto color = config::get<reverb::ui::Color>("label.startpos_switcher.color", reverb::ui::Color(1.f, 1.f, 1.f, 0.6f));
            auto buttons = config::get<bool>("label.startpos_switcher.buttons", true);

            this->setScale(scale);
            m_label->setColor(color.toCCColor3B());
            this->setOpacity(color.a * 255);
            m_previous->setVisible(buttons);
            m_next->setVisible(buttons);

            this->schedule(schedule_selector(StartposSwitcherNode::update), 0.f);

            return true;
        }

        void onPrevious(CCObject* sender) {
            StartPosSwitcher::pickStartPos(m_playLayer, currentStartPosIndex - 1);
        }

        void onNext(CCObject* sender) {
            StartPosSwitcher::pickStartPos(m_playLayer, currentStartPosIndex + 1);
        }

        void setVisibility(bool visible) {
            m_label->setVisible(visible);
            bool buttons = !visible ? false : config::get<bool>("label.startpos_switcher.buttons", true);
            m_previous->setVisible(buttons);
            m_next->setVisible(buttons);
        }

        void update(float dt) override {
            if (!config::get<"level.startpos_switcher", bool>()) {
                setVisibility(false);
                return;
            }

            m_timeSinceAction += dt;
            auto label = fmt::format("{}/{}", currentStartPosIndex + 1, startPosObjects.size());
            if (label != m_labelText) {
                m_labelText = label;
                m_label->setCString(m_labelText.c_str());
                m_timeSinceAction = 0.f;
            }

            // With the label turned off it still answers a switch: shown for a
            // second, then faded out completely.
            constexpr float animationTime = 0.2f;
            bool const keepLabel = config::get<"level.startpos_switcher.label", bool>(true);
            float const holdTime = keepLabel ? 3.f : 1.f;
            if (!keepLabel && m_timeSinceAction >= holdTime + animationTime) {
                setVisibility(false);
                return;
            }
            setVisibility(true);

            // After a switch only the arrow of that direction shows. With the
            // label kept on screen the other one comes back as the label dims,
            // so it can still be clicked.
            float const fade = std::clamp(m_timeSinceAction - holdTime, 0.f, animationTime) / animationTime;
            auto showArrow = [&](CCMenuItemSpriteExtra* arrow, int32_t direction) {
                bool const other = lastSwitchDirection == -direction;
                if (other && !keepLabel) arrow->setVisible(false);
                arrow->setOpacity(static_cast<GLubyte>(other ? 255.f * fade : 255.f));
            };
            showArrow(m_previous, -1);
            showArrow(m_next, 1);

            // Update scale and color
            auto scale = config::get<"label.startpos_switcher.scale", double>(0.7f);
            auto color = config::get<"label.startpos_switcher.color", reverb::ui::Color>(reverb::ui::Color(1.f, 1.f, 1.f, 0.6f));
            this->setScale(scale);
            m_label->setColor(color.toCCColor3B());

            if (m_timeSinceAction < holdTime) {
                this->setOpacity(color.a * 255);
            } else {
                auto opacityMod = keepLabel ? 1.f - config::get<"label.startpos_switcher.alpha_mod", double>(0.4f) : 1.0;
                auto modifier = 1.f - (fade * opacityMod);
                this->setOpacity(color.a * 255 * modifier);
            }

            // Center the node on the screen (center bottom)
            auto winSize = utils::get<cocos2d::CCDirector>()->getWinSize();
            this->setPosition(winSize.width / 2.f, 30.f * scale);
        }

    private:
        CCMenuItemSpriteExtra* m_previous{};
        CCMenuItemSpriteExtra* m_next{};
        cocos2d::CCLabelBMFont* m_label{};
        PlayLayer* m_playLayer{};
        std::string m_labelText;
        // A hidden label stays hidden when the level opens; only a switch shows it.
        float m_timeSinceAction = config::get<bool>("level.startpos_switcher.label", true) ? 0.f : 10.f;
    };

    class $modify(StartPosSwitcherPLHook, PlayLayer) {
        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            levelFinishedLoading = false;
            currentStartPosIndex = -1;
            lastSwitchDirection = 0;
            ++startPosSwitcherGeneration;
            startPosSwitcherSequence = nullptr;
            startPosObjects.clear();

            return PlayLayer::init(level, useReplay, dontCreateObjects);
        }

        void addObject(GameObject* object) {
            PlayLayer::addObject(object);

            if (object->m_objectID == 31)
                startPosObjects.push_back(static_cast<StartPosObject*>(object));
        }

        void createObjectsFromSetupFinished() {
            PlayLayer::createObjectsFromSetupFinished();
            if (startPosObjects.empty()) return;

            std::ranges::sort(startPosObjects, [](GameObject* a, GameObject* b) {
                return a->getPositionX() < b->getPositionX();
            });

            currentStartPosIndex = -1;
            if (m_startPosObject) {
                auto it = std::ranges::find(startPosObjects, m_startPosObject);
                if (it != startPosObjects.end())
                    currentStartPosIndex = static_cast<int32_t>(std::distance(startPosObjects.begin(), it));
            }

            levelFinishedLoading = true;

            auto* switcher = StartposSwitcherNode::create(this);
            if (!switcher) return;
            switcher->setID("startpos-switcher"_spr);
            if (auto uiMenu = utils::getReverbUILayer()) {
                uiMenu->addChild(switcher, 1000);
            } else { // fallback
                m_uiLayer->addChild(switcher, 1000);
            }
        }
    };
}
