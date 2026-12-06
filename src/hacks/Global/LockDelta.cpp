#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/input-int.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>

namespace reverb::hacks::Global {
    namespace { double s_lockDeltaAccumulator = 0.0; }

    class $hack(LockDelta) {
        void init() override {
            config::setIfEmpty("global.lockdelta.rate", 240);
            config::setIfEmpty("global.lockdelta.realtime", false);
            reverb::ui::MenuTab::find("tab.display")->addToggle("global.lockdelta")
                ->setDescription()->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addInputInt("global.lockdelta.rate", 30, 1000);
                    options->addToggle("global.lockdelta.realtime")->setDescription();
                });
        }

        [[nodiscard]] bool isCheating() const override { return config::get<bool>("global.lockdelta", false); }
        [[nodiscard]] const char* getId() const override { return "Lock Delta"; }
        [[nodiscard]] int32_t getPriority() const override { return -10; }
    };

    REGISTER_HACK(LockDelta)

    class $modify(LockDeltaGJBGLHook, GJBaseGameLayer) {
        ENABLE_SAFE_HOOKS_ALL()

        struct Fields { double accumulator = 0.0; };

        void update(float dt) override {
            auto* playLayer = utils::get<PlayLayer>();
            if (!playLayer || playLayer != reinterpret_cast<PlayLayer*>(this) ||
                !config::get<bool>("global.lockdelta", false)) {
                s_lockDeltaAccumulator = 0.0;
                GJBaseGameLayer::update(dt);
                return;
            }

            if (!std::isfinite(dt) || dt <= 0.f || playLayer->m_hasCompletedLevel ||
                playLayer->m_levelEndAnimationStarted) {
                GJBaseGameLayer::update(dt);
                return;
            }

            int const rate = std::clamp(config::get<int>("global.lockdelta.rate", 240), 30, 1000);
            double const fixedDelta = 1.0 / static_cast<double>(rate);
            if (!config::get<bool>("global.lockdelta.realtime", false)) {
                GJBaseGameLayer::update(static_cast<float>(fixedDelta));
                return;
            }

            // Preserve wall-clock progress by running as many fixed simulation
            // passes as fit in the rendered frame. The pass cap bounds recovery
            // work after a long stall; leftover time is carried forward.
            s_lockDeltaAccumulator = std::min(s_lockDeltaAccumulator + static_cast<double>(dt), 1.0);
            unsigned int passes = 0;
            constexpr unsigned int kMaxPassesPerFrame = 1000;
            while (s_lockDeltaAccumulator >= fixedDelta && passes < kMaxPassesPerFrame) {
                GJBaseGameLayer::update(static_cast<float>(fixedDelta));
                s_lockDeltaAccumulator -= fixedDelta;
                ++passes;
            }
        }
    };

    class $modify(LockDeltaPlayLayerHook, PlayLayer) {
        void resetLevel() override {
            s_lockDeltaAccumulator = 0.0;
            PlayLayer::resetLevel();
        }
    };
}
