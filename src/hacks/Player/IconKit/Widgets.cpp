#include "Widgets.hpp"
#include "Custom.hpp"

#include <modules/gui/cocos/nodes/FallbackBMFont.hpp>
#include <modules/gui/cocos/nodes/color-picker.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/GJRobotSprite.hpp>
#include <Geode/binding/GJSpiderSprite.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/SliderNode.hpp>

#include <cmath>
#include <unordered_map>

using namespace cocos2d;
using geode::cocos::CCMenuItemExt;

namespace reverb::iconkit {
    namespace {
        constexpr ccColor3B PANEL_COLOR{62, 62, 62};

        // The palette sorted by hue: four groups of four columns, then grays.
        constexpr std::array<int, 107> PALETTE = {
            0xFDD4CE, 0xFF7D7D, 0xFF3A3A, 0xFF0000, 0x960000, 0x700000, 0x520200, 0x380106, 0xAF004B, 0x804F4F, 0x7A3535, 0x512424,
            0xFFB972, 0xFFA040, 0xFF7D00, 0xFF4B00, 0xAF4B00, 0xA36246, 0x754936, 0x563528, 0x963200, 0x66311E, 0x5B2700, 0x472000,
            0xFFFFC0, 0xFFFA7F, 0xFFFF00, 0x7D7D00, 0xFDE0A0, 0xFFB900, 0x966400, 0x50320E, 0xCDA576, 0xA77B4D, 0x6D5339, 0x513E2A,
            0xC0FFA0, 0xB1FF6D, 0x7DFF00, 0x00FF00, 0xD2FF32, 0x4BAF00, 0x649600, 0x00AF4B, 0x00FF7D, 0x009600, 0x006000, 0x004000,
            0xC0FFE0, 0x94FFE4, 0x00FFC0, 0x00FFFF, 0x7DFFAF, 0x43A18A, 0x316D5F, 0x265449, 0x009664, 0x007D7D, 0x006060, 0x004040,
            0xA0FFFF, 0x00C8FF, 0x007DFF, 0x0000FF, 0x004BAF, 0x000096, 0x010770, 0x000A4C, 0x006496, 0x00496D, 0x00324C, 0x002638,
            0x76BDFF, 0x5080AD, 0x335375, 0x233C56,
            0xBEB5FF, 0x7D7DFF, 0x7D00FF, 0x640096, 0xB680FF, 0x4B00AF, 0x3D068C, 0x370860, 0x4D4D8F, 0x6F49A4, 0x54367F, 0x422A63,
            0xFCB5FF, 0xFF007D, 0x960064, 0x66033E, 0xFF00FF, 0xB900FF, 0x7D007D, 0x470134, 0xFA7FFF, 0xAF57AF, 0x824382, 0x5E315E,
            0xFFFFFF, 0xE0E0E0, 0xAFAFAF, 0x808080, 0x5A5A5A, 0x404040, 0x000000
        };

        geode::NineSlice* makeBox(char const* texture, CCSize size) {
            auto* box = geode::NineSlice::create(texture);
            // Drawn at part size so borders and corners stay thin.
            constexpr float SCALE = .6f;
            box->setScale(SCALE);
            box->setContentSize(size / SCALE);
            return box;
        }

        class EffectPopup : public geode::Popup {
            ColorChoice m_choice;
            geode::Function<void(ColorChoice const&)> m_changed;
            geode::Function<void()> m_closed;
            LiveSwatch* m_live = nullptr;

            void changed() {
                m_live->choose(m_choice);
                m_changed(m_choice);
            }

            void onClose(CCObject* sender) override {
                m_closed();
                Popup::onClose(sender);
            }

