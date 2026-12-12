#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <utils.hpp>

#include <Geode/binding/GJGroundLayer.hpp>
#include <Geode/binding/GJMGLayer.hpp>
#include <Geode/binding/HardStreak.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <array>
#include <cmath>
#include <vector>

// How Frame Extrapolation works
// -----------------------------
// Physics runs at a fixed tick rate (240 TPS by default). When the screen
// refreshes faster than that, or just out of step with it, some frames get two
// ticks of movement and others get none, so the level judders even at a very
// high FPS.
//
// Geometry Dash keeps track of the real time it has not simulated yet. That
// remainder is always between -0.5 and +0.5 ticks, because the game rounds to
// the nearest tick. While a frame is drawn, the icons and the camera are moved
// by exactly that fraction of their last tick of movement, then put back.
// Physics never sees it.
//
// What changed from the previous version, which stuttered:
//  - It called GD's updateCamera() again for every drawn frame. That function
//    eases the camera and is meant to run once per physics step, so extra calls
//    made the camera wander. Camera nodes are now moved linearly like the icons.
//  - It always predicted up to a full tick ahead, so icons dipped into the
//    floor on every landing. The signed remainder halves that distance, and a
//    grounded icon is never pushed vertically.
//  - It walked and saved the whole ground/middleground tree every frame. The
//    node list is now built once, and nodes that don't move cost nothing.

namespace reverb::hacks::Global {
    // Both live in TPSBypass.cpp, where the Physics Bypass accumulator is.
    double getPendingPhysicsTime(GJBaseGameLayer* layer);
    double getPhysicsTimestep(GJBaseGameLayer* layer);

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

    namespace {
        // Faster than anything moves in normal play (4x speed is about 580
        // units/s). Anything above is a teleport, a respawn, a camera snap or
        // a ground tile wrapping around, and must not be treated as motion.
        constexpr double MAX_SPEED = 2400.0;   // units per second
        constexpr double MAX_SPIN = 1800.0;    // degrees per second
        constexpr double MAX_ZOOM = 8.0;       // scale per second

        struct Pose {
            cocos2d::CCPoint position{};
            float rotation = 0.f;
            float scaleX = 1.f;
            float scaleY = 1.f;
        };

        Pose readPose(cocos2d::CCNode* node) {
            // CCNode:: on purpose: PlayerObject and the sprites override these
            // with versions that have gameplay or batching side effects.
            return {
                node->CCNode::getPosition(), node->CCNode::getRotation(),
                node->CCNode::getScaleX(), node->CCNode::getScaleY()
            };
        }

        struct Tracked {
            geode::Ref<cocos2d::CCNode> node;
            Pose before;             // pose before this frame's physics
            Pose perTick;            // movement per physics tick
            Pose drawn;              // real pose, saved while drawing
            bool tiled = false;      // scrolls by wrapping around
            bool moving = false;
            bool applied = false;
        };

        bool cbfExtrapolateOwnsRendering() {
            // CBF Extrapolate runs its own render-time predictor. Two
            // predictors stacked on top of each other double the offset.
            // getTemp: CBFToggle.cpp mirrors the mod's switch there. Reading the
            // saved config always said "off", so both ran at the same time.
            return config::getTemp<bool>("square3ang.cbfextrapolate.toggle", false);
        }
    }

    class $modify(FrameExtrapolationGJBGLHook, GJBaseGameLayer) {
        static void onModify(auto& self) {
            hack::safeHooksAll(self.m_hooks);
            if (!geode::Loader::get()->isPatchless()) {
                hack::setupTogglesAll("global.frame-extrapolation", self.m_hooks);
            }
            // Outside Physics Bypass, so we can read its remainder before and
            // after the physics steps of this frame.
            if (auto hook = self.getHook("GJBaseGameLayer::update")) {
                hook.unwrap()->setPriority(-20);
            }
            // Innermost visit: other mods' draw hooks see the real state, and
            // only the actual draw sees the predicted one.
            if (auto hook = self.getHook("GJBaseGameLayer::visit")) {
                hook.unwrap()->setPriority(99999990);
            }
        }

        struct Fields {
            std::vector<Tracked> nodes;
            // Which layers the list above was built from. GD swaps the ground
            // and background objects when a level changes their art.
            std::array<cocos2d::CCNode*, 12> roots{};
            bool hasVelocity = false;
        };

        std::array<cocos2d::CCNode*, 12> currentRoots() {
            return {
                m_player1, m_player2,
                m_objectParent, m_inShaderParent, m_aboveShaderParent,
                m_objectLayer, m_inShaderObjectLayer, m_aboveShaderObjectLayer,
                m_background, m_groundLayer, m_groundLayer2, m_middleground
            };
        }

