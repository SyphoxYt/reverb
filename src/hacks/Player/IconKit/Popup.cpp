#include "Widgets.hpp"
#include "Custom.hpp"

#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/GJItemIcon.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/Popup.hpp>

#include <chrono>
#include <deque>
#include <unordered_map>

using namespace cocos2d;
using geode::cocos::CCMenuItemExt;

namespace reverb::iconkit {
    namespace {
        // Pages after the nine gamemodes.
        constexpr int TRAIL_PAGE = MODES;
        constexpr int DEATH_PAGE = MODES + 1;
        constexpr int MAIN_PAGE = -1;

        constexpr std::array<char const*, MODES + 2> PAGE_NAMES = {
            "iconkit.cube", "iconkit.ship", "iconkit.jetpack", "iconkit.ball", "iconkit.ufo", "iconkit.wave",
            "iconkit.robot", "iconkit.spider", "iconkit.swing", "iconkit.trail", "iconkit.death"
        };

        struct Option { char const* key; bool fallback = false; };
        struct Section { char const* name; std::vector<Option> options; };

        std::vector<Section> const& sections() {
            static std::vector<Section> const s_sections = {
                {"iconkit.general", {
                    {"player.hideplayer"}, {"player.ontop"}, {"level.noglow"}, {"player.customglow"},
                    {"player.ballrotation"}, {"player.noplatformersquish"}, {"player.nohidetrigger"}
                }},
                {"iconkit.randomiser", {
                    {"player.iconrandomiser"}, {"player.iconrandomiser.icons", true}, {"player.iconrandomiser.colors"}
                }},
                {"iconkit.effects", {
                    {"player.nodashfire"}, {"player.norobotfire"}, {"player.noswingfire"},
                    {"player.nospiderdash"}, {"player.nodeatheffect"}, {"player.norespawnflash"},
                    {"player.novehicleparticles"}, {"player.classicparticles"}, {"player.customparticlecolor"},
                    {"level.noportalcircle"}, {"level.nocircleeffect"}, {"level.noorbring"}
                }},
                {"iconkit.trails", {
                    {"player.notrail"}, {"player.alwaystrail"}, {"player.noghosttrail"},
                    {"player.forceghosttrail"}, {"player.trailcutting"}, {"player.notrailbehindwave"}
                }},
                {"iconkit.wave", {
                    {"player.nowavetrail"}, {"player.solidwavetrail"}, {"player.legacywavetrail"},
                    {"player.nowavetrailbehind"}, {"player.wavetrailondeath"}, {"player.customwavetrail"},
                    {"player.customwavetrail.nopulse"}, {"player.nowavepulse"}
                }}
            };
            return s_sections;
        }

        ui::ToggleComponent* findToggle(std::string_view key) {
            for (auto& tab : ui::Engine::get().getTabs())
                for (auto const& component : tab.getComponents())
                    if (auto* toggle = dynamic_cast<ui::ToggleComponent*>(component.get()); toggle && toggle->getId() == key)
                        return toggle;
            return nullptr;
        }

        void flip(Option const& option) {
            bool const value = !config::get<bool>(option.key, option.fallback);
            // Some features react to the menu toggle itself, so press that one.
            if (auto* toggle = findToggle(option.key)) {
                toggle->setValue(value);
                toggle->triggerCallback(value);
            } else {
                config::set<bool>(option.key, value);
            }
        }

        class KitPopup : public geode::Popup {
            static constexpr float HEIGHT = 300.f;
            static constexpr float GROUND_TOP = 232.f;

            float m_width = 540.f;
            CCNode* m_page = nullptr;
            // The moving icons and the round buttons. Only made again for
            // another page, the rest of a page is cheap.
            CCNode* m_head = nullptr;
            int m_headMode = MAIN_PAGE - 1;
            std::array<Preview*, MODES> m_previews{};
            // Icons already made for the grid. Loading them is the slow part,
            // so they are kept while this gamemode is open.
            std::unordered_map<int, geode::Ref<SimplePlayer>> m_shelf;
            int m_shelfMode = MAIN_PAGE;
            CCSprite* m_mark = nullptr;
            std::vector<CCSprite*> m_sky;
            std::vector<CCSprite*> m_ground;
            // Icons come in over a few frames, so a page full of them opens
            // without a hitch.
            std::deque<geode::Function<void()>> m_pending;
            double m_built = 0.0;
            // What plays its entrance on the next build: nothing, the part
            // below the tabs, or the whole page.
            enum class Enter { None, Content, Page } m_enter = Enter::Page;
            enum class Source { Auto, Stock, Custom } m_source = Source::Auto;
            bool m_closing = false;
            int m_player = 0;
            int m_mode = MAIN_PAGE;
            int m_tab = 0;
            int m_grid = -1;
            int m_section = 0;
            bool m_queued = false;

            bool init() override {
                // Fits 4:3 screens too, everything below is laid out from the
                // actual width.
                m_width = std::min(540.f, CCDirector::get()->getWinSize().width - 24.f);
                if (!Popup::init(m_width, HEIGHT, "GJ_square05.png")) return false;
                this->setID("icon-kit"_spr);
                this->buildStrip();
                this->build();
                this->scheduleUpdate();
                return true;
            }

            void keyBackClicked() override {
                if (m_mode == MAIN_PAGE) Popup::keyBackClicked();
                else this->go(MAIN_PAGE);
            }