            bool setup() {
                if (!Popup::init(240.f, 170.f, "GJ_square05.png")) return false;

                auto* title = makeLabel(effectName(m_choice.effect), 160.f, 15.f);
                title->setPosition({120.f, 152.f});
                m_mainLayer->addChild(title);

                m_live = LiveSwatch::create(m_choice, 30.f);
                m_live->setPosition({120.f, 122.f});
                m_mainLayer->addChild(m_live);

                auto* buttons = addMenu(m_mainLayer);
                int const count = m_choice.effect == Effect::Custom ? 1
                                : m_choice.effect == Effect::Fade2 || m_choice.effect == Effect::Gradient ? 2
                                : m_choice.effect == Effect::Fade3 ? 3 : 0;
                for (int i = 0; i < count; ++i) {
                    auto* item = ui::cocos::ColorPicker::create(ui::Color(geode::cocos::to4B(m_choice.colors[i])), false, [this, i](ui::Color color) {
                        m_choice.colors[i] = color.toCCColor3B();
                        this->changed();
                    });
                    addTo(buttons, item, 120.f + (i - (count - 1) / 2.f) * 36.f, 90.f);
                }
                bool const gradient = m_choice.effect == Effect::Gradient;
                if (gradient) {
                    for (int i = 0; i < 2; ++i) {
                        auto* name = makeLabel(i ? "iconkit.accent" : "iconkit.main", 34.f, 9.f);
                        name->setPosition({102.f + i * 36.f, 70.f});
                        m_mainLayer->addChild(name);
                    }
                }
                if (m_choice.moves() || gradient) {
                    addCheckbox(m_mainLayer, "iconkit.inverted", {84.f, 26.f}, m_choice.inverted, [this](bool on) {
                        m_choice.inverted = on;
                        this->changed();
                    });
                }
                if (!m_choice.moves()) return true;

                auto* text = makeLabel("iconkit.speed", 60.f, 10.f);
                text->setPosition({42.f, 58.f});
                m_mainLayer->addChild(text);
                auto* slider = geode::SliderNode::create([this](auto*, float value) {
                    m_choice.speed = value;
                    this->changed();
                });
                slider->setMin(.1f);
                slider->setMax(5.f);
                slider->setValue(m_choice.speed);
                slider->setAnchorPoint({.5f, .5f});
                slider->setScale(130.f / slider->getContentSize().width);
                slider->setPosition({148.f, 58.f});
                m_mainLayer->addChild(slider);
                return true;
            }

        public:
            static EffectPopup* create(
                ColorChoice const& choice, geode::Function<void(ColorChoice const&)> changed, geode::Function<void()> closed
            ) {
                auto* out = new EffectPopup();
                out->m_choice = choice;
                // Setting a slider up can already report a change.
                out->m_changed = [](ColorChoice const&) {};
                out->m_closed = std::move(closed);
                if (out->setup()) {
                    out->m_changed = std::move(changed);
                    out->autorelease();
                    return out;
                }
                delete out;
                return nullptr;
            }
        };
    }

    std::vector<Swatch> const& paletteSwatches() {
        static auto const s_swatches = [] {
            std::unordered_map<int, int> byColor;
            auto* gm = GameManager::get();
            for (int i = 0; i < static_cast<int>(PALETTE.size()); ++i) {
                auto const c = gm->colorForIdx(i);
                byColor.try_emplace(c.r << 16 | c.g << 8 | c.b, i);
            }
            std::vector<Swatch> out;
            int at = 0;
            auto add = [&](int column, int row) {
                auto const it = byColor.find(PALETTE[at++]);
                if (it != byColor.end()) out.push_back({it->second, column, row});
            };
            for (int group = 0; group < 4; ++group)
                for (int i = 0; i < 12; ++i) add(group * 4 + i % 4, i / 4);
            for (int group = 0; group < 4; ++group)
                for (int i = 0; i < (group == 1 ? 16 : 12); ++i) add(group * 4 + i % 4, 3 + i / 4);
            for (int i = 0; i < 7; ++i) add(9 + i, 6);
            return out;
        }();
        return s_swatches;
    }

    char const* effectName(Effect effect) {
        switch (effect) {
            case Effect::RGB: return "iconkit.rgb";
            case Effect::Pastel: return "iconkit.pastel";
            case Effect::Custom: return "iconkit.custom";
            case Effect::Fade2: return "iconkit.fade2";
            case Effect::Fade3: return "iconkit.fade3";
            case Effect::Gradient: return "iconkit.gradient";
            default: return "";
        }
    }

