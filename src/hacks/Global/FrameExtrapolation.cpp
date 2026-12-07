#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>

namespace reverb::hacks::Global {
    class $hack(FrameExtrapolation) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.display");
            tab->addToggle("global.frame-extrapolation")
               ->setDescription()
               ->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Frame Extrapolation"; }
        [[nodiscard]] int32_t getPriority() const override { return -13; }
    };

    REGISTER_HACK(FrameExtrapolation)

    class $modify(FrameExtrapolationGJBGLHook, GJBaseGameLayer) {
        static void onModify(auto& self) {
            hack::safeHooksAll(self.m_hooks);
            if (!geode::Loader::get()->isPatchless()) {
                hack::setupTogglesAll("global.frame-extrapolation", self.m_hooks);
            }
            config::addDelegate("global.frame-extrapolation", [] {
                if (config::get<bool>("global.frame-extrapolation", false)) return;
                auto* playLayer = utils::get<PlayLayer>();
                if (!playLayer) return;
                auto* hook = reinterpret_cast<FrameExtrapolationGJBGLHook*>(playLayer);
                auto fields = hook->m_fields.self();
                if (fields->m_extrapolated) {
                    // This is a render-only offset. Restore the Cocos node
                    // directly so PlayerObject's physics position is never
                    // rewritten by the visual extrapolator.
                    if (hook->m_player1) hook->m_player1->CCNode::setPosition(fields->m_p1TruePos);
                    if (hook->m_player2) hook->m_player2->CCNode::setPosition(fields->m_p2TruePos);
                }
                fields->m_extrapolated = false;
                fields->m_hasPrev = false;
                fields->m_accum = 0.0;
                fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
            });
            if (auto hook = self.getHook("GJBaseGameLayer::update")) {
                hook.unwrap()->setPriority(-20);
            }
        }

        struct Fields {
            bool m_extrapolated = false;
            bool m_hasPrev = false;
            cocos2d::CCPoint m_p1TruePos{};
            cocos2d::CCPoint m_p2TruePos{};
            cocos2d::CCPoint m_p1StepVel{};
            cocos2d::CCPoint m_p2StepVel{};
            double m_accum = 0.0;
        };

        void update(float dt) override {
            auto fields = m_fields.self();

            // Restore true physics positions before running game ticks
            if (fields->m_extrapolated) {
                if (m_player1) {
                    m_player1->CCNode::setPosition(fields->m_p1TruePos);
                }
                if (m_player2) {
                    m_player2->CCNode::setPosition(fields->m_p2TruePos);
                }
                fields->m_extrapolated = false;
            }

            // CBF Extrapolate also changes the rendered player position. Do
            // not stack two predictors: let the installed CBF module own the
            // visual pass while it is enabled.
            if (config::get<bool>("square3ang.cbfextrapolate.toggle", false)) {
                fields->m_hasPrev = false;
                fields->m_accum = 0.0;
                fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                GJBaseGameLayer::update(dt);
                return;
            }

            cocos2d::CCPoint prevP1 = m_player1 ? m_player1->getPosition() : cocos2d::CCPoint{0.f, 0.f};
            cocos2d::CCPoint prevP2 = m_player2 ? m_player2->getPosition() : cocos2d::CCPoint{0.f, 0.f};
            GJBaseGameLayer::update(dt);

            if (!m_player1 || m_player1->m_isDead || !std::isfinite(dt) || dt <= 0.f || dt > 0.1f) {
                fields->m_hasPrev = false;
                fields->m_accum = 0.0;
                fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                return;
            }

            // CBF Extrapolate also avoids visual prediction in platformer
            // mode, where screen-space direction changes rapidly and a
            // linear position guess can look like unintended acceleration.
            if (m_isPlatformer) {
                fields->m_hasPrev = false;
                fields->m_accum = 0.0;
                fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                return;
            }

            if (auto* pl = utils::get<PlayLayer>(); pl && (pl->m_hasCompletedLevel || pl->m_levelEndAnimationStarted)) {
                fields->m_hasPrev = false;
                fields->m_accum = 0.0;
                fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                return;
            }

            fields->m_p1TruePos = m_player1->getPosition();
            fields->m_p2TruePos = m_player2 ? m_player2->getPosition() : cocos2d::CCPoint{0.f, 0.f};

            double tps = config::get<"global.tpsbypass.toggle", bool>(false)
                ? config::get<"global.tpsbypass", double>(240.0)
                : 240.0;
            if (!std::isfinite(tps) || tps <= 0.0) tps = 240.0;

            // TPS Bypass caps time warp at 1.0 when deriving its physics step.
            // Use the identical step size so the visual remainder stays in phase.
            auto timeWarp = std::min(m_gameState.m_timeWarp, 1.f);
            if (!std::isfinite(timeWarp) || timeWarp <= 0.f) {
                fields->m_hasPrev = false;
                fields->m_accum = 0.0;
                return;
            }
            double spt = static_cast<double>(timeWarp) / tps;
            if (!std::isfinite(spt) || spt <= 0.0) {
                fields->m_hasPrev = false;
                fields->m_accum = 0.0;
                return;
            }

            // Match GD's getModifiedDelta rounding so m_accum tracks the exact sub-tick phase
            fields->m_accum += static_cast<double>(dt);
            double steps = std::round(fields->m_accum / spt);
            if (!std::isfinite(steps) || steps < 0.0 || steps > 64.0) {
                fields->m_accum = 0.0;
                fields->m_hasPrev = false;
                fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                return;
            }
            fields->m_accum -= steps * spt;

            if (!fields->m_hasPrev) {
                fields->m_hasPrev = true;
                return;
            }

            float dx1 = fields->m_p1TruePos.x - prevP1.x;
            float dy1 = fields->m_p1TruePos.y - prevP1.y;
            if (std::abs(dx1) > 60.f || std::abs(dy1) > 60.f) {
                fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                fields->m_hasPrev = false;
                return;
            }

            if (steps >= 1.0) {
                float invSteps = static_cast<float>(1.0 / steps);
                fields->m_p1StepVel = cocos2d::CCPoint{dx1 * invSteps, dy1 * invSteps};
                if (m_player2 && !m_player2->m_isDead) {
                    float dx2 = fields->m_p2TruePos.x - prevP2.x;
                    float dy2 = fields->m_p2TruePos.y - prevP2.y;
                    if (std::isfinite(dx2) && std::isfinite(dy2) && std::abs(dx2) <= 60.f && std::abs(dy2) <= 60.f)
                        fields->m_p2StepVel = cocos2d::CCPoint{dx2 * invSteps, dy2 * invSteps};
                    else
                        fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                } else {
                    fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
                }
            }

            // Round-to-nearest can leave a negative remainder; rendering a
            // backward prediction makes the icon visibly snap at low FPS.
            // Extrapolate only forward from the latest completed simulation step.
            float frac = static_cast<float>(std::clamp(fields->m_accum / spt, 0.0, 0.999));
            // CCNode::setPosition changes only the rendered node transform;
            // PlayerObject::setPosition also updates Geometry Dash's internal
            // physics position and lets this prediction leak into gameplay.
            m_player1->CCNode::setPosition({
                fields->m_p1TruePos.x + fields->m_p1StepVel.x * frac,
                fields->m_p1TruePos.y + fields->m_p1StepVel.y * frac
            });
            if (m_player2 && !m_player2->m_isDead) {
                m_player2->CCNode::setPosition({
                    fields->m_p2TruePos.x + fields->m_p2StepVel.x * frac,
                    fields->m_p2TruePos.y + fields->m_p2StepVel.y * frac
                });
            }
            fields->m_extrapolated = true;
        }
    };

    class $modify(FrameExtrapolationPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("global.frame-extrapolation")

        void resetLevel() override {
            auto* gjbgl = reinterpret_cast<FrameExtrapolationGJBGLHook*>(this);
            auto* fields = gjbgl->m_fields.self();
            if (fields->m_extrapolated) {
                if (m_player1) m_player1->CCNode::setPosition(fields->m_p1TruePos);
                if (m_player2) m_player2->CCNode::setPosition(fields->m_p2TruePos);
            }
            fields->m_extrapolated = false;
            fields->m_hasPrev = false;
            fields->m_accum = 0.0;
            fields->m_p1StepVel = cocos2d::CCPoint{0.f, 0.f};
            fields->m_p2StepVel = cocos2d::CCPoint{0.f, 0.f};
            PlayLayer::resetLevel();
        }
    };
}