            void onClose(CCObject*) override {
                if (m_closing) return;
                m_closing = true;
                m_pending.clear();
                this->runAction(CCFadeTo::create(.14f, 0));
                m_mainLayer->stopAllActions();
                m_mainLayer->runAction(CCSequence::create(
                    CCEaseIn::create(CCScaleTo::create(.14f, .6f * m_mainLayer->getScale()), 2.f),
                    geode::cocos::CallFuncExt::create([this] { Popup::onClose(nullptr); }),
                    nullptr));
            }

            // Buttons rebuild the page they sit on, so wait until the press
            // has been handled.
            void rebuild(Enter enter = Enter::None) {
                m_enter = std::max(m_enter, enter);
                if (m_queued) return;
                m_queued = true;
                geode::queueInMainThread([self = geode::Ref(this)] {
                    self->m_queued = false;
                    if (self->getParent() && !self->m_closing) self->build();
                });
            }

            void go(int mode) {
                m_mode = mode;
                this->openTab(0);
                this->rebuild(Enter::Page);
            }

            void openTab(int tab) {
                m_tab = tab;
                m_grid = -1;
                m_source = Source::Auto;
                this->rebuild(Enter::Content);
            }

            // Entrances, one item after the other.
            void enterPage(CCNode* node, float delay) { if (m_enter == Enter::Page) popIn(node, delay); }
            void enterContent(CCNode* node, float delay) { if (m_enter != Enter::None) popIn(node, delay); }

            void changed() {
                applyToLevel();
                this->rebuild();
            }

            // ---- The strip with the previews --------------------------------

            void buildStrip() {
                constexpr float LEFT = 6.f, TOP = HEIGHT - 7.f, BOTTOM = 207.f;
                float const width = m_width - LEFT * 2.f;

                // Both scroll, so there is always one more than fits.
                for (int i = 0; i < 2; ++i) m_sky.push_back(this->addTile("game_bg_01_001.png", {LEFT, GROUND_TOP}));
                float covered = 0.f;
                while (covered < width) {
                    if (!m_ground.empty()) covered += std::max(m_ground.front()->getContentSize().width, 16.f);
                    m_ground.push_back(this->addTile("groundSquare_01_001.png", {LEFT, BOTTOM}));
                }

                // Darker toward the edges, like the game's own ground.
                auto shade = [&](float y, float height, GLubyte top, GLubyte bottom) {
                    auto* node = CCLayerGradient::create({0, 0, 0, top}, {0, 0, 0, bottom});
                    node->ignoreAnchorPointForPosition(true);
                    node->setContentSize({width, height});
                    node->setPosition({LEFT, y});
                    m_mainLayer->addChild(node);
                };
                shade(BOTTOM, GROUND_TOP - BOTTOM, 0, 120);
                shade(GROUND_TOP, TOP - GROUND_TOP, 110, 0);
                auto* line = CCSprite::createWithSpriteFrameName("floorLine_01_001.png");
                line->setScaleX(width / line->getContentSize().width);
                line->setPosition({m_width / 2.f, GROUND_TOP});
                m_mainLayer->addChild(line);
            }

            CCSprite* addTile(char const* texture, CCPoint at) {
                auto* out = CCSprite::create(texture);
                out->setAnchorPoint({0, 0});
                out->setPosition(at);
                m_mainLayer->addChild(out);
                return out;
            }

            // Lays the tiles out `moved` units to the left and cuts off what
            // would stick out of the strip.
            void scroll(std::vector<CCSprite*> const& tiles, float full, float fromTop, float height, float scale, double moved) {
                constexpr float LEFT = 6.f;
                float const width = m_width - LEFT * 2.f;
                float const step = full * scale;
                float x = -static_cast<float>(std::fmod(moved, step));
                for (auto* tile : tiles) {
                    float const left = std::max(x, 0.f);
                    float const right = std::min(x + step, width);
                    tile->setVisible(right - left > .01f);
                    if (tile->isVisible()) {
                        tile->setTextureRect({(left - x) / scale, fromTop, (right - left) / scale, height / scale});
                        tile->setScale(scale);
                        tile->setPositionX(LEFT + left);
                    }
                    x += step;
                }
            }

            void update(float dt) override {
                ColorChoice drift;
                drift.effect = Effect::RGB;
                drift.speed = .12f;
                auto const color = drift.at(now());
                auto dark = [](GLubyte value) { return static_cast<GLubyte>(value * .75f); };
                for (auto* tile : m_sky) tile->setColor({dark(color.r), dark(color.g), dark(color.b)});
                for (auto* tile : m_ground) tile->setColor(color);

                float const sky = m_sky.front()->getTexture()->getContentSize().width;
                this->scroll(m_sky, sky, sky * .4f, HEIGHT - 7.f - GROUND_TOP, (m_width - 12.f) / sky, now() * 9.0);
                this->scroll(m_ground, m_ground.front()->getTexture()->getContentSize().width, 0.f, GROUND_TOP - 207.f, 1.f, now() * 55.0);

                // A fixed amount would be nothing at 60 FPS and a visible drop
                // at 720, so this takes a share of the frame.
                if (m_pending.empty()) return;
                auto const start = now();
                double const budget = std::clamp(dt * .25, .0004, .003);
                do {
                    auto next = std::move(m_pending.front());
                    m_pending.pop_front();
                    next();
                } while (!m_pending.empty() && now() - start < budget);
            }