    CCNode* makeLabel(char const* key, float maxWidth, float height, char const* font) {
        CCNode* text = nullptr;
        // GD's own title font looks right here but only has Latin letters.
        auto const& words = i18n::get_(key);
        if (std::ranges::all_of(words, [](unsigned char c) { return c < 0x80; }))
            text = CCLabelBMFont::create(words.c_str(), font);
        else text = ui::cocos::TranslatedLabel::create(key);
        auto const size = text->getContentSize();
        if (size.width > 0 && size.height > 0) text->setScale(std::min(maxWidth / size.width, height / size.height));
        return text;
    }

    namespace {
        constexpr int BOX_TAG = 1;

        geode::NineSlice* makeFace(Style style, CCSize size) {
            constexpr char const* TEXTURES[] = {"GJ_button_01.png", "GJ_button_02.png", "GJ_button_04.png", "GJ_button_05.png"};
            auto* box = makeBox(TEXTURES[static_cast<int>(style)], size);
            box->setPosition(size / 2.f);
            box->setTag(BOX_TAG);
            return box;
        }

        // Long names go on two lines, so their letters stay readable.
        CCNode* makeButtonText(char const* key, CCSize room) {
            auto* line = makeLabel(key, room.width, room.height);
            auto* plain = geode::cast::typeinfo_cast<CCLabelBMFont*>(line);
            if (!plain || room.height < 14.f || line->getScaledContentSize().height > room.height * .68f) return line;

            std::string const words = plain->getString();
            size_t split = std::string::npos;
            for (size_t i = 0; i < words.size(); ++i) {
                auto off = [&](size_t at) { return std::abs(static_cast<int>(at * 2) - static_cast<int>(words.size())); };
                if (words[i] == ' ' && (split == std::string::npos || off(i) < off(split))) split = i;
            }
            if (split == std::string::npos) return line;

            auto* both = CCNode::create();
            float const height = room.height * .62f;
            CCLabelBMFont* parts[] = {
                CCLabelBMFont::create(words.substr(0, split).c_str(), "bigFont.fnt"),
                CCLabelBMFont::create(words.substr(split + 1).c_str(), "bigFont.fnt")
            };
            float scale = 1.f;
            for (auto* part : parts) {
                auto const size = part->getContentSize();
                scale = std::min({scale, room.width / size.width, height / size.height});
            }
            for (int i = 0; i < 2; ++i) {
                parts[i]->setScale(scale);
                parts[i]->setPositionY((i ? -.5f : .5f) * parts[i]->getContentSize().height * scale * .86f);
                both->addChild(parts[i]);
            }
            return both;
        }
    }

    CCMenuItemSpriteExtra* textButton(char const* key, CCSize size, Style style, geode::Function<void()> callback, bool oneLine) {
        auto* face = CCNode::create();
        face->setContentSize(size);
        face->setAnchorPoint({.5f, .5f});
        face->addChild(makeFace(style, size));
        CCSize const room{size.width - 10.f, size.height * .68f};
        auto* text = oneLine ? makeLabel(key, room.width, room.height) : makeButtonText(key, room);
        text->setPosition(size / 2.f + CCPoint{0.f, 1.f});
        face->addChild(text, 1);
        auto* item = CCMenuItemExt::createSpriteExtra(face, [callback = std::move(callback)](auto*) mutable { callback(); });
        item->m_scaleMultiplier = 1.1f;
        return item;
    }

    void restyle(CCMenuItemSpriteExtra* button, Style style) {
        auto* face = button->getNormalImage();
        face->removeChildByTag(BOX_TAG);
        face->addChild(makeFace(style, face->getContentSize()));
    }

    CCMenuItemSpriteExtra* roundButton(CCNode* icon, bool on, float size, geode::Function<void()> callback) {
        auto* base = geode::CircleButtonSprite::create(
            nullptr, on ? geode::CircleBaseColor::Green : geode::CircleBaseColor::Gray, geode::CircleBaseSize::Small);
        float const scale = size / base->getContentSize().width;
        // The icon keeps the size it was given, whatever the button's is.
        icon->setScaleX(icon->getScaleX() / scale);
        icon->setScaleY(icon->getScaleY() / scale);
        icon->setPosition(base->getContentSize() / 2.f);
        base->addChild(icon, 1);
        base->setScale(scale);
        return CCMenuItemExt::createSpriteExtra(base, [callback = std::move(callback)](auto*) mutable { callback(); });
    }

