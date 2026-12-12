#include "Kit.hpp"
#include "Custom.hpp"

#include <Geode/modify/GameManager.hpp>

#include <cmath>
#include <unordered_map>

using namespace cocos2d;

// Many texture pack icons are a finished picture in the extra layer, which GD
// never colours, on top of everything that it does colour. Col 1 and Col 2
// then only reach the trail.
//
// Such a picture is split here into GD's own two layers: what has a colour
// goes to the Col 1 layer, white and gray to the Col 2 layer behind it. The
// game, fades and gradients then colour them like any other icon.

namespace reverb::iconkit {
    namespace {
        struct Layers { geode::Ref<CCSpriteFrame> first, second; };
        // Reading a picture back from the graphics card is slow, so once each.
        // Empty for an icon that isn't painted.
        std::unordered_map<std::string, std::optional<Layers>> s_known;

        struct Pixels {
            int width = 0, height = 0;
            std::vector<ccColor4B> data;
        };

        Pixels readTexture(CCTexture2D* texture) {
            Pixels out;
            // Phones can't read a texture back, so no icon counts as painted there.
            #ifndef GEODE_IS_MOBILE
            ccGLBindTexture2D(texture->getName());
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &out.width);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &out.height);
            if (out.width < 1 || out.height < 1 || out.width > 8192 || out.height > 8192) return {};
            out.data.resize(static_cast<size_t>(out.width) * out.height);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, out.data.data());
            #endif
            return out;
        }

        CCSpriteFrame* makeFrame(std::vector<ccColor4B> const& pixels, int width, int height, CCSpriteFrame* like) {
            auto* texture = new CCTexture2D();
            texture->autorelease();
            if (!texture->initWithData(pixels.data(), kCCTexture2DPixelFormat_RGBA8888, width, height, CCSize(width, height))) return nullptr;
            texture->m_bHasPremultipliedAlpha = true;
            return CCSpriteFrame::createWithTexture(
                texture, {{0.f, 0.f}, like->getRectInPixels().size}, like->isRotated(), like->getOffsetInPixels(), like->getOriginalSizeInPixels());
        }

        std::optional<Layers> split(CCSprite* first, CCSprite* extra) {
            if (!extra->isVisible() || extra->getBatchNode() || first->getBatchNode()) return std::nullopt;
            auto* below = first->displayFrame();
            auto* above = extra->displayFrame();
            auto const from = above->getRectInPixels();
            auto const under = below->getRectInPixels();
            // A normal extra layer is a detail with a smaller box of its own.
            if (!from.size.equals(under.size) || !above->getOffsetInPixels().equals(below->getOffsetInPixels()) ||
                above->isRotated() != below->isRotated() || above->getTexture() != below->getTexture()) return std::nullopt;

            auto const sheet = readTexture(above->getTexture());
            bool const premultiplied = above->getTexture()->hasPremultipliedAlpha();
            int width = std::lround(from.size.width), height = std::lround(from.size.height);
            if (above->isRotated()) std::swap(width, height);
            int const x = std::lround(from.origin.x), y = std::lround(from.origin.y);
            int const underX = std::lround(under.origin.x), underY = std::lround(under.origin.y);
            if (width < 1 || height < 1 || std::min({x, y, underX, underY}) < 0 ||
                std::max(x, underX) + width > sheet.width || std::max(y, underY) + height > sheet.height) return std::nullopt;

            std::vector<ccColor4B> colored(static_cast<size_t>(width) * height), plain(colored.size());
            int solid = 0, covered = 0;
            for (int row = 0; row < height; ++row) {
                for (int column = 0; column < width; ++column) {
                    auto const& in = sheet.data[static_cast<size_t>(y + row) * sheet.width + x + column];
                    if (sheet.data[static_cast<size_t>(underY + row) * sheet.width + underX + column].a > 127) {
                        ++solid;
                        covered += in.a > 127;
                    }
                    float const high = std::max({in.r, in.g, in.b});
                    float const low = std::min({in.r, in.g, in.b});
                    float const amount = high > 0.f ? (high - low) / high : 0.f;
                    float const light = premultiplied ? high : high * in.a / 255.f;
                    auto const at = static_cast<size_t>(row) * width + column;
                    auto gray = [](float value, float alpha) {
                        auto const v = static_cast<GLubyte>(std::lround(value));
                        return ccColor4B{v, v, v, static_cast<GLubyte>(std::lround(alpha))};
                    };
                    colored[at] = gray(light * amount, in.a * amount);
                    plain[at] = gray(light, in.a);
                }
            }
            if (solid == 0 || covered < solid * .95f) return std::nullopt;

            auto* front = makeFrame(colored, width, height, above);
            auto* back = makeFrame(plain, width, height, above);
            if (!front || !back) return std::nullopt;
            return Layers{front, back};
        }

        std::optional<Layers> const& layersOf(CCSprite* first, CCSprite* extra, int player, int mode, bool saved) {
            auto const& kit = Kit::get();
            auto* custom = kit.custom(player, mode, saved);
            auto const key = fmt::format("{}:{}:{}:{}", mode, custom ? "custom" : "stock",
                custom ? custom::nameOf(custom) : std::to_string(kit.icon(player, mode, saved)), CCDirector::get()->getContentScaleFactor());
            auto it = s_known.find(key);
            if (it == s_known.end()) it = s_known.emplace(key, split(first, extra)).first;
            return it->second;
        }
    }

    bool isPainted(CCSprite* first, CCSprite* extra, int player, int mode, bool saved) {
        // Robots and spiders are built from many parts instead.
        if (MODE_TYPES[mode] == IconType::Robot || MODE_TYPES[mode] == IconType::Spider) return false;
        // Our own layers hide the extra one, so visible means untouched.
        return first && extra && extra->isVisible() && layersOf(first, extra, player, mode, saved);
    }

    void unpaint(CCSprite* first, CCSprite* second, CCSprite* extra, int player, int mode, bool saved) {
        if (!second || second->getBatchNode() || !isPainted(first, extra, player, mode, saved)) return;
        auto const& layers = *layersOf(first, extra, player, mode, saved);
        first->setDisplayFrame(layers.first);
        second->setDisplayFrame(layers.second);
        second->setVisible(true);
        extra->setVisible(false);
    }

    class $modify(IconKitReloadHook, GameManager) {
        // The graphics context can be a new one afterwards.
        void reloadAll(bool switchingModes, bool toFullscreen, bool borderless, bool fix, bool unused) {
            s_known.clear();
            GameManager::reloadAll(switchingModes, toFullscreen, borderless, fix, unused);
        }
    };
}
