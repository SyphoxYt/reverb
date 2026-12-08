#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <utils.hpp>

#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCNodeRGBA.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/CCAnimatedSprite.hpp>
#include <Geode/modify/CCPartAnimSprite.hpp>
#include <Geode/cocos/CCDirector.h>
#include <Geode/cocos/layers_scenes_transitions_nodes/CCLayer.h>
#include <Geode/mapping/CCLayerColor.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>

#include <limits>

namespace reverb::hacks::Level {
    namespace {
        // Updated once from the active game-layer tick so sprite color hooks
        // avoid querying Geode's scene registry and config store repeatedly.
        bool s_shadowModeEnabled = false;
        bool s_shadowSetupAppliedObjects = false;
    }

    namespace {
        GameObjectType shadowType(GameObject const* object) {
            // saveActiveColors changes no-touch objects to Decoration but
            // preserves their gameplay category in m_savedObjectType.
            return object->m_objectType == GameObjectType::Decoration &&
                    object->m_savedObjectType != GameObjectType::Decoration
                ? object->m_savedObjectType
                : object->m_objectType;
        }

        bool isShadowModeActive() {
            return s_shadowModeEnabled;
        }

        bool isShadowColorException(GameObject const* object) {
            // Orbs and portals are gameplay cues. Keep their normal art and
            // color even though some of their IDs/types appear in decoration
            // fallback lists or carry no-touch metadata.
            switch (object->m_objectID) {
                // Keep gameplay cues at full color even if GD's runtime type
                // is changed by no-touch/decoration metadata. IDs verified
                // against the community-maintained 2.2 object catalog.
                case 10: case 11: case 12: case 13: case 45: case 46: case 47:
                case 99: case 101: case 111: case 200: case 201: case 202: case 203:
                case 286: case 287: case 660: case 745: case 747: case 749: case 1334:
                case 36: case 84: case 141: case 1022: case 1330: case 1331: case 1333:
                case 1594: case 1704: case 1751: case 1931: case 3004: case 3027:
                    return true;
                default:
                    break;
            }
            switch (shadowType(object)) {
                case GameObjectType::InverseGravityPortal:
                case GameObjectType::NormalGravityPortal:
                case GameObjectType::ShipPortal:
                case GameObjectType::CubePortal:
                case GameObjectType::InverseMirrorPortal:
                case GameObjectType::NormalMirrorPortal:
                case GameObjectType::BallPortal:
                case GameObjectType::RegularSizePortal:
                case GameObjectType::MiniSizePortal:
                case GameObjectType::UfoPortal:
                case GameObjectType::DualPortal:
                case GameObjectType::SoloPortal:
                case GameObjectType::WavePortal:
                case GameObjectType::RobotPortal:
                case GameObjectType::TeleportPortal:
                case GameObjectType::GreenRing:
                case GameObjectType::DropRing:
                case GameObjectType::SpiderPortal:
                case GameObjectType::RedJumpPad:
                case GameObjectType::RedJumpRing:
                case GameObjectType::CustomRing:
                case GameObjectType::DashRing:
                case GameObjectType::GravityDashRing:
                case GameObjectType::SwingPortal:
                case GameObjectType::GravityTogglePortal:
                case GameObjectType::SpiderOrb:
                case GameObjectType::SpiderPad:
                case GameObjectType::TeleportOrb:
                case GameObjectType::YellowJumpPad:
                case GameObjectType::PinkJumpPad:
                case GameObjectType::GravityPad:
                case GameObjectType::YellowJumpRing:
                case GameObjectType::PinkJumpRing:
                case GameObjectType::GravityRing:
                    return true;
                default:
                    return false;
            }
        }

        bool isShadowDecoration(GameObject const* object) {
            // A no-touch flag or a broad object-ID list is not enough to call
            // something decoration: hazards and gameplay pieces can carry
            // those flags too. Respect Geometry Dash's saved semantic type
            // first so spikes, slopes, and other hazards never get hidden.
            if (isShadowColorException(object) || object->m_isTrigger) return false;

            // These are gameplay cues even when GD reports their runtime type
            // as Decoration for legacy object data.
            switch (object->m_objectID) {
                case 38: case 44: case 747: case 749:
                    return false;
                default:
                    break;
            }

            return shadowType(object) == GameObjectType::Decoration;
        }

