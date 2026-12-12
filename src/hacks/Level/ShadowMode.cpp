#include "DecorativeObjectIDs.hpp"

#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <utils.hpp>

#include <Geode/binding/EnhancedGameObject.hpp>
#include <Geode/binding/GJGradientLayer.hpp>
#include <Geode/binding/GJGroundLayer.hpp>
#include <Geode/binding/GJMGLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/ShaderLayer.hpp>

#include <algorithm>
#include <limits>
#include <map>
#include <unordered_map>
#include <vector>

// How Shadow Mode works
// ---------------------
// Every frame GD builds a list of the objects on screen, then colours, fades,
// animates and draws each one. Shadow Mode takes decoration out of that list
// before any of that happens, so a decoration object costs next to nothing, and
// answers "black" when GD asks what colour the remaining objects should be.
//
// The previous version hooked setColor on every sprite in the game and walked
// each sprite's parents to find out what it belonged to. That made heavy levels
// slower, which is the opposite of what the mode is for.
//
// Movement that is only for show stops too: objects no longer fly or fade in at
// the screen edge, and saws no longer spin. They are drawn at the spot where
// they can be touched. Objects moved by triggers still move, because their
// hitbox moves with them.
//
// The level itself is never changed: collisions, triggers, groups and the
// level's length are the same with the mode on or off.
//
// m_activeObjects is the list GD draws from. m_visibleObjects, despite its
// name, only holds a few objects that belong to linked groups.

namespace reverb::hacks::Level {
    namespace {
        constexpr cocos2d::ccColor3B BLACK{0, 0, 0};
        constexpr cocos2d::ccColor3B GRAY{128, 128, 128};

        // Refreshed once per frame by the active PlayLayer, so the per-object
        // hooks below cost one bool check.
        bool s_active = false;
        bool s_keepCueColors = false;

        GameObjectType shadowType(GameObject const* object) {
            // Objects set to "No Touch" become Decoration at runtime but keep
            // their real category here.
            return object->m_objectType == GameObjectType::Decoration &&
                    object->m_savedObjectType != GameObjectType::Decoration
                ? object->m_savedObjectType
                : object->m_objectType;
        }

        // Orbs, pads and portals: the things the player reacts to.
        bool isCue(GameObject const* object) {
            switch (shadowType(object)) {
                case GameObjectType::InverseGravityPortal:
                case GameObjectType::NormalGravityPortal:
                case GameObjectType::GravityTogglePortal:
                case GameObjectType::ShipPortal:
                case GameObjectType::CubePortal:
                case GameObjectType::BallPortal:
                case GameObjectType::UfoPortal:
                case GameObjectType::WavePortal:
                case GameObjectType::RobotPortal:
                case GameObjectType::SpiderPortal:
                case GameObjectType::SwingPortal:
                case GameObjectType::InverseMirrorPortal:
                case GameObjectType::NormalMirrorPortal:
                case GameObjectType::RegularSizePortal:
                case GameObjectType::MiniSizePortal:
                case GameObjectType::DualPortal:
                case GameObjectType::SoloPortal:
                case GameObjectType::TeleportPortal:
                case GameObjectType::YellowJumpPad:
                case GameObjectType::PinkJumpPad:
                case GameObjectType::RedJumpPad:
                case GameObjectType::GravityPad:
                case GameObjectType::SpiderPad:
                case GameObjectType::YellowJumpRing:
                case GameObjectType::PinkJumpRing:
                case GameObjectType::RedJumpRing:
                case GameObjectType::GravityRing:
                case GameObjectType::GreenRing:
                case GameObjectType::DropRing:
                case GameObjectType::CustomRing:
                case GameObjectType::DashRing:
                case GameObjectType::GravityDashRing:
                case GameObjectType::SpiderOrb:
                case GameObjectType::TeleportOrb:
                    return true;
                default:
                    break;
            }
            switch (object->m_objectID) {
                // Speed portals are stored as modifiers, not portals.
                case 200: case 201: case 202: case 203: case 1334:
                    return true;
                default:
                    return false;
            }
        }