            // ---- Pages ------------------------------------------------------

            void build() {
                m_pending.clear();
                if (m_shelfMode != m_mode) m_shelf.clear();
                m_shelfMode = m_mode;
                geode::Ref<CCNode> const old = m_page;
                if (old) old->removeFromParentAndCleanup(true);
                m_built = now();
                m_page = CCNode::create();
                m_page->setContentSize({m_width, HEIGHT});
                m_mainLayer->addChild(m_page, 2);
                m_mark = nullptr;
                m_closeBtn->setVisible(m_mode == MAIN_PAGE);
                if (m_headMode != m_mode) {
                    geode::Ref<CCNode> const oldHead = m_head;
                    if (oldHead) oldHead->removeFromParentAndCleanup(true);
                    m_headMode = m_mode;
                    m_head = CCNode::create();
                    m_mainLayer->addChild(m_head, 1);
                    if (m_mode == MAIN_PAGE) this->buildMainHead();
                    else this->buildPreviews();
                }
                if (m_mode == MAIN_PAGE) this->buildMain();
                else this->buildEditor();
                m_enter = Enter::None;
            }

            void buildMainHead() {
                auto* open = addMenu(m_head, 0);
                float const fit = std::min(1.f, m_width / 500.f);
                for (int m = 0; m < MODES; ++m) {
                    CCPoint const at{m_width * (.115f + .0965f * m), GROUND_TOP + 15.5f};
                    // The whole column is a button too.
                    auto* area = CCNode::create();
                    area->setContentSize({48.f * fit, 78.f});
                    area->setAnchorPoint({.5f, .5f});
                    addTo(open, CCMenuItemExt::createSpriteExtra(area, [this, m](auto*) { this->go(m); }), at.x, at.y + 4.f);

                    auto* preview = Preview::create(m_player, m, Preview::Style::Moving);
                    preview->setPosition(at);
                    preview->setScale(fit);
                    m_head->addChild(preview, 1);
                    m_previews[m] = preview;
                    this->enterPage(preview, .025f * m);
                }

                auto* pages = addMenu(m_head);
                constexpr int BUTTONS = MODES + 3;
                float const step = (m_width - 56.f) / (BUTTONS - 1);
                float const size = std::min(36.f, step - 4.f);
                // The icons share this circle inside the button's border.
                float const inside = size * .82f;
                auto round = [&](CCNode* icon, bool on, int slot, geode::Function<void()> callback) {
                    auto* button = roundButton(icon, on, size, std::move(callback));
                    addTo(pages, button, 28.f + step * slot, 184.f);
                    this->enterPage(button, .04f + .018f * slot);
                };
                for (int m = 0; m < MODES; ++m) {
                    auto* icon = SimplePlayer::create(1);
                    icon->updatePlayerFrame(1, MODE_TYPES[m]);
                    icon->setColors({175, 175, 175}, {255, 255, 255});
                    // Corner to corner inside the circle. In a node of its own,
                    // because the button centres what it is given.
                    auto const drawn = iconBounds(icon, MODE_TYPES[m]).size;
                    placeIcon(icon, MODE_TYPES[m], {0, 0}, drawn, inside / std::hypot(drawn.width, drawn.height));
                    auto* face = CCNode::create();
                    face->addChild(icon);
                    round(face, false, m, [this, m] { this->go(m); });
                }
                auto* trail = CCNode::create();
                auto* tail = CCDrawNode::create();
                drawTail(tail, 1.f, 12.f, 6.f, {255, 255, 255}, .9f);
                auto* cube = SimplePlayer::create(1);
                cube->setColors({175, 175, 175}, {255, 255, 255});
                cube->setScale(.42f);
                cube->setPositionX(4.f);
                trail->addChild(tail);
                trail->addChild(cube);
                round(trail, false, MODES, [this] { this->go(TRAIL_PAGE); });
                auto* star = CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png");
                star->setScale(inside * .74f / star->getContentSize().width);
                round(star, false, MODES + 1, [this] { this->go(DEATH_PAGE); });
                // Which player the previews show and the pages edit.
                auto* number = CCLabelBMFont::create(m_player == 1 ? "2" : "1", "goldFont.fnt");
                number->setScale(inside * .66f / number->getContentSize().height);
                // Nothing else on this page depends on the player.
                round(number, false, MODES + 2, [this, number, fit] {
                    m_player = 1 - m_player;
                    number->setString(m_player == 1 ? "2" : "1");
                    for (int m = 0; m < MODES; ++m) m_previews[m]->turnTo(m_player, fit, .015f * m);
                });
            }