        bool belongsToGameObject(cocos2d::CCNode* node) {
            for (auto* current = node; current; current = current->getParent()) {
                // Preserve the player, orbs, and portals as readable gameplay cues.
                if (dynamic_cast<PlayerObject*>(current)) return false;
                if (auto* object = dynamic_cast<GameObject*>(current))
                    return !isShadowColorException(object) && !isShadowDecoration(object);
            }
            return false;
        }

    }

    class $hack(ShadowMode) {
        void init() override {
            // Migrate the earlier nested option without losing the user's choice.
            auto const oldValue = config::get<bool>("level.layoutmode.shadowmode", false);
            config::setIfEmpty("level.shadowmode", oldValue);
            config::set("level.layoutmode.shadowmode", false);

            reverb::ui::MenuTab::find("tab.level")
                ->addToggle("level.shadowmode")
                ->setDescription()
                ->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Shadow Mode"; }
        [[nodiscard]] bool isCheating() const override {
            return config::get<bool>("level.shadowmode", false);
        }
    };

    REGISTER_HACK(ShadowMode)

    // CCSprite overrides CCNodeRGBA::setColor and writes tint into its own
    // vertex data. Hook that concrete renderer so blocks, slopes, hazards,
    // outlines, animated pieces, and trigger sprites all get RGB(0,0,0).
    class $modify(ShadowModeSpriteColorHook, cocos2d::CCSprite) {
        struct Fields {
            cocos2d::ccColor3B m_originalColor{};
            bool m_hasOriginalColor = false;
            bool m_isShadowed = false;
        };

        static void apply(cocos2d::CCSprite* sprite, bool enabled) {
            auto hook = static_cast<ShadowModeSpriteColorHook*>(sprite);
            auto fields = hook->m_fields.self();
            if (enabled && !fields->m_isShadowed) {
                fields->m_originalColor = sprite->getColor();
                fields->m_hasOriginalColor = true;
                fields->m_isShadowed = true;
                sprite->CCSprite::setColor({0, 0, 0});
            } else if (!enabled && fields->m_isShadowed) {
                fields->m_isShadowed = false;
                if (fields->m_hasOriginalColor)
                    sprite->CCSprite::setColor(fields->m_originalColor);
            }
        }

        static void forceBlack(cocos2d::CCSprite* sprite, cocos2d::ccColor3B const& sourceColor) {
            if (!sprite) return;
            auto hook = static_cast<ShadowModeSpriteColorHook*>(sprite);
            auto fields = hook->m_fields.self();
            fields->m_originalColor = sourceColor;
            fields->m_hasOriginalColor = true;
            fields->m_isShadowed = true;
            sprite->CCSprite::setColor({0, 0, 0});
        }

        void setColor(cocos2d::ccColor3B const& color) override {
            auto fields = m_fields.self();
            if (isShadowModeActive() && fields->m_isShadowed) {
                fields->m_originalColor = color;
                fields->m_hasOriginalColor = true;
                return CCSprite::setColor({0, 0, 0});
            }
            if (isShadowModeActive() && belongsToGameObject(this)) {
                fields->m_originalColor = color;
                fields->m_hasOriginalColor = true;
                fields->m_isShadowed = true;
                return CCSprite::setColor({0, 0, 0});
            }
            if (fields->m_isShadowed) {
                fields->m_originalColor = color;
                fields->m_hasOriginalColor = true;
                fields->m_isShadowed = false;
            }
            CCSprite::setColor(color);
        }

    };

    // Geometry Dash has two animated sprite classes that override the normal
    // CCSprite tint path. Forward their color updates, then black their actual
    // sprite vertices so animated hazards and special objects stay consistent.
    class $modify(ShadowModeAnimatedSpriteHook, CCAnimatedSprite) {
        void setColor(cocos2d::ccColor3B const& color) override {
            CCAnimatedSprite::setColor(color);
            if (isShadowModeActive() && belongsToGameObject(this))
                cocos2d::CCSprite::setColor({0, 0, 0});
        }
    };

    class $modify(ShadowModePartAnimSpriteHook, CCPartAnimSprite) {
        void setColor(cocos2d::ccColor3B color) {
            CCPartAnimSprite::setColor(color);
            if (isShadowModeActive() && belongsToGameObject(this))
                cocos2d::CCSprite::setColor({0, 0, 0});
        }
    };

    class $modify(ShadowModeNodeColorHook, cocos2d::CCNodeRGBA) {
        struct Fields {
            cocos2d::ccColor3B m_originalColor{};
            bool m_hasOriginalColor = false;
            bool m_isShadowed = false;
        };

        static bool belongsToGameObject(cocos2d::CCNode* node) {
            return reverb::hacks::Level::belongsToGameObject(node);
        }