        void track(cocos2d::CCNode* node, bool tiled, bool withChildren) {
            if (!node) return;
            auto& nodes = m_fields->nodes;
            for (auto const& known : nodes) {
                if (known.node.data() == node) return;
            }
            Tracked entry;
            entry.node = node;
            entry.tiled = tiled;
            nodes.push_back(std::move(entry));
            if (!withChildren) return;
            if (auto* children = node->getChildren()) {
                for (auto* child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children))
                    track(child, tiled, true);
            }
        }

        void refreshNodeList() {
            auto* fields = m_fields.self();
            auto const roots = currentRoots();
            if (roots == fields->roots && !fields->nodes.empty()) return;

            fields->roots = roots;
            fields->nodes.clear();
            fields->hasVelocity = false;
            // Players stay first: the code below gives them special treatment.
            for (size_t i = 0; i < roots.size(); ++i) {
                bool const isPlayer = i < 2;
                bool const isScrollingArt = i >= 8;
                track(roots[i], isScrollingArt, !isPlayer && isScrollingArt);
            }
        }

        void forgetVelocity() {
            auto* fields = m_fields.self();
            fields->hasVelocity = false;
            for (auto& entry : fields->nodes) entry.moving = false;
        }

        bool isActivePlayLayer() {
            auto* pl = utils::get<PlayLayer>();
            return pl && static_cast<GJBaseGameLayer*>(pl) == this;
        }

        void measure(Tracked& entry, float inv, double timestep) {
            auto const now = readPose(entry.node.data());
            auto const& old = entry.before;
            Pose const step{
                {(now.position.x - old.position.x) * inv, (now.position.y - old.position.y) * inv},
                (now.rotation - old.rotation) * inv,
                (now.scaleX - old.scaleX) * inv,
                (now.scaleY - old.scaleY) * inv
            };

            auto const maxMove = static_cast<float>(MAX_SPEED * timestep);
            auto const within = [](float value, float limit) {
                return std::isfinite(value) && std::abs(value) <= limit;
            };
            if (!within(step.position.x, maxMove) || !within(step.position.y, maxMove)) {
                // A tile that wrapped is still scrolling at its old speed.
                // Everything else really did jump, so draw it where it is.
                if (!entry.tiled) entry.moving = false;
                return;
            }

            entry.perTick = step;
            // Rotation wraps at 360 and icons snap when they land; skip those.
            if (!within(step.rotation, static_cast<float>(MAX_SPIN * timestep))) entry.perTick.rotation = 0.f;
            // Mirrored scale flips sign in one tick, which is not a zoom.
            auto const maxZoom = static_cast<float>(MAX_ZOOM * timestep);
            if (!within(step.scaleX, maxZoom)) entry.perTick.scaleX = 0.f;
            if (!within(step.scaleY, maxZoom)) entry.perTick.scaleY = 0.f;

            auto const& v = entry.perTick;
            entry.moving = v.position.x != 0.f || v.position.y != 0.f || v.rotation != 0.f ||
                v.scaleX != 0.f || v.scaleY != 0.f;
        }

        void update(float dt) override {
            if (!isActivePlayLayer() || !config::get<bool>("global.frame-extrapolation", false) ||
                cbfExtrapolateOwnsRendering()) {
                forgetVelocity();
                GJBaseGameLayer::update(dt);
                return;
            }

            refreshNodeList();
            auto* fields = m_fields.self();
            double const pendingBefore = getPendingPhysicsTime(this);
            // A tick runs once half of one is due. Above 240 FPS most frames
            // have none, and then nothing moves and nothing needs measuring.
            bool const mayTick = pendingBefore + static_cast<double>(dt) > getPhysicsTimestep(this) * 0.45;
            if (mayTick) {
                for (auto& entry : fields->nodes) entry.before = readPose(entry.node.data());
            }

            GJBaseGameLayer::update(dt);

            if (!m_player1 || m_player1->m_isDead || m_playerDied || currentRoots() != fields->roots) {
                forgetVelocity();
                return;
            }

            // Ticks that actually ran this frame: time that came in minus time
            // still waiting. Rounded because the inputs are floats.
            double const timestep = getPhysicsTimestep(this);
            double const pendingAfter = getPendingPhysicsTime(this);
            double const ticks = std::round((pendingBefore + static_cast<double>(dt) - pendingAfter) / timestep);
            if (!std::isfinite(ticks) || ticks < 0.0 || ticks > 480.0) {
                forgetVelocity();
                return;
            }
            // No tick this frame (FPS above TPS): keep the last measurement.
            if (ticks < 1.0 || !mayTick) return;

            auto const inv = static_cast<float>(1.0 / ticks);
            for (auto& entry : fields->nodes) measure(entry, inv, timestep);
            fields->hasVelocity = true;
        }