            void buildMain() {
                // Feature toggles by section.
                constexpr float SIDE = 110.f, TOP = 162.f, BOTTOM = 9.f;
                addPanel(m_page, {9.f, BOTTOM, SIDE, TOP - BOTTOM});
                addPanel(m_page, {SIDE + 15.f, BOTTOM, m_width - SIDE - 24.f, TOP - BOTTOM});
                auto const& all = sections();
                auto* tabs = addMenu(m_page);
                for (int i = 0; i < static_cast<int>(all.size()); ++i) {
                    auto* tab = textButton(all[i].name, {SIDE - 8.f, 27.f}, i == m_section ? Style::Cyan : Style::Green, [this, i] {
                        if (m_section == i) return;
                        m_section = i;
                        this->rebuild(Enter::Content);
                    });
                    addTo(tabs, tab, 9.f + SIDE / 2.f, 144.f - 29.3f * i);
                    this->enterPage(tab, .06f + .025f * i);
                }

                float const left = SIDE + 15.f;
                float const width = m_width - SIDE - 24.f;
                auto* title = makeLabel(all[m_section].name, width * .6f, 21.f, "goldFont.fnt");
                title->setPosition({left + width / 2.f, 147.f});
                m_page->addChild(title, 2);
                // What is left on each side, read before the title pops in.
                float const room = (width - title->getScaledContentSize().width) / 2.f;
                this->enterContent(title, 0.f);
                for (int side : {-1, 1}) {
                    // Lines from the title to the sides of the panel.
                    auto* line = CCSprite::createWithSpriteFrameName("floorLine_01_001.png");
                    line->setScaleX((room - 14.f) / line->getContentSize().width);
                    line->setOpacity(110);
                    line->setPosition({left + width / 2.f + side * (width - room) / 2.f, 147.f});
                    m_page->addChild(line, 1);
                }

                // Few options get big buttons, so the panel is always full.
                auto* grid = addMenu(m_page);
                auto const& options = all[m_section].options;
                int const count = static_cast<int>(options.size());
                int const columns = count <= 3 ? 1 : count <= 6 ? 2 : 3;
                int const rows = (count + columns - 1) / columns;
                float const column = width / columns;
                float const row = 124.f / rows;
                for (int i = 0; i < count; ++i) {
                    auto const option = options[i];
                    auto style = [option] { return config::get<bool>(option.key, option.fallback) ? Style::Green : Style::Blue; };
                    // Only this button changes, the page stays as it is.
                    auto self = std::make_shared<CCMenuItemSpriteExtra*>(nullptr);
                    auto* button = textButton(option.key, {std::min(column - 6.f, 280.f), std::min(row - 4.f, 36.f)}, style(), [option, style, self] {
                        flip(option);
                        restyle(*self, style());
                    });
                    *self = button;
                    addTo(grid, button, left + column * (i % columns + .5f), 133.f - row * (i / columns + .5f));
                    this->enterContent(button, .02f + .016f * (i % columns + i / columns));
                }
            }

            // Player 1 on the left, player 2 on the right.
            void buildPreviews() {
                int const shown = m_mode < MODES ? m_mode : 0;
                for (int p = 0; p < 2; ++p) {
                    auto* preview = Preview::create(p, shown, Preview::Style::Trail);
                    preview->setPosition({m_width * (p ? .74f : .3f), GROUND_TOP + (shown == WAVE_MODE ? 32.f : 15.5f)});
                    m_head->addChild(preview);
                    m_previews[p] = preview;
                    this->enterPage(preview, .05f * p);
                }
            }

            struct Tab {
                enum Kind { Icons, Colors, ShipFire, Trail, Death };
                char const* name;
                Kind kind;
                Part part = Part::Col1;
            };

            std::vector<Tab> tabs() const {
                if (m_mode == TRAIL_PAGE) return {{"iconkit.trail", Tab::Trail}, {"iconkit.trail-color", Tab::Colors, Part::Trail}};
                if (m_mode == DEATH_PAGE) return {{"iconkit.death", Tab::Death}};
                std::vector<Tab> out = {
                    {"iconkit.icons", Tab::Icons},
                    {"iconkit.col1", Tab::Colors, Part::Col1},
                    {"iconkit.col2", Tab::Colors, Part::Col2},
                    {"iconkit.glow", Tab::Colors, Part::Glow},
                    {"iconkit.extra", Tab::Colors, Part::Extra}
                };
                if (m_mode == SHIP_MODE) out.push_back({"iconkit.ship-fire", Tab::ShipFire});
                if (m_mode == WAVE_MODE) out.push_back({"iconkit.wave-trail", Tab::Colors, Part::Wave});
                return out;
            }

