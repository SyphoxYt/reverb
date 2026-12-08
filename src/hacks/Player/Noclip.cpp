#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/float-toggle.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/int-toggle.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/labels/variables.hpp>
#include <hacks/Level/AutoDeafen.hpp>

#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/binding/TextArea.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <vector>

namespace reverb::hacks::Player {
    struct NoclipDeathInterval {
        double start = 0.0;
        double end = 0.0;
    };

    class NoclipDeathsPopup : public geode::Popup {
    protected:
        bool init(std::vector<NoclipDeathInterval> intervals) {
            if (!Popup::init(360.f, 260.f, "GJ_square04.png"))
                return false;

            this->setID("noclip-deaths-popup"_spr);
            this->setTitle("Noclip");

            auto size = m_mainLayer->getContentSize();

            // Progress bar showing where each noclip death occurred (0% - 100%)
            constexpr float barW = 280.f;
            constexpr float barH = 12.f;

            auto barBorder = cocos2d::CCLayerColor::create({210, 210, 210, 255}, barW + 2.f, barH + 2.f);
            barBorder->ignoreAnchorPointForPosition(false);
            barBorder->setAnchorPoint({0.5f, 0.5f});
            barBorder->setPosition({size.width / 2.f, size.height - 56.f});
            m_mainLayer->addChild(barBorder);

            auto barBg = cocos2d::CCLayerColor::create({120, 120, 120, 255}, barW, barH);
            barBg->ignoreAnchorPointForPosition(false);
            barBg->setAnchorPoint({0.5f, 0.5f});
            barBg->setPosition({(barW + 2.f) / 2.f, (barH + 2.f) / 2.f});
            barBorder->addChild(barBg);

            for (auto const& interval : intervals) {
                float startX = static_cast<float>(std::clamp(interval.start, 0.0, 100.0) / 100.0) * barW;
                float endX = static_cast<float>(std::clamp(interval.end, 0.0, 100.0) / 100.0) * barW;
                float markerW = std::max(1.5f, endX - startX);
                if (startX + markerW > barW)
                    startX = std::max(0.f, barW - markerW);

                auto marker = cocos2d::CCLayerColor::create({220, 40, 40, 255}, markerW, barH);
                marker->setPosition({startX, 0.f});
                barBg->addChild(marker);
            }

            // Dark rounded container for the death percentage intervals
            constexpr float boxW = 310.f;
            constexpr float boxH = 165.f;
            auto listBg = cocos2d::extension::CCScale9Sprite::create("square02_001.png");
            listBg->setContentSize({boxW, boxH});
            listBg->setOpacity(80);
            listBg->setPosition({size.width / 2.f, 100.f});
            m_mainLayer->addChild(listBg);

            if (intervals.empty()) {
                auto emptyLabel = cocos2d::CCLabelBMFont::create("No deaths!", "bigFont.fnt");
                emptyLabel->setScale(0.6f);
                emptyLabel->setPosition({boxW / 2.f, boxH / 2.f});
                listBg->addChild(emptyLabel);
                return true;
            }

            constexpr float scrollW = boxW - 10.f;
            constexpr float scrollH = boxH - 10.f;
            constexpr float rowHeight = 28.f;

            auto scroll = geode::ScrollLayer::create({scrollW, scrollH});
            scroll->setPosition({5.f, 5.f});
            listBg->addChild(scroll);

            float contentHeight = std::max(scrollH, static_cast<float>(intervals.size()) * rowHeight + 12.f);
            scroll->m_contentLayer->setContentSize({scrollW, contentHeight});

            for (size_t i = 0; i < intervals.size(); ++i) {
                auto const& interval = intervals[i];
                auto text = fmt::format("{:.2f}% - {:.2f}%", interval.start, interval.end);
                auto label = cocos2d::CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
                label->setScale(0.6f);
                float y = contentHeight - 18.f - static_cast<float>(i) * rowHeight;
                label->setPosition({scrollW / 2.f, y});
                scroll->m_contentLayer->addChild(label);
            }

            scroll->moveToTop();
            return true;
        }