        static void applyToNode(cocos2d::CCNode* node, bool enabled) {
            if (auto* sprite = dynamic_cast<cocos2d::CCSprite*>(node)) {
                ShadowModeSpriteColorHook::apply(sprite, enabled);
            } else if (auto* rgba = dynamic_cast<cocos2d::CCNodeRGBA*>(node)) {
                auto hook = static_cast<ShadowModeNodeColorHook*>(rgba);
                auto fields = hook->m_fields.self();
                if (enabled && !fields->m_isShadowed) {
                    fields->m_originalColor = rgba->getColor();
                    fields->m_hasOriginalColor = true;
                    fields->m_isShadowed = true;
                    rgba->CCNodeRGBA::setColor({0, 0, 0});
                } else if (!enabled && fields->m_isShadowed) {
                    fields->m_isShadowed = false;
                    if (fields->m_hasOriginalColor)
                        rgba->CCNodeRGBA::setColor(fields->m_originalColor);
                }
            }

            if (auto* children = node->getChildren()) {
                for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children))
                    applyToNode(child, enabled);
            }
        }

        void setColor(cocos2d::ccColor3B const& color) override {
            auto fields = m_fields.self();
            if (isShadowModeActive() && fields->m_isShadowed) {
                fields->m_originalColor = color;
                fields->m_hasOriginalColor = true;
                return CCNodeRGBA::setColor({0, 0, 0});
            }
            if (isShadowModeActive() && belongsToGameObject(this)) {
                fields->m_originalColor = color;
                fields->m_hasOriginalColor = true;
                fields->m_isShadowed = true;
                return CCNodeRGBA::setColor({0, 0, 0});
            }

            // A new game color arriving after Shadow Mode is disabled becomes
            // the new source color instead of preserving a stale tint.
            if (fields->m_isShadowed) {
                fields->m_originalColor = color;
                fields->m_hasOriginalColor = true;
                fields->m_isShadowed = false;
            }
            CCNodeRGBA::setColor(color);
        }