            void buildEditor() {
                auto& kit = Kit::get();
                // This can run before their own update, and the colour page
                // asks them whether the icon is painted.
                for (int p = 0; p < 2; ++p) m_previews[p]->update(0.f);
                auto* top = addMenu(m_page, 5);

                auto* arrow = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
                arrow->setScale(.8f);
                addTo(top, CCMenuItemExt::createSpriteExtra(arrow, [this](auto*) { this->go(MAIN_PAGE); }), 14.f, HEIGHT - 16.f);
                auto* title = makeLabel(PAGE_NAMES[m_mode], 110.f, 18.f, "goldFont.fnt");
                title->setAnchorPoint({0.f, .5f});
                title->setPosition({32.f, HEIGHT - 19.f});
                m_page->addChild(title, 2);
                this->enterPage(title, .03f);

                // Death effects belong to the profile, not to a player.
                bool const hasPlayers = m_mode != DEATH_PAGE;
                for (int p = 0; p < 2; ++p) {
                    float const x = m_width * (p ? .74f : .3f);
                    if (!hasPlayers) continue;
                    addTo(top, textButton(p ? "iconkit.p2" : "iconkit.p1", {82.f, 20.f}, m_player == p ? Style::Green : Style::Gray, [this, p] {
                        m_player = p;
                        this->rebuild();
                    }), x, 219.f);
                }
                if (hasPlayers) {
                    auto* link = CCSprite::createWithSpriteFrameName("gj_linkBtn_001.png");
                    link->setScale(27.f / link->getContentSize().width);
                    if (!kit.linked) link->setColor({120, 120, 120});
                    addTo(top, CCMenuItemExt::createSpriteExtra(link, [this](auto*) {
                        Kit::get().setLinked(!Kit::get().linked);
                        this->changed();
                    }), m_width / 2.f, 271.f);

                    auto* pair = CCNode::create();
                    for (int p = 0; p < 2; ++p) {
                        auto* cube = SimplePlayer::create(1);
                        auto const look = kit.resolve(p, 0, now(), true);
                        cube->setColors(look.col1, look.col2);
                        cube->setScale(.3f);
                        cube->setPosition({p ? 5.f : -5.f, p ? -4.f : 4.f});
                        pair->addChild(cube);
                    }
                    addTo(top, roundButton(pair, true, 27.f, [this] {
                        Kit::get().swapPlayers();
                        this->changed();
                    }), m_width / 2.f, 239.f);
                }

                auto const all = this->tabs();
                int const count = static_cast<int>(all.size());
                m_tab = std::min(m_tab, count - 1);
                auto* row = addMenu(m_page);
                float const step = std::min((m_width - 20.f) / count, 130.f);
                for (int i = 0; i < count; ++i) {
                    auto* tab = textButton(all[i].name, {std::min(step - 5.f, 120.f), 27.f}, i == m_tab ? Style::Green : Style::Gray, [this, i] {
                        if (m_tab != i) this->openTab(i);
                    }, true);
                    addTo(row, tab, m_width / 2.f + step * (i - (count - 1) / 2.f), 188.f);
                    this->enterPage(tab, .03f * i);
                }

                auto const& tab = all[m_tab];
                switch (tab.kind) {
                    case Tab::Icons:
                        this->buildGrid({
                            MODE_TYPES[m_mode], kit.icon(m_player, m_mode, true), kit.custom(m_player, m_mode, true),
                            [this](int id) { Kit::get().setIcon(m_player, m_mode, id); },
                            [this](IconInfo* icon) { Kit::get().setCustom(m_player, m_mode, custom::nameOf(icon)); }
                        });
                        break;
                    // More Icons keeps one trail, fire and death effect, which
                    // both players share. Saving marks the kit as used.
                    case Tab::ShipFire:
                        this->buildGrid({
                            IconType::ShipFire, kit.shipFire(m_player), custom::active(IconType::ShipFire),
                            [this](int id) {
                                custom::setActive(nullptr, IconType::ShipFire);
                                Kit::get().setShipFire(m_player, id);
                            },
                            [](IconInfo* icon) {
                                custom::setActive(icon, IconType::ShipFire);
                                Kit::get().save();
                            }
                        });
                        break;
                    case Tab::Trail:
                        this->buildGrid({
                            IconType::Special, kit.trail(m_player), custom::active(IconType::Special),
                            [this](int id) {
                                custom::setActive(nullptr, IconType::Special);
                                Kit::get().setTrail(m_player, id);
                            },
                            [](IconInfo* icon) {
                                custom::setActive(icon, IconType::Special);
                                Kit::get().save();
                            }
                        });
                        break;
                    case Tab::Death:
                        this->buildGrid({
                            IconType::DeathEffect, std::max(1, GameManager::get()->getPlayerDeathEffect()),
                            custom::active(IconType::DeathEffect),
                            [](int id) {
                                custom::setActive(nullptr, IconType::DeathEffect);
                                auto* gm = GameManager::get();
                                gm->setPlayerDeathEffect(id);
                                gm->loadDeathEffect(id);
                            },
                            [](IconInfo* icon) { custom::setActive(icon, IconType::DeathEffect); }
                        });
                        break;
                    case Tab::Colors: this->buildColors(tab.part); break;
                }
            }

            // Moves the corner brackets. Picking something only moves these, so
            // a click doesn't have to build the page again.
            void select(CCPoint at, float size) {
                if (m_mark) {
                    m_mark->stopActionByTag(1);
                    auto* glide = CCEaseOut::create(CCMoveTo::create(.14f, at), 3.f);
                    glide->setTag(1);
                    m_mark->runAction(glide);
                    return;
                }
                m_mark = CCSprite::createWithSpriteFrameName("GJ_select_001.png");
                m_page->addChild(m_mark, 4);
                float const scale = size / m_mark->getContentSize().width;
                m_mark->setScale(scale);
                m_mark->setPosition(at);
                // Breathes, so the choice stands out in a full page.
                m_mark->runAction(CCRepeatForever::create(CCSequence::create(
                    CCEaseInOut::create(CCScaleTo::create(.55f, scale * 1.08f), 2.f),
                    CCEaseInOut::create(CCScaleTo::create(.55f, scale), 2.f),
                    nullptr)));
            }

            struct Choices {
                IconType type;
                int id;            // What is worn now
                IconInfo* custom;  // or this, when there is one
                geode::Function<void(int)> pickStock;
                geode::Function<void(IconInfo*)> pickCustom;
            };