        constexpr int CHECKPOINT = 44;

        bool isDecoration(GameObject const* object) {
            if (object->m_isTrigger || object->m_isStartPos) return false;
            switch (object->m_objectID) {
                // Filed as decoration by GD, but the player needs to see them:
                // checkpoints, the level-start marker and both teleport ends.
                case 38: case CHECKPOINT: case 747: case 749:
                    return false;
                default:
                    break;
            }
            // A "No Touch" spike or block can't affect the player, so it is
            // decoration whatever it looks like. Anything that can be touched
            // stays visible, even if the creator marked it as high detail.
            return object->m_isNoTouch || object->m_objectType == GameObjectType::Decoration ||
                s_decoIDs.contains(object->m_objectID);
        }

        bool shouldBlacken(GameObject const* object) {
            return s_active && object->m_objectID != CHECKPOINT && !(s_keepCueColors && isCue(object));
        }
    }

    class $hack(ShadowMode) {
        void init() override {
            // Migrate the earlier nested option without losing the user's choice.
            auto const oldValue = config::get<bool>("level.layoutmode.shadowmode", false);
            config::setIfEmpty("level.shadowmode", oldValue);
            config::set("level.layoutmode.shadowmode", false);
            config::setIfEmpty("level.shadowmode.keep-cues", false);

            reverb::ui::MenuTab::find("tab.level")
                ->addToggle("level.shadowmode")
                ->setDescription()
                ->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addToggle("level.shadowmode.keep-cues")->setDescription();
                });
        }

        [[nodiscard]] const char* getId() const override { return "Shadow Mode"; }
        [[nodiscard]] bool isCheating() const override {
            return config::get<bool>("level.shadowmode", false);
        }
    };

    REGISTER_HACK(ShadowMode)

    // GD calls these for every visible object on every frame. A hook costs time
    // even when it does nothing, so they only exist while the mode is on.
    class $modify(ShadowModeGameObjectHook, GameObject) {
        ADD_HOOKS_DELEGATE("level.shadowmode")

        cocos2d::ccColor3B const& colorForMode(int id, bool mainColor) {
            if (shouldBlacken(this)) return BLACK;
            return GameObject::colorForMode(id, mainColor);
        }

        bool shouldBlendColor(GJSpriteColor* color, bool mainColor) {
            // Additive blending adds the sprite's colour to what is behind it,
            // so a black sprite would be invisible.
            if (shouldBlacken(this)) return false;
            return GameObject::shouldBlendColor(color, mainColor);
        }

        void setGlowColor(cocos2d::ccColor3B const& color) override {
            GameObject::setGlowColor(shouldBlacken(this) ? BLACK : color);
        }
    };

    class $modify(ShadowModeGameLayerHook, GJBaseGameLayer) {
        static void onModify(auto& self) {
            // preUpdateVisibility stays on: it notices when the mode is
            // switched off in the middle of a level and restores everything.
            HOOKS_TOGGLE("level.shadowmode", GJBaseGameLayer, "updateLevelColors", "updateGradientLayers", "claimParticle");
        }

        struct SavedObject {
            GameObject* object;
            int mainColorID;
            int detailColorID;
            int mainKey;
            int detailKey;
            short opacityGroupCount;
            bool hidden;
            bool invisible;
            bool glowVisible;
            bool ignoreEnter;
            bool ignoreFade;
            // Only set for objects that can spin.
            EnhancedGameObject* spinner;
            bool rotationDisabled;
        };

        struct Fields {
            bool m_ready = false;
            bool m_applied = false;
            bool m_appliedKeepCues = false;
            std::vector<SavedObject> m_saved;
            // Extra sprites inside orbs, portals and animated objects, with the
            // colour they had before.
            std::unordered_map<cocos2d::CCNode*, std::pair<geode::Ref<cocos2d::CCNode>, cocos2d::ccColor3B>> m_children;
            geode::Ref<cocos2d::CCLayerColor> m_backdrop;
            bool m_backgroundVisible = true;
            bool m_middlegroundVisible = true;
        };

        static void forceColor(cocos2d::CCNode* node, cocos2d::ccColor3B const& color) {
            if (!node) return;
            if (auto* sprite = geode::cast::typeinfo_cast<cocos2d::CCSprite*>(node)) sprite->setColor(color);
            for (auto* child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(node->getChildren()))
                forceColor(child, color);
        }

        void blackenGround() {
            for (auto* ground : {m_groundLayer, m_groundLayer2}) {
                if (!ground) continue;
                forceColor(ground->m_ground1Sprite, BLACK);
                forceColor(ground->m_ground2Sprite, BLACK);
                forceColor(ground->m_lineSprite, BLACK);
            }
        }

        void setGradientsVisible(bool visible) {
            if (!m_gradientLayers) return;
            for (auto [key, layer] : geode::cocos::CCDictionaryExt<int, cocos2d::CCNode*>(m_gradientLayers))
                if (layer) layer->setVisible(visible);
        }

        void showBackdrop() {
            auto* fields = m_fields.self();
            fields->m_backgroundVisible = m_background && m_background->isVisible();
            fields->m_middlegroundVisible = m_middleground && m_middleground->isVisible();

            auto* director = cocos2d::CCDirector::sharedDirector();
            auto const size = director->getWinSize();
            auto* backdrop = cocos2d::CCLayerColor::create({GRAY.r, GRAY.g, GRAY.b, 255}, size.width, size.height);
            backdrop->setPosition(director->getVisibleOrigin());
            // Beside the real background and under all of its siblings.
            auto* parent = m_background && m_background->getParent() ? m_background->getParent() : this;
            parent->addChild(backdrop, std::numeric_limits<int>::min());
            fields->m_backdrop = backdrop;
        }

        void hideBackdrop() {
            auto* fields = m_fields.self();
            if (!fields->m_backdrop) return;
            fields->m_backdrop->removeFromParentAndCleanup(true);
            fields->m_backdrop = nullptr;
            if (m_background) m_background->setVisible(fields->m_backgroundVisible);
            if (m_middleground) m_middleground->setVisible(fields->m_middlegroundVisible);
        }

        // Objects pick their batch node when they come on screen. Sending the
        // visible ones away makes GD place them again with the new blending.
        static void refreshPlacement(GameObject* object) {
            object->m_shouldBlendBase = object->m_baseColor && object->shouldBlendColor(object->m_baseColor, true);
            object->m_shouldBlendDetail = object->m_colorSprite && object->m_detailColor &&
                object->shouldBlendColor(object->m_detailColor, false);
            if (object->m_isActivated) object->deactivateObject(true);
        }

        void applyShadow(bool keepCues) {
            auto* fields = m_fields.self();
            fields->m_applied = true;
            fields->m_appliedKeepCues = keepCues;
            s_active = true;
            s_keepCueColors = keepCues;

            // What stays, for the log. Reports that name a leftover object can
            // be checked against it.
            std::map<int, int> kept;
            int removed = 0;
            if (m_objects) {
                for (auto* object : geode::cocos::CCArrayExt<GameObject*>(m_objects)) {
                    if (!object) continue;
                    auto* spinner = geode::cast::typeinfo_cast<EnhancedGameObject*>(object);
                    SavedObject const saved{
                        object, object->m_activeMainColorID, object->m_activeDetailColorID,
                        object->m_mainColorKeyIndex, object->m_detailColorKeyIndex,
                        object->m_opacityGroupCount, object->m_isHide, object->m_isInvisible,
                        object->m_glowSprite && object->m_glowSprite->isVisible(),
                        object->m_ignoreEnter, object->m_ignoreFade,
                        spinner, spinner && spinner->m_disableRotation
                    };

                    if (object->m_isTrigger) {
                        // Objects on one channel share the colour and opacity of
                        // the first one drawn. Keep triggers out of that.
                        fields->m_saved.push_back(saved);
                        object->m_mainColorKeyIndex = 0;
                        object->m_detailColorKeyIndex = 0;
                        continue;
                    }

                    if (isDecoration(object)) {
                        fields->m_saved.push_back(saved);
                        object->m_isHide = true;
                        if (object->m_isActivated) object->deactivateObject(true);
                        // GD itself refuses to draw these, wherever it finds them.
                        object->m_isInvisible = true;
                        ++removed;
                        continue;
                    }
                    ++kept[object->m_objectID];

                    // The editor's own "Don't Enter" and "Don't Fade", and the
                    // saw's "Disable Rotation". None of them touch the hitbox.
                    object->m_ignoreEnter = true;
                    object->m_ignoreFade = true;
                    if (spinner) spinner->m_disableRotation = true;

                    if (!shouldBlacken(object)) {
                        // GD shares one colour between all objects that use the
                        // same channel. Index 0 gives this one its own lookup,
                        // so it doesn't pick up the black of its neighbours.
                        fields->m_saved.push_back(saved);
                        object->m_mainColorKeyIndex = 0;
                        object->m_detailColorKeyIndex = 0;
                        continue;
                    }

                    // Many levels hide the real blocks and draw art on top.
                    // Without a channel or fade group they show at full opacity.
                    fields->m_saved.push_back(saved);
                    object->m_activeMainColorID = 0;
                    object->m_activeDetailColorID = 0;
                    object->m_opacityGroupCount = 0;
                    // A glow would be a dark, blurry edge around the object.
                    if (object->m_glowSprite) object->m_glowSprite->setVisible(false);
                    if (object->m_isHide) {
                        // "Hide" in the editor. GD turns it into the second
                        // flag when the level loads.
                        object->m_isHide = false;
                        object->m_isInvisible = false;
                    }
                    refreshPlacement(object);
                }
            }

            std::vector<std::pair<int, int>> common(kept.begin(), kept.end());
            std::ranges::sort(common, std::greater{}, &std::pair<int, int>::second);
            std::string list;
            for (size_t i = 0; i < std::min<size_t>(common.size(), 30); ++i)
                list += fmt::format(" {}x{}", common[i].first, common[i].second);
            geode::log::info("Shadow Mode removed {} objects. Kept, as id x count:{}", removed, list);

            this->showBackdrop();
            this->blackenGround();
        }

        void removeShadow() {
            auto* fields = m_fields.self();
            fields->m_applied = false;
            s_active = false;

            for (auto const& saved : fields->m_saved) {
                auto* object = saved.object;
                object->m_activeMainColorID = saved.mainColorID;
                object->m_activeDetailColorID = saved.detailColorID;
                object->m_mainColorKeyIndex = saved.mainKey;
                object->m_detailColorKeyIndex = saved.detailKey;
                object->m_opacityGroupCount = saved.opacityGroupCount;
                object->m_isHide = saved.hidden;
                object->m_isInvisible = saved.invisible;
                object->m_ignoreEnter = saved.ignoreEnter;
                object->m_ignoreFade = saved.ignoreFade;
                if (saved.spinner) saved.spinner->m_disableRotation = saved.rotationDisabled;
                if (object->m_isTrigger) continue;
                if (object->m_glowSprite) object->m_glowSprite->setVisible(saved.glowVisible);
                refreshPlacement(object);
            }
            fields->m_saved.clear();
            fields->m_saved.shrink_to_fit();

            for (auto& [node, entry] : fields->m_children)
                static_cast<cocos2d::CCSprite*>(node)->setColor(entry.second);
            fields->m_children.clear();

            this->hideBackdrop();
            this->setGradientsVisible(true);
            this->updateLevelColors();
        }

        void syncState() {
            auto* fields = m_fields.self();
            bool const wanted = config::get<bool>("level.shadowmode", false);
            bool const keepCues = config::get<bool>("level.shadowmode.keep-cues", false);
            if (fields->m_applied && (!wanted || fields->m_appliedKeepCues != keepCues)) this->removeShadow();
            if (wanted && !fields->m_applied) this->applyShadow(keepCues);
            s_active = fields->m_applied;
            s_keepCueColors = fields->m_appliedKeepCues;
        }

        void preUpdateVisibility(float dt) {
            if (m_isEditor || !m_fields->m_ready) return GJBaseGameLayer::preUpdateVisibility(dt);

            this->syncState();
            GJBaseGameLayer::preUpdateVisibility(dt);
            if (!s_active) return;

            // Drop decoration from this frame's list. GD reuses the slots after
            // the count, so shrinking the count is all it needs.
            int kept = 0;
            for (int i = 0; i < m_activeObjectsCount; ++i) {
                auto* object = m_activeObjects[i];
                if (object->m_isHide && !object->m_isTrigger) {
                    if (object->m_isActivated) object->deactivateObject(true);
                    continue;
                }
                m_activeObjects[kept++] = object;
            }
            m_activeObjectsCount = kept;

            if (m_background) m_background->setVisible(false);
            if (m_middleground) m_middleground->setVisible(false);
        }

        void blackenChildren(cocos2d::CCNode* node) {
            for (auto* child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(node->getChildren())) {
                auto* sprite = geode::cast::typeinfo_cast<cocos2d::CCSprite*>(child);
                if (sprite) {
                    auto const color = sprite->getColor();
                    if (color.r || color.g || color.b) {
                        m_fields->m_children.try_emplace(sprite, geode::Ref<cocos2d::CCNode>(sprite), color);
                        sprite->setColor(BLACK);
                    }
                }
                if (child->getChildrenCount()) this->blackenChildren(child);
            }
        }

        // Runs after GD has coloured the visible objects.
        void finishFrame() {
            if (!s_active || !m_fields->m_applied) return;
            auto const isColored = [](cocos2d::CCSprite* sprite) {
                auto const color = sprite->getColor();
                return color.r || color.g || color.b;
            };
            for (int i = 0; i < m_activeObjectsCount; ++i) {
                auto* object = m_activeObjects[i];
                if (object->m_isTrigger || !shouldBlacken(object)) continue;
                // GD doesn't ask for a colour in every case: detail sprites
                // without a channel, invisible blocks and area tints set it
                // directly.
                if (isColored(object)) object->setObjectColor(BLACK);
                if (object->m_colorSprite) {
                    if (isColored(object->m_colorSprite)) object->setChildColor(BLACK);
                    // Slopes are built from extra pieces inside both sprites.
                    if (object->m_colorSprite->getChildrenCount()) this->blackenChildren(object->m_colorSprite);
                }
                if (object->getChildrenCount()) this->blackenChildren(object);
            }
        }

        void updateLevelColors() {
            GJBaseGameLayer::updateLevelColors();
            if (s_active && m_fields->m_applied) this->blackenGround();
        }

        void updateGradientLayers() {
            GJBaseGameLayer::updateGradientLayers();
            if (s_active && m_fields->m_applied) this->setGradientsVisible(false);
        }

        cocos2d::CCParticleSystemQuad* claimParticle(gd::string key, int zLayer) {
            // GD already handles running out of particles, so "none free" is a
            // safe answer. Coloured sparks would break the silhouette look and
            // they are expensive in heavy levels.
            if (s_active && m_fields->m_applied) return nullptr;
            return GJBaseGameLayer::claimParticle(std::move(key), zLayer);
        }
    };

    class $modify(ShadowModeShaderHook, ShaderLayer) {
        ADD_HOOKS_DELEGATE("level.shadowmode")

        void performCalculations() {
            if (s_active) {
                m_state.m_usesShaders = false;
                return;
            }
            ShaderLayer::performCalculations();
        }
    };

    class $modify(ShadowModePlayLayerHook, PlayLayer) {
        void setupHasCompleted() {
            // From here on every object of the level exists, so the first drawn
            // frame already has the mode applied.
            reinterpret_cast<ShadowModeGameLayerHook*>(this)->m_fields->m_ready = true;
            PlayLayer::setupHasCompleted();
        }

        void updateVisibility(float dt) override {
            PlayLayer::updateVisibility(dt);
            reinterpret_cast<ShadowModeGameLayerHook*>(this)->finishFrame();
        }

        void onExit() override {
            s_active = false;
            PlayLayer::onExit();
        }
    };
}