        static void applyObjectTree(GameObject* object, bool enabled) {
            applyToNode(object, enabled);
        }
    };

    class $modify(ShadowModeGameObjectHook, GameObject) {
        struct Fields {
            bool m_originalNodeVisible = true;
            bool m_visibilityCaptured = false;
            bool m_shadowChangedVisibility = false;
            bool m_originalIsObjectBlack = false;
            bool m_originalIsObjectChildrenBlack = false;
            bool m_originalIsInvisible = false;
            bool m_originalIsHide = false;
            bool m_blackFlagsCaptured = false;
            bool m_visibilityFlagsCaptured = false;
        };

        static void applyBlackState(GameObject* object, bool enabled) {
            auto hook = static_cast<ShadowModeGameObjectHook*>(object);
            auto fields = hook->m_fields.self();
            if (enabled && !isShadowDecoration(object) && !isShadowColorException(object)) {
                if (!fields->m_blackFlagsCaptured) {
                    fields->m_originalIsObjectBlack = object->m_isObjectBlack;
                    fields->m_originalIsObjectChildrenBlack = object->m_isObjectChildrenBlack;
                    fields->m_blackFlagsCaptured = true;
                }
                object->m_isObjectBlack = true;
                object->m_isObjectChildrenBlack = true;
                ShadowModeNodeColorHook::applyObjectTree(object, true);
                // GD stores the main and glow color sprites in separate node
                // containers for some objects, outside the GameObject tree.
                // Tint those explicitly so their interiors cannot stay colored.
                if (object->m_colorSprite)
                    ShadowModeSpriteColorHook::apply(object->m_colorSprite, true);
                if (object->m_glowSprite)
                    ShadowModeSpriteColorHook::apply(object->m_glowSprite, true);
            } else if (!enabled) {
                ShadowModeNodeColorHook::applyObjectTree(object, false);
                if (object->m_colorSprite)
                    ShadowModeSpriteColorHook::apply(object->m_colorSprite, false);
                if (object->m_glowSprite)
                    ShadowModeSpriteColorHook::apply(object->m_glowSprite, false);
            }
        }

        static bool shouldBlackObject(GameObject const* object) {
            return isShadowModeActive() && !isShadowDecoration(object) &&
                !isShadowColorException(object);
        }

        void setObjectColor(cocos2d::ccColor3B const& color) override {
            GameObject::setObjectColor(color);
            if (shouldBlackObject(this)) {
                ShadowModeSpriteColorHook::forceBlack(this, color);
            }
        }

        void setChildColor(cocos2d::ccColor3B const& color) override {
            GameObject::setChildColor(color);
            if (shouldBlackObject(this)) {
                ShadowModeSpriteColorHook::forceBlack(m_colorSprite, color);
            }
        }

        void setGlowColor(cocos2d::ccColor3B const& color) override {
            GameObject::setGlowColor(color);
            if (shouldBlackObject(this)) {
                ShadowModeSpriteColorHook::forceBlack(m_glowSprite, color);
            }
        }

        void customSetup() override {
            GameObject::customSetup();
            // Objects spawned after the mode's initial scan must receive both
            // halves of the preset: black gameplay rendering and hidden
            // decorations. The visibility helper preserves the object's
            // original hidden state for when Shadow Mode is turned off.
            if (isShadowModeActive()) {
                applyShadowState(this, true);
                s_shadowSetupAppliedObjects = true;
            }
        }

        void addGlow(gd::string frame) {
            GameObject::addGlow(std::move(frame));
            // setGlowColor already handles the new sprite during normal setup.
            // If GD creates it later, tint only that sprite instead of walking
            // every descendant of this object again.
            if (shouldBlackObject(this) && m_glowSprite)
                ShadowModeSpriteColorHook::apply(m_glowSprite, true);
        }

        static void applyShadowState(GameObject* object, bool enabled) {
            auto hook = static_cast<ShadowModeGameObjectHook*>(object);
            auto fields = hook->m_fields.self();
            applyBlackState(object, enabled);
            if (enabled && isShadowDecoration(object)) {
                if (!fields->m_visibilityFlagsCaptured) {
                    fields->m_originalIsInvisible = object->m_isInvisible;
                    fields->m_originalIsHide = object->m_isHide;
                    fields->m_visibilityFlagsCaptured = true;
                }
                object->m_isInvisible = true;
                object->m_isHide = true;
                if (!fields->m_visibilityCaptured) {
                    fields->m_originalNodeVisible = object->isVisible();
                    fields->m_visibilityCaptured = true;
                }
                fields->m_shadowChangedVisibility = true;
                object->setVisible(false);
            } else if (!enabled) {
                if (fields->m_shadowChangedVisibility) {
                    object->setVisible(fields->m_originalNodeVisible);
                    fields->m_shadowChangedVisibility = false;
                    fields->m_visibilityCaptured = false;
                }
                if (fields->m_blackFlagsCaptured) {
                    object->m_isObjectBlack = fields->m_originalIsObjectBlack;
                    object->m_isObjectChildrenBlack = fields->m_originalIsObjectChildrenBlack;
                    fields->m_blackFlagsCaptured = false;
                }
                if (fields->m_visibilityFlagsCaptured) {
                    object->m_isInvisible = fields->m_originalIsInvisible;
                    object->m_isHide = fields->m_originalIsHide;
                    fields->m_visibilityFlagsCaptured = false;
                }
            }
        }
    };

    class $modify(ShadowModeGameLayerHook, GJBaseGameLayer) {
        struct Fields {
            bool m_shadowStateInitialized = false;
            bool m_shadowWasApplied = false;
            cocos2d::CCLayerColor* m_solidBackdrop = nullptr;
            cocos2d::CCNode* m_solidBackdropParent = nullptr;
            bool m_originalBackgroundVisible = true;
            bool m_originalMiddleGroundVisible = true;
            bool m_backdropVisibilityCaptured = false;
        };

        void maintainSolidBackdrop(bool enabled) {
            auto fields = m_fields.self();
            if (!enabled) {
                if (fields->m_backdropVisibilityCaptured) {
                    if (m_background) m_background->setVisible(fields->m_originalBackgroundVisible);
                    if (m_middleground) m_middleground->setVisible(fields->m_originalMiddleGroundVisible);
                    fields->m_backdropVisibilityCaptured = false;
                }
                if (fields->m_solidBackdrop) {
                    fields->m_solidBackdrop->removeFromParentAndCleanup(true);
                    fields->m_solidBackdrop = nullptr;
                    fields->m_solidBackdropParent = nullptr;
                }
                return;
            }

            if (!fields->m_backdropVisibilityCaptured) {
                fields->m_originalBackgroundVisible = m_background && m_background->isVisible();
                fields->m_originalMiddleGroundVisible = m_middleground && m_middleground->isVisible();
                fields->m_backdropVisibilityCaptured = true;
            }
            if (m_background) m_background->setVisible(false);
            if (m_middleground) m_middleground->setVisible(false);

            if (!fields->m_solidBackdrop) {
                auto* director = cocos2d::CCDirector::sharedDirector();
                auto const size = director->getWinSize();
                fields->m_solidBackdrop = cocos2d::CCLayerColor::create({128, 128, 128, 255}, size.width, size.height);
                if (fields->m_solidBackdrop) {
                    // Insert beside the real background, at its draw depth.
                    // This keeps the gray fill under the game/object layers;
                    // attaching it as an arbitrary child of the game layer
                    // can cover nested render containers.
                    fields->m_solidBackdropParent = m_background && m_background->getParent()
                        ? m_background->getParent()
                        : static_cast<cocos2d::CCNode*>(this);
                    fields->m_solidBackdrop->setPosition(director->getVisibleOrigin());
                    // This full-screen backing layer belongs behind every
                    // sibling in the background container.
                    fields->m_solidBackdropParent->addChild(
                        fields->m_solidBackdrop,
                        std::numeric_limits<int>::min()
                    );
                }
            }
            if (fields->m_solidBackdrop) {
                auto* director = cocos2d::CCDirector::sharedDirector();
                auto const size = director->getWinSize();
                fields->m_solidBackdrop->setContentSize(size);
                fields->m_solidBackdrop->setPosition(director->getVisibleOrigin());
                fields->m_solidBackdrop->setColor({128, 128, 128});
                fields->m_solidBackdrop->setOpacity(255);
                fields->m_solidBackdrop->setVisible(true);
            }
        }

        void update(float dt) override {
            s_shadowModeEnabled = !m_isEditor &&
                config::get<bool>("level.shadowmode", false);
            GJBaseGameLayer::update(dt);
            auto fields = m_fields.self();
            bool const enabled = isShadowModeActive();
            bool const firstStateSync = !fields->m_shadowStateInitialized;
            if (fields->m_shadowStateInitialized && fields->m_shadowWasApplied == enabled) return;
            fields->m_shadowStateInitialized = true;
            fields->m_shadowWasApplied = enabled;
            maintainSolidBackdrop(enabled);

            // During a normal level load each GameObject's customSetup hook
            // already applies the mode. Skip an immediate second full-level
            // tree walk on the first update; still rescan when toggled later.
            if (enabled && firstStateSync && s_shadowSetupAppliedObjects) {
                s_shadowSetupAppliedObjects = false;
                return;
            }
            s_shadowSetupAppliedObjects = false;

            // Scan only when the toggle changes: apply the visual preset to
            // existing objects and restore their source colors when disabled.
            if (m_objects) {
                for (auto object : geode::cocos::CCArrayExt<GameObject*>(m_objects)) {
                    ShadowModeGameObjectHook::applyShadowState(object, enabled);
                }
            }

            // The replacement backdrop is one flat quad. Do not replay
            // updateColor() per frame; color triggers should flow only when
            // Geometry Dash actually processes them.
        }

        void updateColor(
            cocos2d::ccColor3B& color,
            float fadeTime,
            int colorID,
            bool blending,
            float opacity,
            cocos2d::ccHSVValue& copyHSV,
            int colorIDToCopy,
            bool copyOpacity,
            EffectGameObject* callerObject,
            int unk1,
            int unk2
        ) override {
            if (!m_isEditor && isShadowModeActive()) {
                switch (colorID) {
                    case 1000: color = {128, 128, 128}; break;
                    case 1001: case 1002: case 1009: case 1013: case 1014:
                        color = {0, 0, 0};
                        break;
                    default: break;
                }
            }

            GJBaseGameLayer::updateColor(
                color, fadeTime, colorID, blending, opacity, copyHSV,
                colorIDToCopy, copyOpacity, callerObject, unk1, unk2
            );
        }
    };

    class $modify(ShadowModePlayLayerLifecycleHook, PlayLayer) {
        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            // Set the global before Geometry Dash creates/setup objects.
            // Waiting for the first update leaves attempt one unshadowed and
            // can make the mode appear to activate only after a retry.
            s_shadowModeEnabled = config::get<bool>("level.shadowmode", false);
            s_shadowSetupAppliedObjects = false;
            bool const initialized = PlayLayer::init(level, useReplay, dontCreateObjects);
            if (!initialized) {
                s_shadowModeEnabled = false;
                s_shadowSetupAppliedObjects = false;
            }
            return initialized;
        }

        void onExit() override {
            s_shadowModeEnabled = false;
            s_shadowSetupAppliedObjects = false;
            PlayLayer::onExit();
        }
    };
}