            void buildGrid(Choices given) {
                constexpr int COLUMNS = 13, ROWS = 4, PER_PAGE = COLUMNS * ROWS;
                constexpr float LEFT = 32.f, ROW = 34.5f, BAR = 19.5f;
                float const column = (m_width - LEFT * 2.f) / COLUMNS;
                float const box = std::min(column, ROW);
                addPanel(m_page, {LEFT - 3.f, 9.f, m_width - LEFT * 2.f + 6.f, 161.f});

                auto const choices = std::make_shared<Choices>(std::move(given));
                auto const type = choices->type;
                if (m_source == Source::Auto) m_source = choices->custom ? Source::Custom : Source::Stock;
                bool const customs = m_source == Source::Custom;

                // The bar below the icons: whose icons, which page, the folder.
                auto* bar = addMenu(m_page);
                for (bool custom : {false, true}) {
                    addTo(bar, textButton(custom ? "iconkit.custom" : "iconkit.stock", {70.f, 18.f}, custom == customs ? Style::Cyan : Style::Gray, [this, custom] {
                        if ((m_source == Source::Custom) == custom) return;
                        m_source = custom ? Source::Custom : Source::Stock;
                        m_grid = -1;
                        this->rebuild(Enter::Content);
                    }), LEFT + 36.f + (custom ? 73.f : 0.f), BAR);
                }
                if (customs && custom::available()) {
                    addTo(bar, textButton("iconkit.open-folder", {90.f, 18.f}, Style::Green, [type] {
                        custom::openFolder(type);
                    }), m_width - LEFT - 46.f, BAR);
                }

                auto* gm = GameManager::get();
                auto const icons = customs ? custom::list(type) : std::vector<IconInfo*>();
                int const count = customs ? static_cast<int>(icons.size()) : gm->countForType(type);
                if (customs && count == 0) return this->buildNoCustom();

                // Counted from 0; GD's own ids start at 1.
                int selected = choices->custom ? -1 : choices->id - 1;
                if (customs) {
                    auto const at = std::ranges::find(icons, choices->custom);
                    selected = at == icons.end() ? -1 : static_cast<int>(at - icons.begin());
                }
                int const pages = std::max(1, (count + PER_PAGE - 1) / PER_PAGE);
                if (m_grid < 0) m_grid = std::max(selected, 0) / PER_PAGE;
                m_grid = std::clamp(m_grid, 0, pages - 1);

                auto* grid = addMenu(m_page);
                bool const wearable = m_mode < MODES && type == MODE_TYPES[m_mode];
                auto const look = Kit::get().resolve(m_player, wearable ? m_mode : 0, now(), true);
                bool const enter = m_enter != Enter::None;
                int const first = m_grid * PER_PAGE;
                for (int slot = 0; slot < std::min(PER_PAGE, count - first); ++slot) {
                    int const index = first + slot;
                    auto* custom = customs ? icons[index] : nullptr;
                    CCPoint const at{LEFT + column * (slot % COLUMNS + .5f), 152.f - ROW * (slot / COLUMNS)};
                    if (index == selected) this->select(at, box);

                    m_pending.push_back([=, this] {
                        int const id = index + 1;
                        bool const open = custom || gm->isIconUnlocked(id, type);
                        auto* cell = CCNode::create();
                        cell->setContentSize({column, ROW});
                        cell->setAnchorPoint({.5f, .5f});
                        CCPoint const middle = cell->getContentSize() / 2.f;
                        if (wearable) {
                            auto& kept = m_shelf[custom ? -id : id];
                            if (!kept) {
                                kept = SimplePlayer::create(1);
                                kept->updatePlayerFrame(custom ? 1 : id, type);
                                custom::wear(kept, custom);
                            }
                            auto* player = kept.data();
                            player->removeFromParentAndCleanup(false);
                            if (open) player->setColors(look.col1, look.col2);
                            else player->setColors({70, 70, 70}, {95, 95, 95});
                            placeIcon(player, type, middle, {column * .8f, ROW * .78f}, 1.1f);
                            cell->addChild(player);
                        } else {
                            CCSprite* picture = nullptr;
                            if (custom) picture = custom::picture(custom);
                            else if (auto* item = GJItemIcon::createBrowserItem(gm->iconTypeToUnlockType(type), id)) {
                                if (!open) item->changeToLockedState(1.f);
                                picture = item;
                            }
                            if (!picture) return;
                            auto const size = picture->getContentSize();
                            picture->setScale(box * .78f / std::max({size.width, size.height, 1.f}));
                            picture->setPosition(middle);
                            cell->addChild(picture);
                        }
                        if (wearable && !open) {
                            auto* lock = CCSprite::createWithSpriteFrameName("GJ_lock_001.png");
                            lock->setScale(box * .4f / lock->getContentSize().height);
                            lock->setPosition(middle);
                            cell->addChild(lock, 1);
                        }

                        auto* item = CCMenuItemExt::createSpriteExtra(cell, [this, choices, custom, id, at, box](auto*) {
                            if (custom) choices->pickCustom(custom);
                            else choices->pickStock(id);
                            applyToLevel();
                            this->select(at, box);
                        });
                        item->setEnabled(open);
                        addTo(grid, item, at.x, at.y);
                        // A wave from the top left corner, less the time
                        // loading already took.
                        if (enter) popIn(item, .009f * (slot % COLUMNS + slot / COLUMNS * 2) - static_cast<float>(now() - m_built));
                    });
                }

                if (pages < 2) return;
                for (int side : {-1, 1}) {
                    auto* sprite = CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
                    sprite->setFlipX(side > 0);
                    sprite->setScale(.55f);
                    addTo(grid, CCMenuItemExt::createSpriteExtra(sprite, [this, side, pages](auto*) {
                        m_grid = (m_grid + side + pages) % pages;
                        this->rebuild(Enter::Content);
                    }), side < 0 ? 17.f : m_width - 17.f, 92.f);
                }
                auto* number = CCLabelBMFont::create(fmt::format("{} / {}", m_grid + 1, pages).c_str(), "bigFont.fnt");
                number->setScale(.42f);
                number->setPosition({m_width / 2.f, BAR});
                m_page->addChild(number, 2);
            }