        bool shouldExtrapolateFrame() {
            auto* fields = m_fields.self();
            if (!fields->hasVelocity) return false;
            if (!config::get<bool>("global.frame-extrapolation", false) || cbfExtrapolateOwnsRendering()) return false;
            auto* pl = utils::get<PlayLayer>();
            if (!pl || static_cast<GJBaseGameLayer*>(pl) != this) return false;
            if (pl->m_isPaused || pl->m_hasCompletedLevel || pl->m_levelEndAnimationStarted) return false;
            if (!m_started || m_playerDied || m_resumeTimer > 0) return false;
            if (!m_player1 || m_player1->m_isDead) return false;
            // The level-flip animation drives the camera itself.
            return !m_gameState.m_isFlipping;
        }

        // The wave trail is a mesh whose last point is the icon. Rebuild it with
        // the predicted point, or the line ends short of the icon it follows.
        static void drawWaveHeadAt(PlayerObject* player, cocos2d::CCPoint const& point) {
            auto const saved = player->m_waveTrail->m_currentPoint;
            player->m_waveTrail->m_currentPoint = point;
            player->m_waveTrail->updateStroke(0.f);
            player->m_waveTrail->m_currentPoint = saved;
        }

        void visit() override {
            double const timestep = getPhysicsTimestep(this);
            auto const ahead = static_cast<float>(getPendingPhysicsTime(this) / timestep);
            if (!shouldExtrapolateFrame() || !std::isfinite(ahead) || std::abs(ahead) < 0.001f || std::abs(ahead) > 1.f) {
                GJBaseGameLayer::visit();
                return;
            }

            auto& nodes = m_fields->nodes;
            for (auto& entry : nodes) {
                entry.applied = entry.moving;
                if (!entry.applied) continue;
                auto* node = entry.node.data();
                entry.drawn = readPose(node);

                auto move = entry.perTick;
                // Landing tick: the icon is already resting on the block, so
                // carrying its fall speed forward would sink it into the floor.
                if (ahead > 0.f && (node == m_player1 || node == m_player2)) {
                    auto* player = static_cast<PlayerObject*>(node);
                    if (player->m_isOnGround && !player->m_isOnSlope) move.position.y = 0.f;
                }

                if (move.position.x != 0.f || move.position.y != 0.f) {
                    auto const offset = move.position * ahead;
                    node->CCNode::setPosition(entry.drawn.position + offset);
                    if (node == m_player1 || node == m_player2) {
                        auto* player = static_cast<PlayerObject*>(node);
                        if (player->m_isDart && player->m_waveTrail && player->m_waveTrail->m_drawStreak)
                            drawWaveHeadAt(player, player->m_waveTrail->m_currentPoint + offset);
                    }
                }
                if (move.rotation != 0.f) node->CCNode::setRotation(entry.drawn.rotation + move.rotation * ahead);
                if (move.scaleX != 0.f) node->CCNode::setScaleX(entry.drawn.scaleX + move.scaleX * ahead);
                if (move.scaleY != 0.f) node->CCNode::setScaleY(entry.drawn.scaleY + move.scaleY * ahead);
            }

            GJBaseGameLayer::visit();

            for (auto& entry : nodes) {
                if (!entry.applied) continue;
                auto* node = entry.node.data();
                node->CCNode::setPosition(entry.drawn.position);
                // setRotation writes both axes, so only undo it if we set it:
                // a skewed node must keep its separate X/Y rotation.
                if (entry.perTick.rotation != 0.f) node->CCNode::setRotation(entry.drawn.rotation);
                if (entry.perTick.scaleX != 0.f) node->CCNode::setScaleX(entry.drawn.scaleX);
                if (entry.perTick.scaleY != 0.f) node->CCNode::setScaleY(entry.drawn.scaleY);
            }
        }
    };

    class $modify(FrameExtrapolationPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("global.frame-extrapolation")

        void resetLevel() override {
            // A respawn is a jump in position; never carry the old velocity
            // into the first frames of the new attempt.
            reinterpret_cast<FrameExtrapolationGJBGLHook*>(this)->forgetVelocity();
            PlayLayer::resetLevel();
        }
    };
}
