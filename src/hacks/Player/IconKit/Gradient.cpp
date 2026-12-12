#include "Kit.hpp"

#include <Geode/binding/CCPartAnimSprite.hpp>
#include <Geode/binding/CCSpritePart.hpp>
#include <Geode/binding/GJRobotSprite.hpp>
#include <Geode/binding/GJSpiderSprite.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/SimplePlayer.hpp>

#include <algorithm>
#include <cstdlib>

using namespace cocos2d;

// A sprite is drawn from four corners with a colour each, and the graphics card
// blends between them. GD gives all four the same colour; a gradient gives each
// the colour for its height on the icon. It costs no extra drawing.

namespace reverb::iconkit {
    namespace {
        constexpr float ICON_HEIGHT = 30.f;

        bool same(ccColor3B a, ccColor3B b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

        ccColor3B shaded(ccColor3B color, float shade) {
            auto dim = [shade](GLubyte value) { return static_cast<GLubyte>(value * shade); };
            return {dim(color.r), dim(color.g), dim(color.b)};
        }

        // A sprite with another colour than `flat` is being flashed or tinted
        // by the game, which goes first.
        void paintLayer(CCSprite* sprite, CCNode* root, Gradient const& gradient, ccColor3B flat) {
            if (gradient.on && sprite && sprite->isVisible() && same(sprite->getDisplayedColor(), flat))
                paintGradient(sprite, root, ICON_HEIGHT, gradient);
        }

        void paintRobot(GJRobotSprite* robot, CCNode* root, Resolved const& look) {
            if (!robot || !robot->isVisible()) return;
            // GD draws the limbs at the back darker.
            float const back = robot->m_iconType == IconType::Robot ? .5f : .7f;
            auto paintParts = [&](CCArray* parts, Gradient const& gradient, ccColor3B flat) {
                if (!gradient.on || !parts) return;
                for (auto* node : geode::cocos::CCArrayExt<CCNode*>(parts)) {
                    auto* part = geode::cast::typeinfo_cast<CCSprite*>(node);
                    if (!part) continue;
                    auto const color = part->getDisplayedColor();
                    if (same(color, flat)) paintGradient(part, root, ICON_HEIGHT, gradient);
                    else if (same(color, shaded(flat, back))) paintGradient(part, root, ICON_HEIGHT, gradient, back);
                }
            };
            if (robot->m_paSprite) paintParts(robot->m_paSprite->m_spriteParts, look.gradient1, look.col1);
            paintParts(robot->m_secondArray, look.gradient2, look.col2);
            if (robot->m_glowSprite && robot->m_glowSprite->isVisible())
                paintParts(robot->m_glowSprite->getChildren(), look.gradientGlow, look.glowColor);
            paintLayer(robot->m_extraSprite, root, look.gradientExtra, look.extra);
        }

        bool hasGradient(Resolved const& look) {
            return look.gradient1.on || look.gradient2.on || look.gradientGlow.on || look.gradientExtra.on;
        }
    }

    void paintGradient(CCSprite* sprite, CCNode* root, float height, Gradient const& gradient, float shade) {
        if (!gradient.on) return;
        // From the sprite's own space to the icon's.
        auto toRoot = CCAffineTransformMakeIdentity();
        float middle = height / 2.f;
        if (sprite != root) {
            middle = 0.f;
            for (CCNode* node = sprite; node && node != root; node = node->getParent())
                toRoot = CCAffineTransformConcat(toRoot, node->nodeToParentTransform());
        }

        float const alpha = sprite->getDisplayedOpacity() / 255.f;
        float const light = shade * (sprite->isOpacityModifyRGB() ? alpha : 1.f);
        auto colorAt = [&](float x, float y) -> ccColor4B {
            float const at = CCPointApplyAffineTransform({x, y}, toRoot).y - middle;
            float const up = std::clamp(at / height + .5f, 0.f, 1.f);
            auto blend = [&](GLubyte from, GLubyte to) { return static_cast<GLubyte>((from + (to - from) * up) * light); };
            auto const &low = gradient.bottom, &high = gradient.top;
            return {blend(low.r, high.r), blend(low.g, high.g), blend(low.b, high.b), sprite->getDisplayedOpacity()};
        };

        auto const from = sprite->getOffsetPosition();
        auto const size = sprite->getTextureRect().size;
        auto& quad = sprite->m_sQuad;
        quad.bl.colors = colorAt(from.x, from.y);
        quad.br.colors = colorAt(from.x + size.width, from.y);
        quad.tl.colors = colorAt(from.x, from.y + size.height);
        quad.tr.colors = colorAt(from.x + size.width, from.y + size.height);
        // In a batch the corners are copied over on the next draw.
        if (sprite->getBatchNode()) sprite->setDirty(true);
    }

    void paintTrail(CCDrawNode* node, float headX, float length, Gradient const& gradient, ccColor3B flat, GLubyte opacity) {
        if (!gradient.on) return;
        // The colours went through floats and can be off by one.
        auto close = [](int a, int b) { return std::abs(a - b) <= 1; };
        for (int i = 0; i < node->m_nBufferCount; ++i) {
            auto& vertex = node->m_pBuffer[i];
            auto& color = vertex.colors;
            if (!close(color.r, flat.r) || !close(color.g, flat.g) || !close(color.b, flat.b) || !close(color.a, opacity)) continue;
            float const along = std::clamp(std::abs(vertex.vertices.x - headX) / length, 0.f, 1.f);
            auto blend = [along](GLubyte from, GLubyte to) { return static_cast<GLubyte>(from + (to - from) * along); };
            auto const &main = gradient.top, &accent = gradient.bottom;
            color = {blend(main.r, accent.r), blend(main.g, accent.g), blend(main.b, accent.b), color.a};
        }
        node->m_bDirty = true;
    }

    void paintIcon(SimplePlayer* icon, Resolved const& look) {
        if (!hasGradient(look)) return;
        paintLayer(icon->m_outlineSprite, icon, look.gradientGlow, look.glowColor);
        paintLayer(icon->m_detailSprite, icon, look.gradientExtra, look.extra);
        paintLayer(icon->m_firstLayer, icon, look.gradient1, look.col1);
        paintLayer(icon->m_secondLayer, icon, look.gradient2, look.col2);
        paintRobot(icon->m_robotSprite, icon, look);
        paintRobot(icon->m_spiderSprite, icon, look);
    }

    void paintIcon(PlayerObject* player, Resolved const& look) {
        if (!hasGradient(look)) return;
        for (auto* layer : {player->m_iconGlow, player->m_vehicleGlow}) paintLayer(layer, player, look.gradientGlow, look.glowColor);
        for (auto* layer : {player->m_iconSpriteWhitener, player->m_vehicleSpriteWhitener}) paintLayer(layer, player, look.gradientExtra, look.extra);
        for (auto* layer : {player->m_iconSprite, player->m_vehicleSprite}) paintLayer(layer, player, look.gradient1, look.col1);
        for (auto* layer : {player->m_iconSpriteSecondary, player->m_vehicleSpriteSecondary}) paintLayer(layer, player, look.gradient2, look.col2);
        paintRobot(player->m_robotSprite, player, look);
        paintRobot(player->m_spiderSprite, player, look);
    }
}