            void buildNoCustom() {
                bool const ready = custom::available();
                auto* title = makeLabel(ready ? "iconkit.no-custom" : "iconkit.need-more-icons", m_width - 100.f, 20.f, "goldFont.fnt");
                title->setPosition({m_width / 2.f, 112.f});
                m_page->addChild(title, 2);
                this->enterContent(title, 0.f);
                if (ready) {
                    auto* hint = makeLabel("iconkit.no-custom-hint", m_width - 100.f, 14.f);
                    hint->setPosition({m_width / 2.f, 88.f});
                    m_page->addChild(hint, 2);
                    this->enterContent(hint, .05f);
                    return;
                }
                auto* button = textButton("iconkit.get-more-icons", {160.f, 30.f}, Style::Green, [] { custom::openModPage(); });
                addTo(addMenu(m_page), button, m_width / 2.f, 80.f);
                this->enterContent(button, .05f);
            }

            void buildColors(Part part) {
                auto& kit = Kit::get();
                int const mode = m_mode < MODES ? m_mode : 0;
                bool const perPlayer = part == Part::Wave || part == Part::Trail;

                addPanel(m_page, {9.f, 9.f, m_width - 18.f, 161.f});
                // The layout is drawn for a 540 wide window and shrinks with it.
                float const unit = std::min(1.f, (m_width - 18.f) / 522.f);
                auto px = [unit](float x) { return 9.f + x * unit; };
                auto py = [unit](float y) { return 170.f - y * unit; };

                // Picking a colour for a painted icon means that it should get
                // that colour. Col 1 and Col 2 recolour the picture, Extra
                // tints it as it was drawn, so the last one picked counts.
                bool const main = part == Part::Col1 || part == Part::Col2;
                bool const painted = (main || part == Part::Extra) && m_mode < MODES && m_previews[m_player]->painted();
                bool const recolored = kit.resolve(m_player, mode, 0, true).recolor;

                CCPoint const boxes{px(344.f), py(124.f)};
                bool enabled = true;
                if (part == Part::Glow) {
                    enabled = kit.resolve(m_player, mode, 0, true).glow;
                    addCheckbox(m_page, "iconkit.glow-on", boxes, enabled, [this](bool on) {
                        Kit::get().setGlow(m_player, on);
                        this->changed();
                    });
                } else if (part == Part::Extra || perPlayer) {
                    enabled = kit.overridden(m_player, mode, part);
                    addCheckbox(m_page, "iconkit.override", boxes, enabled, [this, mode, part, painted](bool on) {
                        Kit::get().setOverride(m_player, mode, part, on);
                        if (painted && on) Kit::get().setRecolor(m_player, mode, false);
                        this->changed();
                    });
                }
                if (!perPlayer) {
                    addCheckbox(m_page, "iconkit.same-colors", {boxes.x, py(143.f)}, kit.sharedColors, [this, mode](bool on) {
                        Kit::get().setSharedColors(on, mode);
                        this->changed();
                    });
                }

                // Gives the picture its own colours back.
                if (painted && main) {
                    addCheckbox(m_page, "iconkit.recolor", boxes, recolored, [this, mode](bool on) {
                        Kit::get().setRecolor(m_player, mode, on);
                        this->changed();
                    });
                }

                if (part == Part::Wave) {
                    // Reverb's own hack, the same switch as in the main menu.
                    constexpr auto SOLID = "player.solidwavetrail";
                    addCheckbox(m_page, SOLID, {boxes.x, py(143.f)}, config::get<bool>(SOLID, false), [](bool) {
                        flip({SOLID});
                    });
                }

                auto const current = kit.color(m_player, mode, part);
                auto* gm = GameManager::get();
                GLubyte const opacity = enabled ? 255 : 90;
                auto* grid = addMenu(m_page);
                grid->setEnabled(enabled);
                float const size = 16.f * unit;
                float const bracket = 19.f * unit;

                // Takes the stored effect settings along, so going back to a
                // fade later still has its colours.
                auto choose = [this, mode, part, bracket, painted, recolored, main](Effect effect, int index, CCPoint at) {
                    auto choice = Kit::get().color(m_player, mode, part);
                    choice.effect = effect;
                    if (index >= 0) choice.index = index;
                    Kit::get().setColor(m_player, mode, part, choice);
                    if (painted && recolored != main) {
                        Kit::get().setRecolor(m_player, mode, main);
                        return this->changed();
                    }
                    applyToLevel();
                    this->select(at, bracket);
                };

                for (auto const& swatch : paletteSwatches()) {
                    auto* sprite = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
                    sprite->setScale(size / sprite->getContentSize().width);
                    sprite->setColor(gm->colorForIdx(swatch.index));
                    sprite->setOpacity(opacity);
                    CCPoint const at{
                        px(18.f + 18.f * swatch.column + 8.f * (swatch.column / 4)),
                        py(18.f + 18.5f * swatch.row + (swatch.row > 2 ? 9.f : 0.f))
                    };
                    auto* item = CCMenuItemExt::createSpriteExtra(sprite, [choose, index = swatch.index, at](auto*) {
                        choose(Effect::Solid, index, at);
                    });
                    addTo(grid, item, at.x, at.y);
                    this->enterContent(item, .008f * (swatch.column + swatch.row));
                    if (enabled && current.effect == Effect::Solid && current.index == swatch.index) this->select(at, bracket);
                }

                // The game draws the normal trail in one colour.
                bool const gradients = part != Part::Trail;
                std::vector<CCNode*> names;
                float nameScale = 1.f;
                for (int e = 1; e < (gradients ? EFFECTS : EFFECTS - 1); ++e) {
                    auto choice = current;
                    choice.effect = static_cast<Effect>(e);
                    // Two rows of three.
                    float const top = 53.f * ((e - 1) / 3);
                    CCPoint const at{px(361.f + 64.f * ((e - 1) % 3)), py(top + 30.f)};

                    auto* name = makeLabel(effectName(choice.effect), 54.f * unit, 12.f * unit);
                    name->setPosition({at.x, py(top + 13.f)});
                    m_page->addChild(name, 2);
                    names.push_back(name);
                    nameScale = std::min(nameScale, name->getScale());

                    auto* live = LiveSwatch::create(choice, size);
                    live->setOpacity(opacity);
                    addTo(grid, CCMenuItemExt::createSpriteExtra(live, [choose, effect = choice.effect, at](auto*) {
                        choose(effect, -1, at);
                    }), at.x, at.y);
                    if (enabled && current.effect == choice.effect) this->select(at, bracket);

                    auto* plus = CCSprite::createWithSpriteFrameName("GJ_plus3Btn_001.png");
                    plus->setScale(size * .95f / plus->getContentSize().width);
                    plus->setOpacity(opacity);
                    addTo(grid, CCMenuItemExt::createSpriteExtra(plus, [this, mode, part, painted, main, effect = choice.effect](auto*) {
                        auto edit = Kit::get().color(m_player, mode, part);
                        edit.effect = effect;
                        // Changing an effect's settings also picks it. This
                        // page waits for the settings to close: buttons made
                        // while they are open would take their clicks.
                        openEffectSettings(edit,
                            [player = m_player, mode, part, painted, main](ColorChoice const& edited) {
                                Kit::get().setColor(player, mode, part, edited);
                                if (painted) Kit::get().setRecolor(player, mode, main);
                                applyToLevel();
                            },
                            [self = geode::Ref(this)] { self->rebuild(); });
                    }), at.x, py(top + 49.f));
                }
                // All the same size, as small as the longest one needs.
                for (auto* name : names) name->setScale(nameScale);
            }

