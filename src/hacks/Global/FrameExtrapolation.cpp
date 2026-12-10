#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <utils.hpp>

#include <Geode/binding/GJGroundLayer.hpp>
#include <Geode/binding/GJMGLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <vector>

// How Frame Extrapolation works
// -----------------------------
// Physics runs at a fixed tick rate (240 TPS by default). When the screen
// refreshes faster than that, or just out of step with it, some frames get
// two ticks of movement and others get none, so the level judders even at
// a very high FPS.
//
// Geometry Dash already tracks how much real time it has not simulated yet
// (the "pending" remainder). Right before a frame is drawn we push the player
// and the camera forward by that remainder, draw, then put everything back
// exactly as it was. Physics never sees the predicted values; it is a purely
// visual pass, which is the behaviour Mega Hack describes for its option.
//
// The old version only moved the icon during update and clamped half of
// every tick away. The camera, ground and background still moved in
// tick-sized jumps, so it looked like random speed changes instead of
// smooth motion.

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
        // A single tick at normal speed moves the icon roughly 1-3 units.
        // Anything far bigger is a teleport, respawn or portal snap, and
        // continuing that "velocity" would fling the icon across the screen.
        constexpr float kMaxUnitsPerTick = 60.f;

        bool cbfExtrapolateOwnsRendering() {
            // CBF Extrapolate runs its own render-time predictor. Two
            // predictors stacked on top of each other double the offset.
            return config::get<bool>("square3ang.cbfextrapolate.toggle", false);
        }

        // GJGameState has to be restored after the camera pass, but it also
        // holds big containers (tweens, trigger state) we must never copy each
        // frame. updateCamera only writes plain fields, so we snapshot the raw
        // bytes and copy back everything except the container members.
        struct ByteRange { size_t begin; size_t end; };

        template <class F>
        void forEachGameStateContainer(F&& f) {
            f(&GJGameState::m_spawnChannelRelated0);
            f(&GJGameState::m_spawnChannelRelated1);
            f(&GJGameState::m_tweenActions);
            f(&GJGameState::m_gameObjectPhysics);
            f(&GJGameState::m_unkVecFloat1);
            f(&GJGameState::m_activatedObjectIDs);
            f(&GJGameState::m_stateObjects);
            f(&GJGameState::m_unkMapPairGJGameEventIntVectorEventTriggerInstance);
            f(&GJGameState::m_unkMapPairGJGameEventIntInt);
            f(&GJGameState::m_enterEffectInstanceVectors);
            f(&GJGameState::m_exitEffectInstanceVectors);
            f(&GJGameState::m_enterChannelMap);
            f(&GJGameState::m_exitChannelMap);
            f(&GJGameState::m_moveEffectInstances);
            f(&GJGameState::m_rotateEffectInstances);
            f(&GJGameState::m_scaleEffectInstances);
            f(&GJGameState::m_fadeEffectInstances);
            f(&GJGameState::m_tintEffectInstances);
            f(&GJGameState::m_unsortedAreaEffects);
            f(&GJGameState::m_advanceFollowInstances);
            f(&GJGameState::m_dynamicMoveActions);
            f(&GJGameState::m_dynamicRotateActions);
            f(&GJGameState::m_unkUMap8);
            f(&GJGameState::m_proximityVolumeRelated);
            f(&GJGameState::m_songChannelStates);
            f(&GJGameState::m_songTriggerStateVectors);
            f(&GJGameState::m_sfxTriggerStates);
        }

        // The plain-data stretches between the containers, worked out once.
        std::vector<ByteRange> const& plainGameStateRanges(GJGameState const& state) {
            static std::vector<ByteRange> ranges = [&state] {
                auto const* base = reinterpret_cast<std::byte const*>(&state);
                std::vector<ByteRange> containers;
                forEachGameStateContainer([&](auto member) {
                    auto const* field = reinterpret_cast<std::byte const*>(&(state.*member));
                    auto const begin = static_cast<size_t>(field - base);
                    containers.push_back({begin, begin + sizeof(state.*member)});
                });
                std::sort(containers.begin(), containers.end(),
                    [](ByteRange const& a, ByteRange const& b) { return a.begin < b.begin; });

                std::vector<ByteRange> plain;
                size_t cursor = 0;
                for (auto const& c : containers) {
                    if (c.begin > cursor) plain.push_back({cursor, c.begin});
                    cursor = std::max(cursor, c.end);
                }
                if (cursor < sizeof(GJGameState)) plain.push_back({cursor, sizeof(GJGameState)});
                return plain;
            }();
            return ranges;
        }

        struct SavedNode {
            cocos2d::CCNode* node;
            cocos2d::CCPoint position;
            float rotation;
            float scaleX;
            float scaleY;
            bool visible;
            bool hasOpacity;
            GLubyte opacity;
        };

        void saveNodeTree(cocos2d::CCNode* node, std::vector<SavedNode>& out) {
            if (!node) return;
            GLubyte opacity = 255;
            bool hasOpacity = false;
            if (auto* rgba = dynamic_cast<cocos2d::CCRGBAProtocol*>(node)) {
                opacity = rgba->getOpacity();
                hasOpacity = true;
            }
            // Hold a reference so nothing that runs inside visit can free a
            // node we still have to put back.
            node->retain();
            out.push_back({
                node, node->getPosition(), node->getRotation(),
                node->getScaleX(), node->getScaleY(), node->isVisible(),
                hasOpacity, opacity
            });
            if (auto* children = node->getChildren()) {
                for (auto* child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children))
                    saveNodeTree(child, out);
            }
        }

        void restoreNodes(std::vector<SavedNode>& saved) {
            for (auto& s : saved) {
                s.node->setPosition(s.position);
                s.node->setRotation(s.rotation);
                s.node->setScaleX(s.scaleX);
                s.node->setScaleY(s.scaleY);
                s.node->setVisible(s.visible);
                if (s.hasOpacity) {
                    if (auto* rgba = dynamic_cast<cocos2d::CCRGBAProtocol*>(s.node))
                        rgba->setOpacity(s.opacity);
                }
                s.node->release();
            }
            saved.clear(); // keeps capacity, so no allocation next frame
        }

        struct GroundFields {
            float offset = 0.f;
            float unk = 0.f;
            bool showGround = false;
            bool showGround1 = false;
            bool showGround2 = false;
            bool cameraRotated = false;
        };

        GroundFields saveGround(GJGroundLayer* ground) {
            GroundFields g;
            if (!ground) return g;
            g.offset = ground->m_ground1Offset;
            g.unk = ground->m_unk1cc;
            g.showGround = ground->m_showGround;
            g.showGround1 = ground->m_showGround1;
            g.showGround2 = ground->m_showGround2;
            g.cameraRotated = ground->m_cameraRotated;
            return g;
        }

        void restoreGround(GJGroundLayer* ground, GroundFields const& g) {
            if (!ground) return;
            ground->m_ground1Offset = g.offset;
            ground->m_unk1cc = g.unk;
            ground->m_showGround = g.showGround;
            ground->m_showGround1 = g.showGround1;
            ground->m_showGround2 = g.showGround2;
            ground->m_cameraRotated = g.cameraRotated;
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
            // Movement of each icon per physics tick, measured from real ticks.
            cocos2d::CCPoint p1PerTick{};
            cocos2d::CCPoint p2PerTick{};
            bool hasVelocity = false;

            // Scratch space reused every frame.
            std::array<std::byte, sizeof(GJGameState)> gameStateBytes{};
            std::vector<SavedNode> savedNodes;
        };

        void forgetVelocity() {
            auto* fields = m_fields.self();
            fields->hasVelocity = false;
            fields->p1PerTick = cocos2d::CCPoint{0.f, 0.f};
            fields->p2PerTick = cocos2d::CCPoint{0.f, 0.f};
        }

        bool isActivePlayLayer() {
            auto* pl = utils::get<PlayLayer>();
            return pl && static_cast<GJBaseGameLayer*>(pl) == this;
        }

        void update(float dt) override {
            if (!isActivePlayLayer() || !config::get<bool>("global.frame-extrapolation", false) ||
                cbfExtrapolateOwnsRendering()) {
                forgetVelocity();
                GJBaseGameLayer::update(dt);
                return;
            }

            auto const p1Before = m_player1 ? m_player1->getPosition() : cocos2d::CCPoint{};
            auto const p2Before = m_player2 ? m_player2->getPosition() : cocos2d::CCPoint{};
            double const pendingBefore = getPendingPhysicsTime(this);

            GJBaseGameLayer::update(dt);

            if (!m_player1 || m_player1->m_isDead || m_playerDied) {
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
            if (ticks < 1.0) return;

            auto* fields = m_fields.self();
            auto const inv = static_cast<float>(1.0 / ticks);
            auto const p1Now = m_player1->getPosition();
            cocos2d::CCPoint const p1Step{(p1Now.x - p1Before.x) * inv, (p1Now.y - p1Before.y) * inv};
            if (!std::isfinite(p1Step.x) || !std::isfinite(p1Step.y) ||
                std::abs(p1Step.x) > kMaxUnitsPerTick || std::abs(p1Step.y) > kMaxUnitsPerTick) {
                forgetVelocity();
                return;
            }
            fields->p1PerTick = p1Step;

            fields->p2PerTick = cocos2d::CCPoint{0.f, 0.f};
            if (m_player2 && m_gameState.m_isDualMode && !m_player2->m_isDead) {
                auto const p2Now = m_player2->getPosition();
                cocos2d::CCPoint const p2Step{(p2Now.x - p2Before.x) * inv, (p2Now.y - p2Before.y) * inv};
                if (std::isfinite(p2Step.x) && std::isfinite(p2Step.y) &&
                    std::abs(p2Step.x) <= kMaxUnitsPerTick && std::abs(p2Step.y) <= kMaxUnitsPerTick)
                    fields->p2PerTick = p2Step;
            }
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
            if (m_gameState.m_isFlipping) return false;
            return m_objectLayer != nullptr;
        }

        void visit() override {
            if (!shouldExtrapolateFrame()) {
                GJBaseGameLayer::visit();
                return;
            }

            double const timestep = getPhysicsTimestep(this);
            double const pending = getPendingPhysicsTime(this);
            // Rounded stepping leaves the simulation up to half a tick ahead
            // of or behind real time. Adding half a tick keeps the prediction
            // between 0 and 1 tick ahead and, importantly, steady from frame
            // to frame, which is what makes the motion look smooth.
            double const aheadSeconds = pending + 0.5 * timestep;
            if (!std::isfinite(aheadSeconds) || timestep <= 0.0) {
                GJBaseGameLayer::visit();
                return;
            }
            float const ticksAhead = static_cast<float>(std::clamp(aheadSeconds / timestep, 0.0, 1.5));
            if (ticksAhead <= 0.001f) {
                GJBaseGameLayer::visit();
                return;
            }

            auto* fields = m_fields.self();

            // 1. Players: node position and the physics copy updateCamera reads.
            auto const p1Node = m_player1->getPosition();
            auto const p1Physics = m_player1->m_position;
            cocos2d::CCPoint const p1Offset{fields->p1PerTick.x * ticksAhead, fields->p1PerTick.y * ticksAhead};
            m_player1->CCNode::setPosition(p1Node + p1Offset);
            m_player1->m_position = p1Physics + p1Offset;

            bool const moveP2 = m_player2 && m_gameState.m_isDualMode && !m_player2->m_isDead;
            cocos2d::CCPoint p2Node{}, p2Physics{};
            if (moveP2) {
                p2Node = m_player2->getPosition();
                p2Physics = m_player2->m_position;
                cocos2d::CCPoint const p2Offset{fields->p2PerTick.x * ticksAhead, fields->p2PerTick.y * ticksAhead};
                m_player2->CCNode::setPosition(p2Node + p2Offset);
                m_player2->m_position = p2Physics + p2Offset;
            }

            // 2. Everything the camera pass moves or writes.
            std::memcpy(fields->gameStateBytes.data(), &m_gameState, sizeof(GJGameState));
            float const cameraFlip = m_cameraFlip;
            float const cameraWidthOffset = m_cameraWidthOffset;
            float const cameraHeightOffset = m_cameraHeightOffset;
            float const cameraUnzoomedHeightOffset = m_cameraUnzoomedHeightOffset;
            float const targetCameraHeightOffset = m_targetCameraHeightOffset;
            bool const calculateTargetHeightOffset = m_calculateTargetHeightOffset;
            bool const staticCameraShake = m_staticCameraShake;
            bool const skipCameraShake = m_skipCameraShake;
            float const cameraWidth = m_cameraWidth;
            float const cameraHeight = m_cameraHeight;
            float const cameraUnzoomedX = m_cameraUnzoomedX;
            float const halfCameraWidth = m_halfCameraWidth;
            float const unk31f8 = m_unk31f8;
            bool const unk322a = m_unk322a;
            auto const ground1 = saveGround(m_groundLayer);
            auto const ground2 = saveGround(m_groundLayer2);

            fields->savedNodes.clear();
            // Layers are saved shallowly except the ground and middleground,
            // whose individual tiles are what the camera scrolls.
            auto saveShallow = [&](cocos2d::CCNode* node) {
                if (!node) return;
                node->retain();
                fields->savedNodes.push_back({
                    node, node->getPosition(), node->getRotation(),
                    node->getScaleX(), node->getScaleY(), node->isVisible(), false, 255
                });
            };
            saveShallow(m_objectLayer);
            saveShallow(m_inShaderObjectLayer);
            saveShallow(m_aboveShaderObjectLayer);
            saveShallow(m_background);
            saveNodeTree(m_groundLayer, fields->savedNodes);
            saveNodeTree(m_groundLayer2, fields->savedNodes);
            saveNodeTree(m_middleground, fields->savedNodes);

            // 3. Let the game place the camera for the predicted moment, draw.
            this->updateCamera(static_cast<float>(aheadSeconds));
            GJBaseGameLayer::visit();

            // 4. Put every value back so the next physics tick is untouched.
            restoreNodes(fields->savedNodes);
            restoreGround(m_groundLayer, ground1);
            restoreGround(m_groundLayer2, ground2);
            m_cameraFlip = cameraFlip;
            m_cameraWidthOffset = cameraWidthOffset;
            m_cameraHeightOffset = cameraHeightOffset;
            m_cameraUnzoomedHeightOffset = cameraUnzoomedHeightOffset;
            m_targetCameraHeightOffset = targetCameraHeightOffset;
            m_calculateTargetHeightOffset = calculateTargetHeightOffset;
            m_staticCameraShake = staticCameraShake;
            m_skipCameraShake = skipCameraShake;
            m_cameraWidth = cameraWidth;
            m_cameraHeight = cameraHeight;
            m_cameraUnzoomedX = cameraUnzoomedX;
            m_halfCameraWidth = halfCameraWidth;
            m_unk31f8 = unk31f8;
            m_unk322a = unk322a;

            auto* live = reinterpret_cast<std::byte*>(&m_gameState);
            for (auto const& range : plainGameStateRanges(m_gameState)) {
                std::memcpy(live + range.begin, fields->gameStateBytes.data() + range.begin, range.end - range.begin);
            }

            m_player1->CCNode::setPosition(p1Node);
            m_player1->m_position = p1Physics;
            if (moveP2) {
                m_player2->CCNode::setPosition(p2Node);
                m_player2->m_position = p2Physics;
            }
        }
    };

    class $modify(FrameExtrapolationPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("global.frame-extrapolation")

        void resetLevel() override {
            // A respawn is a jump in position; never carry the old velocity
            // into the first frames of the new attempt.
            auto* fields = reinterpret_cast<FrameExtrapolationGJBGLHook*>(this)->m_fields.self();
            fields->hasVelocity = false;
            fields->p1PerTick = cocos2d::CCPoint{0.f, 0.f};
            fields->p2PerTick = cocos2d::CCPoint{0.f, 0.f};
            PlayLayer::resetLevel();
        }
    };
}