    public:
        static NoclipDeathsPopup* create(std::vector<NoclipDeathInterval> intervals) {
            auto ret = new NoclipDeathsPopup();
            if (ret->init(std::move(intervals))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };
    class $hack(Noclip) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.level");

            config::setIfEmpty("player.noclip.p1", true);
            config::setIfEmpty("player.noclip.p2", true);
            config::setIfEmpty("player.noclip.opacity", 90.f);
            config::setIfEmpty("player.noclip.time", 0.f);
            config::setIfEmpty("player.noclip.color", reverb::ui::Colors::RED);
            config::setIfEmpty("player.noclip.acclimit", 95.f);
            config::setIfEmpty("player.noclip.deathlimit", 2);
            config::setIfEmpty("player.noclip.limits",
                config::get<bool>("player.noclip.acclimit.toggle", false) ||
                config::get<bool>("player.noclip.deathlimit.toggle", false));
            config::setIfEmpty("player.noclip.progress-enable", 5.f);

            tab->addToggle("player.noclip")
               ->setDescription()
               ->handleKeybinds()
               ->addOptions([](auto options) {
                   options->addToggle("player.noclip.p1");
                   options->addToggle("player.noclip.p2");
                   options->addFloatToggle("player.noclip.progress-enable", 0.f, 100.f, "%.0f%%")->setDescription();
                   options->addToggle("player.noclip.tint");
                   options->addColorComponent("player.noclip.color");
                   options->addInputFloat("player.noclip.opacity", 0.f, 100.f, "%.0f%");
                   options->addInputFloat("player.noclip.time", 0.f, 5.f, "%.2fs")->setDescription();
               });
        }

        [[nodiscard]] bool isCheating() const override {
            return config::get<"player.noclip", bool>() &&
                   config::getTemp<int>("noclipDeaths", 0) > 0;
        }
        [[nodiscard]] const char* getId() const override { return "Noclip"; }
    };

    REGISTER_HACK(Noclip)