        public:
            static KitPopup* create() {
                auto* out = new KitPopup();
                if (out->init()) {
                    out->autorelease();
                    return out;
                }
                delete out;
                return nullptr;
            }
        };
    }

    void openEditor() {
        Kit::get().pullFromGame();
        if (auto* popup = KitPopup::create()) popup->show();
    }
}

namespace reverb::hacks::Player {
    class $hack(PauseIconChanger) {
        void init() override {
            config::setIfEmpty("player.pause-icon-changer", true);
            ui::MenuTab::find("tab.player")->addToggle("player.pause-icon-changer")
                ->handleKeybinds()->setDescription();
            config::addDelegate("player.pause-icon-changer", [] { iconkit::applyToLevel(); });
        }

        [[nodiscard]] const char* getId() const override { return "Pause Icon Changer"; }
    };

    REGISTER_HACK(PauseIconChanger)

    class $modify(PauseIconKitHook, PauseLayer) {
        void customSetup() override {
            PauseLayer::customSetup();
            if (!config::get<bool>("player.pause-icon-changer", true)) return;

            auto* base = geode::CircleButtonSprite::create(nullptr, geode::CircleBaseColor::Green, geode::CircleBaseSize::Small);
            if (!base) return;
            // The preview has no content size, so it can't be the button's own
            // top sprite: the button would scale it to infinity.
            auto* cube = iconkit::Preview::create(0, 0, iconkit::Preview::Style::Still);
            cube->setScale(.55f);
            cube->setPosition(base->getContentSize() / 2.f);
            base->addChild(cube, 1);

            auto* button = CCMenuItemExt::createSpriteExtra(base, [](auto*) { iconkit::openEditor(); });
            button->setID("icon-kit-btn"_spr);

            auto* side = this->getChildByID("left-button-menu");
            if (!side) side = this->getChildByID("right-button-menu");
            if (side) {
                side->addChild(button);
                side->updateLayout();
            } else {
                auto* own = CCMenu::create();
                own->setID("icon-kit-menu"_spr);
                own->setPosition({36.f, 60.f});
                own->addChild(button);
                this->addChild(own);
            }
        }
    };
}