    CCRect iconBounds(SimplePlayer* icon, IconType type) {
        // Built from many parts that move, so these are fixed.
        if (type == IconType::Robot) return {-18.f, -17.f, 36.f, 34.f};
        if (type == IconType::Spider) return {-21.f, -17.f, 42.f, 34.f};

        // The other layers are centred on the first one and move with it.
        auto* base = icon->m_firstLayer;
        float const scale = base->getScale();
        float left = 0.f, right = 0.f, bottom = 0.f, top = 0.f;
        auto add = [&](CCSprite* layer) {
            auto const drawn = layer->getTextureRect().size;
            if (drawn.width <= 1.f || drawn.height <= 1.f) return;
            auto const from = layer->getOffsetPosition() - CCPoint{layer->getContentSize() / 2.f};
            left = std::min(left, from.x * scale);
            right = std::max(right, (from.x + drawn.width) * scale);
            bottom = std::min(bottom, from.y * scale);
            top = std::max(top, (from.y + drawn.height) * scale);
        };
        add(base);
        add(icon->m_secondLayer);
        if (type == IconType::Ufo) add(icon->m_birdDome);
        if (right - left < 1.f || top - bottom < 1.f) return {-15.f, -15.f, 30.f, 30.f};
        auto const at = base->getPosition();
        return {at.x + left, at.y + bottom, right - left, top - bottom};
    }

    void placeIcon(SimplePlayer* icon, IconType type, CCPoint at, CCSize box, float limit) {
        auto const bounds = iconBounds(icon, type);
        float const scale = std::min({limit, box.width / bounds.size.width, box.height / bounds.size.height});
        icon->setScale(scale);
        icon->setPosition(at - (bounds.origin + bounds.size / 2.f) * scale);
    }

    void drawTail(CCDrawNode* node, float x, float length, float width, ccColor3B color, float opacity) {
        constexpr int STEPS = 12;
        for (int i = 0; i < STEPS; ++i) {
            // Draw nodes blend colours that are already multiplied by alpha.
            float const alpha = opacity * (1.f - static_cast<float>(i) / STEPS);
            auto fill = ccc4FFromccc3B(color);
            fill = {fill.r * alpha, fill.g * alpha, fill.b * alpha, alpha};
            float const right = x - length * i / STEPS;
            float const left = x - length * (i + 1) / STEPS;
            CCPoint corners[] = {{left, -width / 2.f}, {right, -width / 2.f}, {right, width / 2.f}, {left, width / 2.f}};
            node->drawPolygon(corners, 4, fill, 0.f, fill);
        }
    }

    void popIn(CCNode* node, float delay) {
        float const x = node->getScaleX(), y = node->getScaleY();
        node->setScaleX(x * .01f);
        node->setScaleY(y * .01f);
        node->runAction(CCSequence::create(
            CCDelayTime::create(std::max(0.f, delay)),
            CCEaseBackOut::create(CCScaleTo::create(.22f, x, y)),
            nullptr));
    }

    CCMenu* addMenu(CCNode* parent, int z) {
        auto* out = CCMenu::create();
        out->setPosition({0, 0});
        parent->addChild(out, z);
        return out;
    }

    void addTo(CCMenu* menu, CCNode* item, float x, float y) {
        item->setPosition({x, y});
        menu->addChild(item);
    }

    void addPanel(CCNode* parent, CCRect rect) {
        auto* box = makeBox("square02b_001.png", rect.size);
        box->setColor(PANEL_COLOR);
        box->setPosition(rect.origin + rect.size / 2.f);
        parent->addChild(box);
    }