    class $hack(NoclipLimits) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.level");
            tab->addToggle("player.noclip.limits")
                ->setDescription()
                ->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addFloatToggle("player.noclip.acclimit", 0.01f, 100.f, "%.2f")
                        ->handleKeybinds()
                        ->setDescription();
                    options->addIntToggle("player.noclip.deathlimit", 1, 100)
                        ->handleKeybinds()
                        ->setDescription("End the noclip attempt after this many deaths.");
                });
        }

        [[nodiscard]] bool isCheating() const override {
            return config::get<bool>("player.noclip", false) &&
                config::get<bool>("player.noclip.limits", false) &&
                (config::get<bool>("player.noclip.acclimit.toggle", false) ||
                 config::get<bool>("player.noclip.deathlimit.toggle", false));
        }

        [[nodiscard]] const char* getId() const override { return "Noclip Limits"; }
    };

    REGISTER_HACK(NoclipLimits)

    class $modify(NoClipPLHook, PlayLayer) {
        struct Fields {
            cocos2d::CCLayerColor* m_noclipTint = nullptr;
            bool m_wouldDie = false;
            bool m_wouldDieFrame = false;
            bool m_deadLastFrame = false;
            bool m_progressNoclipActivated = false;
            float m_tintTimer = 0.f;
            float m_tintOpacity = 0.f;
            size_t m_deadFrames = 0;
            std::vector<NoclipDeathInterval> m_deathIntervals;
        };

        ENABLE_SAFE_HOOKS_ALL()

        void destroyPlayer(PlayerObject* player, GameObject* object) override {
            if (object == m_anticheatSpike)
                return PlayLayer::destroyPlayer(player, object);

            auto fields = m_fields.self();
            bool noclipActive = config::get<bool>("player.noclip", false);
            if (!noclipActive) return PlayLayer::destroyPlayer(player, object);

            // This optional gate makes Noclip start only after the selected
            // progress point. Keep it active for the rest of this attempt;
            // resetLevel clears it so every new attempt starts fresh.
            if (config::get<bool>("player.noclip.progress-enable.toggle", false)) {
                auto threshold = std::clamp(config::get<double>("player.noclip.progress-enable", 5.0), 0.0, 100.0);
                if (getCurrentPercent() >= threshold) fields->m_progressNoclipActivated = true;
                if (!fields->m_progressNoclipActivated) return PlayLayer::destroyPlayer(player, object);
            }

            if (config::get<bool>("player.noclip.limits", false) &&
                config::get<bool>("player.noclip.acclimit.toggle", false)) {
                auto acc = config::getTemp<double>("noclipAccuracy", 100.0);
                auto limit = config::get<double>("player.noclip.acclimit", 95.0);
                if (acc < limit)
                    return PlayLayer::destroyPlayer(player, object);
            }
            if (config::get<bool>("player.noclip.limits", false) &&
                config::get<bool>("player.noclip.deathlimit.toggle", false)) {
                auto deaths = config::getTemp<int>("noclipDeaths", 0);
                auto limit = config::get<int>("player.noclip.deathlimit", 2);
                if (deaths >= limit)
                    return PlayLayer::destroyPlayer(player, object);
            }

            if (!fields->m_noclipTint && config::get<bool>("player.noclip.tint", false)) {
                auto color = config::get<reverb::ui::Color>("player.noclip.color", reverb::ui::Colors::RED).toCCColor3B();
                fields->m_noclipTint = cocos2d::CCLayerColor::create(
                    cocos2d::_ccColor4B{color.r, color.g, color.b, 0}
                );
                fields->m_noclipTint->setZOrder(1000);
                fields->m_noclipTint->setID("nocliptint"_spr);
                if (auto uiMenu = utils::getReverbUILayer()) {
                    uiMenu->addChild(fields->m_noclipTint);
                } else { // fallback
                    m_uiLayer->addChild(fields->m_noclipTint);
                }
            }

            bool player1 = config::get<bool>("player.noclip.p1", true) && player == m_player1;
            bool player2 = config::get<bool>("player.noclip.p2", true) && player == m_player2;
            if (player1 || player2) {
                fields->m_wouldDieFrame = true;
                fields->m_wouldDie = true;
                fields->m_tintTimer = 0.f;
            } else {
                PlayLayer::destroyPlayer(player, object);
            }
        }

        void postUpdate(float dt) override {
            if (!config::get<bool>("player.noclip", false)) {
                PlayLayer::postUpdate(dt);
                return;
            }
            auto fields = m_fields.self();
            config::setTemp<bool>("noclipDying", fields->m_wouldDieFrame || fields->m_deadLastFrame);

            if (config::get<bool>("player.noclip.tint", false) && fields->m_noclipTint && !m_hasCompletedLevel && !m_player1->m_isDead) {
                float time = config::get<double>("player.noclip.time", 0.f);
                if (time == 0.f) { // this doesnt really work but ok ninx
                    if (fields->m_wouldDie) {
                        if (fields->m_tintOpacity < 1.f) {
                            fields->m_tintOpacity += 0.25f;
                            fields->m_noclipTint->setOpacity(
                                fields->m_tintOpacity * config::get<double>("player.noclip.opacity", 90.f)
                            );
                        }
                        fields->m_wouldDie = false;
                    } else {
                        if (fields->m_tintOpacity > 0.f) {
                            fields->m_tintOpacity -= 0.25f;
                            fields->m_noclipTint->setOpacity(
                                fields->m_tintOpacity * config::get<double>("player.noclip.opacity", 90.f)
                            );
                        }
                    }
                } else {
                    if (fields->m_wouldDie) {
                        fields->m_tintTimer += dt;
                        float progress = fields->m_tintTimer / time;
                        if (progress >= 1.0f) {
                            fields->m_noclipTint->setOpacity(0);
                            fields->m_wouldDie = false;
                            fields->m_tintTimer = 0.F;
                            fields->m_tintOpacity = 0.f;
                        } else {
                            auto startOpacity = config::get<double>("player.noclip.opacity", 90.f);
                            fields->m_tintOpacity = (255.F * (startOpacity / 100.F)) * (1.f - progress);
                        }
                        if (fields->m_tintOpacity <= 0.0F)
                            fields->m_tintOpacity = 0.0F;
                        fields->m_noclipTint->setOpacity(m_fields->m_tintOpacity);
                    }
                }
            }

            PlayLayer::postUpdate(dt);
        }

        void resetLevel() override {
            PlayLayer::resetLevel();
            auto fields = m_fields.self();
            fields->m_wouldDie = false;
            fields->m_wouldDieFrame = false;
            fields->m_deadLastFrame = false;
            fields->m_deadFrames = 0;
            fields->m_progressNoclipActivated = false;
            fields->m_deathIntervals.clear();
            if (fields->m_noclipTint != nullptr) {
                fields->m_noclipTint->setOpacity(0);
                fields->m_tintTimer = 0.F;
                fields->m_tintOpacity = 0.f;
            }
            config::setTemp<int>("noclipDeaths", 0);
            config::setTemp<double>("noclipAccuracy", 100.0);
        }
    };

    class $modify(NoClipGJBGLHook, GJBaseGameLayer) {
        void processNoclipDeaths() {
            if (!config::get<bool>("player.noclip", false)) return;

            if (!utils::get<PlayLayer>()) {
                config::setTemp<int>("noclipDeaths", 0);
                config::setTemp<double>("noclipAccuracy", 100.0);
                return;
            }

            auto pl = reinterpret_cast<NoClipPLHook*>(this);
            if (pl->m_hasCompletedLevel || pl->m_levelEndAnimationStarted) return;

            auto fields = pl->m_fields.self();
            if (fields->m_wouldDieFrame) {
                fields->m_deadFrames++;
                double pct = std::clamp<double>(pl->getCurrentPercent(), 0.0, 100.0);
                if (!fields->m_deadLastFrame) {
                    fields->m_deathIntervals.push_back({pct, pct});
                    auto deaths = config::getTemp<int>("noclipDeaths", 0);
                    config::setTemp<int>("noclipDeaths", deaths + 1);
                    reverb::hacks::Level::countAutoDeafenNoclipDeath();
                    if (config::get<bool>("player.noclip.limits", false) &&
                        config::get<bool>("player.noclip.deathlimit.toggle", false) &&
                        deaths + 1 >= config::get<int>("player.noclip.deathlimit", 0))
                        utils::get<PlayLayer>()->destroyPlayer(m_player1, nullptr);
                } else if (!fields->m_deathIntervals.empty()) {
                    fields->m_deathIntervals.back().end = pct;
                }
            }

            fields->m_deadLastFrame = fields->m_wouldDieFrame;
            fields->m_wouldDieFrame = false;

            auto frame = m_gameState.m_currentProgress;
            if (frame > 0) {
                double acc = static_cast<double>(frame - fields->m_deadFrames) * 100.0 / frame;
                config::setTemp("noclipAccuracy", acc);
                bool dead = (m_player1 && m_player1->m_isDead) || (m_player2 && m_player2->m_isDead);
                //if (config::get<bool>("player.noclip.acclimit.toggle", false) && acc <= config::get<double>("player.noclip.acclimit", 95.f) && !dead)
                //utils::get<PlayLayer>()->destroyPlayer(m_player1, (GameObject*)((int*)1));
            }
        }

        #ifndef GEODE_IS_MACOS
        void processCommands(float dt, bool isHalfTick, bool isLastTick) {
            GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
            this->processNoclipDeaths();
        }
        #else
        void processQueuedButtons(float dt, bool clearInputQueue) {
            GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
            this->processNoclipDeaths();
        }
        #endif
    };

    class $modify(NoClipELLHook, EndLevelLayer) {
        struct Fields {
            std::vector<NoclipDeathInterval> m_deathIntervals;
            cocos2d::CCLabelBMFont* m_deathsLabel = nullptr;
            CCMenuItemSpriteExtra* m_noclipBtn = nullptr;
            float m_origScale = 0.75f;
        };

        void onShowNoclipDeaths(cocos2d::CCObject*) {
            NoclipDeathsPopup::create(m_fields->m_deathIntervals)->show();
        }

        void onEndscreenEntranceFinished(float) {
            if (m_playLayer && config::get<bool>("player.noclip", false))
                applyStatsLayout();
        }

        void placeStartPosWarningBelowStats(float centerX, float deathsBottom, float scale) {
            auto const* endText = this->getEndText();
            if (!endText) return;

            std::string message = endText;
            std::ranges::transform(message, message.begin(), [](unsigned char ch) {
                return static_cast<char>(std::tolower(ch));
            });
            if (message.find("start pos") == std::string::npos &&
                message.find("start position") == std::string::npos)
                return;

            std::vector<cocos2d::CCNode*> warningNodes;
            TextArea* warningArea = nullptr;
            auto findTextArea = [&](auto& self, cocos2d::CCNode* node) -> void {
                if (!node) return;
                if (auto* label = geode::cast::typeinfo_cast<cocos2d::CCLabelBMFont*>(node)) {
                    std::string labelText = label->getString();
                    std::ranges::transform(labelText, labelText.begin(), [](unsigned char ch) {
                        return static_cast<char>(std::tolower(ch));
                    });
                    if (labelText.find("start pos") != std::string::npos ||
                        labelText.find("start position") != std::string::npos)
                        warningNodes.push_back(label);
                }
                if (auto* textArea = geode::cast::typeinfo_cast<TextArea*>(node)) {
                    if (!warningArea) warningArea = textArea;
                }
                if (auto* children = node->getChildren()) {
                    for (auto* child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children))
                        self(self, child);
                }
            };
            findTextArea(findTextArea, m_mainLayer);
            if (warningNodes.empty() && warningArea)
                warningNodes.push_back(warningArea);

            auto const gap = 5.f * std::max(scale, 0.25f);
            for (auto* warning : warningNodes) {
                if (!warning || !warning->getParent()) continue;
                auto const size = warning->getContentSize();
                auto const worldBottom = warning->convertToWorldSpace({0.f, 0.f});
                auto const worldTop = warning->convertToWorldSpace({0.f, size.height});
                auto const localBottom = m_mainLayer->convertToNodeSpace(worldBottom);
                auto const localTop = m_mainLayer->convertToNodeSpace(worldTop);
                auto const warningHeight = std::abs(localTop.y - localBottom.y);
                auto const halfHeight = warningHeight * 0.5f;
                auto const floorY = halfHeight + 4.f;
                auto const targetCenterY = std::max(floorY, deathsBottom - gap - halfHeight);
                auto const worldCenter = m_mainLayer->convertToWorldSpace({centerX, targetCenterY});
                auto const parentCenter = warning->getParent()->convertToNodeSpace(worldCenter);
                auto const anchor = warning->getAnchorPoint();
                auto const warningScale = warning->getScale();
                warning->setPosition({
                    parentCenter.x + (anchor.x - 0.5f) * size.width * warningScale,
                    parentCenter.y + (anchor.y - 0.5f) * size.height * warningScale
                });
            }
        }

        void applyStatsLayout() {
            if (!m_playLayer || !m_mainLayer) return;
            auto fields = m_fields.self();
            bool isPlatformer = m_playLayer->m_level && m_playLayer->m_level->isPlatformer();
            auto* noclipMenu = m_mainLayer->getChildByID("noclip-stats-menu"_spr);

            auto winSize = cocos2d::CCDirector::get()->getWinSize();
            float centerX = winSize.width * 0.5f;
            float lowestNativeStatBottom = winSize.height * 0.5f;
            float targetScale = fields->m_origScale;
            cocos2d::CCLabelBMFont* timeLabel = geode::cast::typeinfo_cast<cocos2d::CCLabelBMFont*>(m_mainLayer->getChildByID("time-label"));

            auto getBottomInMainLayer = [&](cocos2d::CCNode* node, float& outCenterX, float& outBottomY, float& outEffScale) {
                auto const size = node->getContentSize();
                auto const worldBottomLeft = node->convertToWorldSpace({0.f, 0.f});
                auto const worldTopRight = node->convertToWorldSpace({size.width, size.height});
                auto const localBL = m_mainLayer->convertToNodeSpace(worldBottomLeft);
                auto const localTR = m_mainLayer->convertToNodeSpace(worldTopRight);
                outCenterX = (localBL.x + localTR.x) * 0.5f;
                outBottomY = std::min(localBL.y, localTR.y);
                outEffScale = size.height > 0.f ? std::abs(localTR.y - localBL.y) / size.height : node->getScaleY();
            };

            auto const centerBand = std::max(80.f, winSize.width * 0.22f);
            bool foundAnyNativeStat = false;
            auto scanNode = [&](auto& self, cocos2d::CCNode* node) -> void {
                if (!node || node == fields->m_deathsLabel || node == fields->m_noclipBtn || node == noclipMenu)
                    return;
                if (auto* lbl = geode::cast::typeinfo_cast<cocos2d::CCLabelBMFont*>(node)) {
                    std::string text = lbl->getString();
                    std::ranges::transform(text, text.begin(), [](unsigned char ch) {
                        return static_cast<char>(std::tolower(ch));
                    });
                    float lx = 0.f, lb = 0.f, lscale = 0.75f;
                    getBottomInMainLayer(lbl, lx, lb, lscale);
                    if (text.starts_with("time:")) {
                        timeLabel = lbl;
                        centerX = lx;
                        lowestNativeStatBottom = lb;
                        targetScale = lscale;
                        foundAnyNativeStat = true;
                    } else if (lbl->isVisible() && std::abs(lx - centerX) <= centerBand && lb >= winSize.height * 0.28f && lb <= winSize.height * 0.85f) {
                        if (!foundAnyNativeStat) {
                            lowestNativeStatBottom = lb;
                            foundAnyNativeStat = true;
                        } else {
                            lowestNativeStatBottom = std::min(lowestNativeStatBottom, lb);
                        }
                    }
                }
                if (auto* children = node->getChildren()) {
                    for (auto* child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children)) {
                        self(self, child);
                    }
                }
            };
            scanNode(scanNode, m_mainLayer);

            if (timeLabel) {
                float lx = 0.f, lb = 0.f, lscale = 0.75f;
                getBottomInMainLayer(timeLabel, lx, lb, lscale);
                centerX = lx;
                lowestNativeStatBottom = std::min(lowestNativeStatBottom, lb);
                targetScale = lscale;
            }

            if (fields->m_deathsLabel) {
                fields->m_deathsLabel->stopAllActions();
                fields->m_deathsLabel->setOpacity(255);
            }

            if (!fields->m_deathsLabel) return;

            auto const deathsHeight = fields->m_deathsLabel->getContentSize().height;
            auto const accuracyHeight = fields->m_noclipBtn ? fields->m_noclipBtn->getContentSize().height : 0.f;
            constexpr float baseGap = 5.f;
            auto const safeBottom = winSize.height * 0.23f;
            auto const available = std::max(0.f, lowestNativeStatBottom - safeBottom);
            auto const lineUnits = deathsHeight + (fields->m_noclipBtn ? accuracyHeight * 1.07f + baseGap : 0.f) + baseGap;
            if (lineUnits > 0.f && available > 0.f)
                targetScale = std::min(targetScale, available / lineUnits);
            targetScale = std::max(targetScale, 0.25f);

            auto placeByVisualCenter = [](cocos2d::CCNode* node, float x, float y) {
                auto const size = node->getContentSize();
                auto const anchor = node->getAnchorPoint();
                auto const scale = node->getScale();
                node->setPosition({
                    x + (anchor.x - 0.5f) * size.width * scale,
                    y + (anchor.y - 0.5f) * size.height * scale
                });
            };

            auto const gap = baseGap * targetScale;
            auto rowBottom = lowestNativeStatBottom - gap;

            if (fields->m_noclipBtn) {
                fields->m_noclipBtn->stopAllActions();
                fields->m_noclipBtn->setScale(targetScale);
                fields->m_noclipBtn->m_baseScale = targetScale;
                auto const accuracyScaledHeight = accuracyHeight * targetScale * 1.07f;
                placeByVisualCenter(fields->m_noclipBtn, centerX, rowBottom - accuracyScaledHeight * 0.5f);
                rowBottom -= accuracyScaledHeight + gap;
            }

            fields->m_deathsLabel->setScale(targetScale);
            auto const deathsScaledHeight = deathsHeight * targetScale;
            placeByVisualCenter(fields->m_deathsLabel, centerX, rowBottom - deathsScaledHeight * 0.5f);
            placeStartPosWarningBelowStats(centerX, rowBottom - deathsScaledHeight, targetScale);

            if (fields->m_noclipBtn && !isPlatformer) {
                auto pulse = cocos2d::CCSequence::create(
                    cocos2d::CCScaleTo::create(0.65f, targetScale * 1.07f),
                    cocos2d::CCScaleTo::create(0.65f, targetScale),
                    nullptr
                );
                fields->m_noclipBtn->runAction(cocos2d::CCRepeatForever::create(pulse));
            }
        }

        void customSetup() override {
            EndLevelLayer::customSetup();

            if (!m_playLayer || !config::get<bool>("player.noclip", false))
                return;

            auto fields = m_fields.self();
            auto* pl = reinterpret_cast<NoClipPLHook*>(m_playLayer);
            fields->m_deathIntervals = pl->m_fields.self()->m_deathIntervals;

            int deaths = config::getTemp<int>("noclipDeaths", 0);
            double accuracy = config::getTemp<double>("noclipAccuracy", 100.0);
            bool isPlatformer = m_playLayer->m_level && m_playLayer->m_level->isPlatformer();

            fields->m_deathsLabel = cocos2d::CCLabelBMFont::create(
                fmt::format("Deaths: {}", deaths).c_str(),
                "goldFont.fnt"
            );
            fields->m_deathsLabel->setID("noclip-deaths-label"_spr);
            m_mainLayer->addChild(fields->m_deathsLabel);

            if (!isPlatformer) {
                auto* noclipLabel = cocos2d::CCLabelBMFont::create(
                    fmt::format("Noclip: {:.2f}%", accuracy).c_str(),
                    "goldFont.fnt"
                );

                fields->m_noclipBtn = CCMenuItemSpriteExtra::create(
                    noclipLabel,
                    this,
                    menu_selector(NoClipELLHook::onShowNoclipDeaths)
                );
                fields->m_noclipBtn->setID("noclip-accuracy-btn"_spr);
                fields->m_noclipBtn->m_scaleMultiplier = 1.15f;

                auto* menu = cocos2d::CCMenu::create();
                menu->setID("noclip-stats-menu"_spr);
                menu->setPosition({0.f, 0.f});
                menu->addChild(fields->m_noclipBtn);
                m_mainLayer->addChild(menu);
            }

            applyStatsLayout();
        }

        void showLayer(bool instant) override {
            EndLevelLayer::showLayer(instant);
            if (m_playLayer && config::get<bool>("player.noclip", false)) {
                applyStatsLayout();
                // The built-in end-screen entrance action can overwrite the
                // TextArea's position after showLayer. Apply the layout again
                // when that movement has settled.
                this->scheduleOnce(schedule_selector(NoClipELLHook::onEndscreenEntranceFinished), 0.8f);
            }
        }
    };
}

/*
if (config::get<bool>("player.noclip.acclimit.toggle", false) && acc < config::get<double>("player.noclip.acclimit", 95.f)) {
                    utils::get<PlayLayer>()->destroyPlayer(m_player1, nullptr);
                    config::setTemp("noclipAccuracy", config::get<double>("player.noclip.acclimit", 95.f));
                }*/
