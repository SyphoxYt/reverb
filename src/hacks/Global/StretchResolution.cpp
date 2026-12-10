#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>
#include <utils.hpp>

#include <Geode/cocos/CCDirector.h>
#include <Geode/cocos/platform/CCEGLViewProtocol.h>
#include <Geode/loader/Loader.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>
#include <Geode/modify/CCLabelAtlas.hpp>
#include <Geode/modify/CCLabelTTF.hpp>
#include <Geode/modify/CCEGLViewProtocol.hpp>
#include <Geode/modify/CCEGLView.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace reverb::hacks::Global {
    namespace {
        struct OriginalViewport {
            bool captured = false;
            cocos2d::CCSize designSize{};
            ResolutionPolicy policy = kResolutionExactFit;
        };

        OriginalViewport s_originalViewport;
        int s_currentMode = 0;
        bool s_stretchMenuText = true;
        bool s_stretchGameText = true;
        bool s_stretchInMenus = false;
        bool s_applyingResolution = false;
        bool s_stretchApplyQueued = false;
        bool s_gameplayStretchArmed = false;

        static constexpr std::array<cocos2d::CCSize, 6> kStretchModes = {{
            {0.f, 0.f},
            {1720.f, 1080.f},
            {1440.f, 1080.f},
            {1080.f, 1080.f},
            {1280.f, 960.f},
            {1024.f, 768.f}
        }};

        void captureOriginalViewport(cocos2d::CCEGLView* view) {
            if (s_originalViewport.captured || !view) return;
            auto const size = view->getDesignResolutionSize();
            if (size.width <= 0.f || size.height <= 0.f) return;
            s_originalViewport.designSize = size;
            s_originalViewport.policy = view->m_eResolutionPolicy;
            s_originalViewport.captured = true;
        }

        void applyStretchResolution();

        void queueStretchResolutionApply() {
            if (s_stretchApplyQueued) return;
            s_stretchApplyQueued = true;
            geode::queueInMainThread([] {
                s_stretchApplyQueued = false;
                applyStretchResolution();
            });
        }

        void applyStretchResolution() {
            auto* view = utils::get<cocos2d::CCEGLView>();
            auto* director = utils::get<cocos2d::CCDirector>();
            if (!view || !director) return;
            captureOriginalViewport(view);

            s_currentMode = std::clamp(config::get<int>("interface.stretched-resolution", 0), 0, 5);
            bool const stretchAllowed = s_currentMode > 0 &&
                (s_stretchInMenus || utils::get<PlayLayer>() != nullptr);
            s_applyingResolution = true;
            if (!stretchAllowed) {
                auto const size = s_originalViewport.designSize;
                if (size.width <= 0.f || size.height <= 0.f) {
                    s_applyingResolution = false;
                    return;
                }
                auto policy = s_originalViewport.policy == kResolutionUnKnown
                    ? kResolutionExactFit
                    : s_originalViewport.policy;
                auto const current = view->getDesignResolutionSize();
                if (std::abs(current.width - size.width) > 0.5f ||
                    std::abs(current.height - size.height) > 0.5f ||
                    view->m_eResolutionPolicy != policy) {
                    view->setDesignResolutionSize(size.width, size.height, policy);
                    director->setViewport();
                }
                s_applyingResolution = false;
                return;
            }

            auto const target = kStretchModes[s_currentMode];
            if (target.width <= 0.f || target.height <= 0.f ||
                !std::isfinite(target.width) || !std::isfinite(target.height)) {
                s_applyingResolution = false;
                return;
            }

            auto const aspect = target.width / target.height;
            auto const original = s_originalViewport.designSize;
            if (original.width <= 0.f || original.height <= 0.f || !std::isfinite(aspect) || aspect <= 0.f) {
                s_applyingResolution = false;
                return;
            }

            // Keep Geometry Dash's native vertical design scale. Only change
            // the logical aspect width; passing the preset's pixel dimensions
            // directly makes the entire menu/game world render tiny on a
            // normal 1080p window. Exact Fit then stretches this canvas across
            // the drawable frame without a letterbox viewport.
            auto const width = original.height * aspect;
            auto const current = view->getDesignResolutionSize();
            if (std::abs(current.width - width) > 0.5f ||
                std::abs(current.height - original.height) > 0.5f ||
                view->m_eResolutionPolicy != kResolutionExactFit) {
                view->setDesignResolutionSize(width, original.height, kResolutionExactFit);
                // Refresh the GL viewport from the newly calculated Cocos rect.
                // Geometry Dash updates this again when gameplay starts, so the
                // PlayLayer hook below also checks for and repairs a reset.
                director->setViewport();
            }
            s_applyingResolution = false;
        }

        bool stretchResolutionNeedsApply() {
            if (!s_gameplayStretchArmed || s_currentMode <= 0 || !s_originalViewport.captured) return false;
            auto* view = utils::get<cocos2d::CCEGLView>();
            if (!view) return false;
            auto const target = kStretchModes[s_currentMode];
            auto const desiredWidth = s_originalViewport.designSize.height *
                (target.width / target.height);
            auto const current = view->getDesignResolutionSize();
            return std::abs(current.width - desiredWidth) > 0.5f ||
                std::abs(current.height - s_originalViewport.designSize.height) > 0.5f ||
                view->m_eResolutionPolicy != kResolutionExactFit;
        }

        void queueStretchResolutionApplyAfterExit() {
            geode::queueInMainThread([] { applyStretchResolution(); });
        }

        void captureDefaultResolution(cocos2d::CCEGLViewProtocol* view, float width, float height, ResolutionPolicy policy) {
            if (!view || width <= 0.f || height <= 0.f) return;
            s_originalViewport.designSize = cocos2d::CCSize(width, height);
            s_originalViewport.policy = policy;
            s_originalViewport.captured = true;
        }

        float textWidthCompensation(bool forGameplay) {
            if (s_currentMode <= 0) return 1.f;

            auto shouldStretch = forGameplay ? s_stretchGameText : s_stretchMenuText;
            if (shouldStretch) return 1.f;

            auto* view = utils::get<cocos2d::CCEGLView>();
            if (!view || view->m_fScaleX <= 0.f || view->m_fScaleY <= 0.f) return 1.f;
            auto ratio = view->m_fScaleY / view->m_fScaleX;
            if (!std::isfinite(ratio)) return 1.f;
            return std::clamp(ratio, 0.25f, 4.f);
        }

    }

    class $hack(StretchResolution) {
        void init() override {
            config::setIfEmpty("interface.stretched-resolution", 0);
            config::setIfEmpty("interface.stretch-menu-text", true);
            config::setIfEmpty("interface.stretch-game-text", true);
            config::setIfEmpty("interface.stretch-in-menus", false);
            s_currentMode = std::clamp(config::get<int>("interface.stretched-resolution", 0), 0, 5);
            s_stretchMenuText = config::get<bool>("interface.stretch-menu-text", true);
            s_stretchGameText = config::get<bool>("interface.stretch-game-text", true);
            s_stretchInMenus = config::get<bool>("interface.stretch-in-menus", false);

            auto tab = reverb::ui::MenuTab::find("tab.display");
            tab->addCombo("interface.stretched-resolution", {
                i18n::get_("interface.stretch-mode.default"),
                i18n::get_("interface.stretch-mode.1720"),
                i18n::get_("interface.stretch-mode.1440"),
                i18n::get_("interface.stretch-mode.1080"),
                i18n::get_("interface.stretch-mode.1280"),
                i18n::get_("interface.stretch-mode.1024")
            }, config::get<int>("interface.stretched-resolution", 0))
                ->setDescription()
                ->callback([](int value) {
                    s_currentMode = std::clamp(value, 0, 5);
                    config::set("interface.stretched-resolution", s_currentMode);
                    config::save();
                    queueStretchResolutionApply();
                });
            tab->addToggle("interface.stretch-menu-text")
                ->setDescription()
                ->callback([](bool value) { s_stretchMenuText = value; });
            tab->addToggle("interface.stretch-game-text")
                ->setDescription()
                ->callback([](bool value) { s_stretchGameText = value; });
            tab->addToggle("interface.stretch-in-menus")
                ->setDescription()
                ->callback([](bool value) {
                    s_stretchInMenus = value;
                    config::save();
                    queueStretchResolutionApply();
                });

            applyStretchResolution();
        }

        [[nodiscard]] const char* getId() const override { return "Stretched Resolution"; }
        [[nodiscard]] int32_t getPriority() const override { return -9; }
    };

    REGISTER_HACK(StretchResolution)

    // Geometry Dash and display-mode changes can reset the Cocos design size
    // after the setting is selected. Reapply the aspect profile through Cocos'
    // setter so the director size, GL viewport, and camera stay synchronized.
    class $modify(StretchResolutionViewportHook, cocos2d::CCEGLViewProtocol) {
        void setDesignResolutionSize(float width, float height, ResolutionPolicy policy) {
            if (s_applyingResolution) {
                CCEGLViewProtocol::setDesignResolutionSize(width, height, policy);
                return;
            }

            if (s_currentMode == 0) {
                captureDefaultResolution(this, width, height, policy);
                CCEGLViewProtocol::setDesignResolutionSize(width, height, policy);
                return;
            }

            // Let the game update its real frame/projection state first, then
            // retain the new native design rectangle for Default and replace
            // the active canvas with the selected stretch aspect ratio.
            captureDefaultResolution(this, width, height, policy);
            CCEGLViewProtocol::setDesignResolutionSize(width, height, policy);
            queueStretchResolutionApply();
        }
    };

    class $modify(StretchResolutionFrameHook, cocos2d::CCEGLView) {
        void setFrameSize(float width, float height) {
            CCEGLView::setFrameSize(width, height);
            if (s_currentMode > 0) {
                queueStretchResolutionApply();
            }
        }
    };

    class $modify(StretchResolutionDirectorHook, cocos2d::CCDirector) {
        void updateScreenScale(cocos2d::CCSize size) {
            CCDirector::updateScreenScale(size);
            // setDesignResolutionSize may call this internally. Re-queuing
            // from our own apply creates a resolution-reset loop during play.
            if (s_currentMode > 0 && !s_applyingResolution)
                queueStretchResolutionApply();
        }

    };

    class $modify(StretchResolutionPlayLayerHook, PlayLayer) {
        static constexpr int kDelayedStretchActionTag = 0x5254;

        void applyStretchFromTransition() {
            if (s_currentMode <= 0) return;
            applyStretchResolution();
            s_gameplayStretchArmed = true;
        }

        void scheduleReliableStretchApply() {
            if (s_currentMode <= 0) return;
            // Apply now as well as after the delays, so the first frames of the
            // level are already stretched; the delayed passes catch GD's own
            // late viewport reset when the level finishes loading.
            applyStretchResolution();
            this->stopActionByTag(kDelayedStretchActionTag);
            auto* sequence = cocos2d::CCSequence::create(
                cocos2d::CCDelayTime::create(0.35f),
                cocos2d::CCCallFunc::create(this, callfunc_selector(StretchResolutionPlayLayerHook::applyStretchFromTransition)),
                cocos2d::CCDelayTime::create(0.55f),
                cocos2d::CCCallFunc::create(this, callfunc_selector(StretchResolutionPlayLayerHook::applyStretchFromTransition)),
                nullptr
            );
            sequence->setTag(kDelayedStretchActionTag);
            this->runAction(sequence);
        }

        void update(float dt) override {
            PlayLayer::update(dt);
            // Some GD transitions reset the GL viewport without calling
            // setDesignResolutionSize. Repair only after a real reset, rather
            // than applying the resolution on every frame.
            if (stretchResolutionNeedsApply())
                queueStretchResolutionApply();
        }

        void setupHasCompleted() {
            PlayLayer::setupHasCompleted();
            applyStretchFromTransition();
            scheduleReliableStretchApply();
        }

        void onEnterTransitionDidFinish() override {
            PlayLayer::onEnterTransitionDidFinish();
            scheduleReliableStretchApply();
        }

        void startGame() {
            PlayLayer::startGame();
            scheduleReliableStretchApply();
        }

        void startGameDelayed() {
            PlayLayer::startGameDelayed();
            scheduleReliableStretchApply();
        }

        // Respawning and resuming used to go through scheduleReliableStretchApply,
        // which switched the per-frame repair off for the next 0.35 s. Any view
        // reset GD did in that window showed as a short black bar or wrong
        // scale at the start of every attempt. These keep the repair armed and
        // fix the view right away instead.
        void keepStretchArmed() {
            if (s_currentMode <= 0) return;
            s_gameplayStretchArmed = true;
            if (stretchResolutionNeedsApply()) applyStretchResolution();
        }

        void resume() {
            PlayLayer::resume();
            keepStretchArmed();
        }

        void resetLevel() override {
            PlayLayer::resetLevel();
            keepStretchArmed();
        }

        void onExit() override {
            PlayLayer::onExit();
            s_gameplayStretchArmed = false;
            queueStretchResolutionApplyAfterExit();
        }

    };

    class $modify(StretchResolutionBMFontHook, cocos2d::CCLabelBMFont) {
        void visit() override {
            if (s_currentMode <= 0 || (s_stretchMenuText && s_stretchGameText)) {
                CCLabelBMFont::visit();
                return;
            }
            auto compensation = textWidthCompensation(utils::get<PlayLayer>() != nullptr);
            auto originalScaleX = getScaleX();
            if (compensation != 1.f) setScaleX(originalScaleX * compensation);
            CCLabelBMFont::visit();
            if (compensation != 1.f) setScaleX(originalScaleX);
        }
    };

    class $modify(StretchResolutionTTFHook, cocos2d::CCLabelTTF) {
        void visit() override {
            if (s_currentMode <= 0 || (s_stretchMenuText && s_stretchGameText)) {
                CCLabelTTF::visit();
                return;
            }
            auto compensation = textWidthCompensation(utils::get<PlayLayer>() != nullptr);
            auto originalScaleX = getScaleX();
            if (compensation != 1.f) setScaleX(originalScaleX * compensation);
            CCLabelTTF::visit();
            if (compensation != 1.f) setScaleX(originalScaleX);
        }
    };

    class $modify(StretchResolutionAtlasHook, cocos2d::CCLabelAtlas) {
        void visit() override {
            if (s_currentMode <= 0 || (s_stretchMenuText && s_stretchGameText)) {
                CCLabelAtlas::visit();
                return;
            }
            auto compensation = textWidthCompensation(utils::get<PlayLayer>() != nullptr);
            auto originalScaleX = getScaleX();
            if (compensation != 1.f) setScaleX(originalScaleX * compensation);
            CCLabelAtlas::visit();
            if (compensation != 1.f) setScaleX(originalScaleX);
        }
    };
}