    void addCheckbox(CCNode* parent, char const* key, CCPoint at, bool value, geode::Function<void(bool)> callback) {
        auto* box = CCMenuItemExt::createTogglerWithStandardSprites(.5f, [callback = std::move(callback)](CCMenuItemToggler* item) mutable {
            // The box flips after this runs.
            callback(!item->isToggled());
        });
        box->toggle(value);
        addTo(addMenu(parent), box, at.x, at.y);
        auto* text = makeLabel(key, 160.f, 12.f);
        text->setAnchorPoint({0.f, .5f});
        text->setPosition({at.x + 12.f, at.y});
        parent->addChild(text, 2);
    }

    void openEffectSettings(
        ColorChoice const& choice, geode::Function<void(ColorChoice const&)> changed, geode::Function<void()> closed
    ) {
        if (auto* popup = EffectPopup::create(choice, std::move(changed), std::move(closed))) popup->show();
    }

    Preview* Preview::create(int player, int mode, Style style) {
        auto* out = new Preview();
        out->init();
        out->autorelease();
        out->m_player = player;
        out->m_mode = mode;
        out->m_style = style;
        if (style == Style::Trail) {
            out->m_trail = CCDrawNode::create();
            out->addChild(out->m_trail);
        }
        out->m_body = CCNode::create();
        out->addChild(out->m_body, 1);
        out->update(0.f);
        out->scheduleUpdate();
        return out;
    }

    void Preview::update(float) {
        auto const look = Kit::get().resolve(m_player, m_mode, now(), true);
        if (!m_icon || !(look == m_look)) this->wear(look);
        paintIcon(m_icon, look);
        if (m_style != Style::Still) this->move(look);
    }

    void Preview::turnTo(int player, float scale, float delay) {
        this->stopAllActions();
        this->runAction(CCSequence::create(
            CCDelayTime::create(delay),
            CCEaseSineIn::create(CCScaleTo::create(.09f, scale * .02f, scale)),
            geode::cocos::CallFuncExt::create([this, player] {
                m_player = player;
                this->update(0.f);
                // The turn is the entrance, so no jump on top of it.
                m_popped = 0.0;
            }),
            CCEaseSineOut::create(CCScaleTo::create(.15f, scale, scale)),
            nullptr));
    }

    void Preview::wear(Resolved const& look) {
        if (!m_icon || look.icons != m_look.icons || look.recolor != m_look.recolor) {
            auto* custom = Kit::get().custom(m_player, m_mode, true);
            auto worn = custom ? custom::nameOf(custom) : std::to_string(look.icon);
            if (custom) worn.insert(0, "custom:");
            if (look.recolor) worn += ":recolor";
            if (!m_icon || worn != m_worn) {
                auto const type = MODE_TYPES[m_mode];
                if (m_icon) {
                    m_icon->removeFromParentAndCleanup(true);
                    m_popped = now();
                }
                m_worn = std::move(worn);
                m_icon = SimplePlayer::create(1);
                m_icon->updatePlayerFrame(look.icon, type);
                custom::wear(m_icon, custom);
                m_body->addChild(m_icon);
                // Waves are drawn small, so they may grow a little.
                placeIcon(m_icon, type, {0, 0}, {42.f, type == IconType::Robot || type == IconType::Spider ? 34.f : 30.f}, type == IconType::Wave ? 1.3f : 1.f);
                auto* extra = m_icon->m_detailSprite;
                m_painted = isPainted(m_icon->m_firstLayer, extra, m_player, m_mode, true);
                if (look.recolor) unpaint(m_icon->m_firstLayer, m_icon->m_secondLayer, extra, m_player, m_mode, true);
                if (m_style != Style::Still) {
                    if (type == IconType::Robot && m_icon->m_robotSprite) m_icon->m_robotSprite->runAnimation("run");
                    if (type == IconType::Spider && m_icon->m_spiderSprite) m_icon->m_spiderSprite->runAnimation("run");
                }
            }
        }

        m_icon->setColors(look.col1, look.col2);
        if (look.glow) m_icon->setGlowOutline(look.glowColor);
        else m_icon->disableGlowOutline();
        auto const extra = look.hasExtra ? look.extra : ccColor3B{255, 255, 255};
        if (m_icon->m_detailSprite) m_icon->m_detailSprite->setColor(extra);
        for (GJRobotSprite* robot : {m_icon->m_robotSprite, static_cast<GJRobotSprite*>(m_icon->m_spiderSprite)})
            if (robot && robot->m_extraSprite) robot->m_extraSprite->setColor(extra);
        m_look = look;
    }

    void Preview::move(Resolved const& look) {
        // Neighbours are a little out of step with each other.
        double const time = now() + m_mode * .35 + m_player * .6;
        float y = 0.f, rotation = 0.f;
        switch (MODE_TYPES[m_mode]) {
            case IconType::Cube: {
                // A jump with a quarter turn, then a moment on the ground.
                constexpr double CYCLE = 1.5, AIR = .5;
                double const part = std::fmod(time, CYCLE);
                // Every jump goes on from where the last one landed.
                rotation = static_cast<float>(std::fmod(std::floor(time / CYCLE), 4.0)) * 90.f;
                if (part < AIR) {
                    double const t = part / AIR;
                    y = static_cast<float>(4.0 * t * (1.0 - t)) * 20.f;
                    rotation += static_cast<float>(t) * 90.f;
                } else {
                    rotation += 90.f;
                }
                break;
            }
            case IconType::Ball:
                rotation = static_cast<float>(std::fmod(time * 220.0, 360.0));
                break;
            case IconType::Robot:
            case IconType::Spider:
                break;
            case IconType::Wave:
                if (m_trail) {
                    // Runs along the zigzag its trail is drawn from.
                    constexpr double STEP = 20.0;
                    double const way = std::fmod(time * 55.0, STEP * 2.0);
                    auto height = [](double at) {
                        at = std::fmod(at + STEP * 20.0, STEP * 2.0);
                        return static_cast<float>(std::abs(at - STEP) - STEP / 2.0);
                    };
                    y = height(way);
                    rotation = way < STEP ? 45.f : -45.f;
                    m_trail->clear();
                    bool const second = GameManager::get()->getGameVariable(GameVar::SwitchWaveTrailCol);
                    auto const flat = look.hasWave ? look.wave : second ? look.trail2 : look.trail1;
                    auto const color = ccc4FFromccc3B(flat);
                    CCPoint from{0.f, y};
                    for (double x = -std::fmod(way, STEP); from.x > -90.f; x -= STEP) {
                        CCPoint const to{static_cast<float>(x), height(way + x)};
                        m_trail->drawSegment(from, to, 3.f, color);
                        from = to;
                    }
                    paintTrail(m_trail, 0.f, 90.f, look.gradientWave, flat, 255);
                    break;
                }
                [[fallthrough]];
            default:
                y = 5.f + std::sin(static_cast<float>(std::fmod(time * 2.6, 6.2831853))) * 3.f;
                rotation = -std::cos(static_cast<float>(std::fmod(time * 2.6, 6.2831853))) * 5.f;
                break;
        }
        // A new icon jumps out for a moment.
        float const popped = static_cast<float>(now() - m_popped) / .28f;
        m_body->setScale(popped < 1.f ? 1.f + .35f * std::sin(popped * 3.14159265f) : 1.f);
        m_body->setPositionY(y);
        m_body->setRotation(rotation);

        if (m_trail && MODE_TYPES[m_mode] != IconType::Wave) {
            m_trail->clear();
            m_trail->setPositionY(y);
            if (look.hasTrail) drawTail(m_trail, 0.f, 90.f, 10.f, look.trail, .75f);
        }
    }

    LiveSwatch* LiveSwatch::create(ColorChoice const& choice, float size) {
        auto* out = new LiveSwatch();
        out->initWithSpriteFrameName("GJ_colorBtn_001.png");
        out->autorelease();
        out->setScale(size / out->getContentSize().width);
        out->choose(choice);
        out->scheduleUpdate();
        return out;
    }

    void LiveSwatch::choose(ColorChoice const& choice) {
        m_choice = choice;
        this->update(0.f);
    }

    void LiveSwatch::update(float) {
        this->setColor(m_choice.at(now()));
        paintGradient(this, this, this->getContentSize().height, m_choice.gradient());
    }
}
