#include "Kit.hpp"
#include "Custom.hpp"

#include <modules/config/config.hpp>

#include <Geode/binding/GameManager.hpp>

#include <chrono>
#include <cmath>
#include <random>

namespace reverb::iconkit {
    namespace {
        constexpr auto SAVE_KEY = "icon-kit";

        cocos2d::ccColor3B hsv(double hue, double saturation, double value) {
            hue -= std::floor(hue);
            auto channel = [&](double n) {
                double const k = std::fmod(n + hue * 6.0, 6.0);
                return static_cast<GLubyte>(std::lround(
                    (value - value * saturation * std::clamp(std::min(k, 4.0 - k), 0.0, 1.0)) * 255.0));
            };
            return {channel(5), channel(3), channel(1)};
        }

        cocos2d::ccColor3B mix(cocos2d::ccColor3B a, cocos2d::ccColor3B b, double amount) {
            // Ease in and out, so a fade rests on each colour for a moment.
            amount = amount * amount * (3.0 - 2.0 * amount);
            auto channel = [amount](GLubyte x, GLubyte y) {
                return static_cast<GLubyte>(std::lround(x + (y - x) * amount));
            };
            return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
        }

        int toHex(cocos2d::ccColor3B c) { return c.r << 16 | c.g << 8 | c.b; }
        cocos2d::ccColor3B fromHex(int v) {
            return {static_cast<GLubyte>(v >> 16), static_cast<GLubyte>(v >> 8), static_cast<GLubyte>(v)};
        }

        matjson::Value write(ColorChoice const& choice) {
            return matjson::makeObject({
                {"effect", static_cast<int>(choice.effect)},
                {"index", choice.index},
                {"a", toHex(choice.colors[0])},
                {"b", toHex(choice.colors[1])},
                {"c", toHex(choice.colors[2])},
                {"speed", choice.speed},
                {"inverted", choice.inverted}
            });
        }

        ColorChoice read(matjson::Value const& json) {
            ColorChoice choice;
            choice.effect = static_cast<Effect>(std::clamp<int>(json["effect"].asInt().unwrapOr(0), 0, EFFECTS - 1));
            choice.index = std::clamp<int>(json["index"].asInt().unwrapOr(0), 0, 106);
            choice.colors[0] = fromHex(json["a"].asInt().unwrapOr(toHex(choice.colors[0])));
            choice.colors[1] = fromHex(json["b"].asInt().unwrapOr(toHex(choice.colors[1])));
            choice.colors[2] = fromHex(json["c"].asInt().unwrapOr(toHex(choice.colors[2])));
            choice.speed = std::clamp(static_cast<float>(json["speed"].asDouble().unwrapOr(1.0)), 0.05f, 10.f);
            choice.inverted = json["inverted"].asBool().unwrapOr(false);
            return choice;
        }

        ColorChoice solid(int index) {
            ColorChoice choice;
            choice.index = index;
            return choice;
        }

        // GD draws the second player with the two main colours the other way
        // round.
        Part mirrored(Part part) {
            if (part == Part::Col1) return Part::Col2;
            if (part == Part::Col2) return Part::Col1;
            return part;
        }

        // With the feature off, levels show GD's own look.
        bool enabled() { return config::get<bool>("player.pause-icon-changer", true); }

        // Trails belong to a player, not to a gamemode.
        bool perPlayer(Part part) { return part == Part::Wave || part == Part::Trail; }
    }

    double now() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    cocos2d::ccColor3B ColorChoice::at(double seconds) const {
        // Inverted starts half a cycle away, so two parts on the same effect
        // can show opposite colours.
        double const phase = seconds * speed * 0.2 + (inverted ? 0.5 : 0.0);
        switch (effect) {
            case Effect::Solid: return GameManager::get()->colorForIdx(index);
            case Effect::RGB: return hsv(phase, 1.0, 1.0);
            case Effect::Pastel: return hsv(phase, 0.45, 1.0);
            case Effect::Custom:
            case Effect::Gradient: return colors[0];
            case Effect::Fade2: {
                double const t = (phase - std::floor(phase)) * 2.0;
                return t < 1.0 ? mix(colors[0], colors[1], t) : mix(colors[1], colors[0], t - 1.0);
            }
            case Effect::Fade3: {
                double const t = (phase - std::floor(phase)) * 3.0;
                int const from = std::min(static_cast<int>(t), 2);
                return mix(colors[from], colors[(from + 1) % 3], t - from);
            }
        }
        return {255, 255, 255};
    }

    int gameIcon(int mode) {
        return std::max(1, GameManager::get()->activeIconForType(MODE_TYPES[mode]));
    }

    Kit& Kit::get() {
        static Kit s_kit;
        return s_kit;
    }

    Kit::Kit() {
        auto* gm = GameManager::get();
        auto const json = geode::Mod::get()->getSavedValue<matjson::Value>(SAVE_KEY, matjson::Value::object());

        if (json.contains("players")) {
            configured = json["configured"].asBool().unwrapOr(false);
            linked = json["linked"].asBool().unwrapOr(true);
            sharedColors = json["shared"].asBool().unwrapOr(true);
            for (int i = 0; i < 3; ++i) m_gameColors[i] = json["game"][i].asInt().unwrapOr(-1);
            for (int p = 0; p < 2; ++p) {
                auto const& in = json["players"][p];
                auto& look = players[p];
                look.glow = in["glow"].asBool().unwrapOr(false);
                look.trail = in["trail"].asInt().unwrapOr(1);
                look.shipFire = in["ship-fire"].asInt().unwrapOr(1);
                for (int m = 0; m < MODES; ++m) {
                    look.icons[m] = std::max<int>(1, in["icons"][m].asInt().unwrapOr(1));
                    look.custom[m] = in["custom"][m].asString().unwrapOr("");
                    look.recolor[m] = in["recolor"][m].asBool().unwrapOr(false);
                    for (int c = 0; c < PARTS; ++c) {
                        look.colors[m][c] = read(in["colors"][m][c]);
                        look.overrides[m][c] = in["overrides"][m][c].asBool().unwrapOr(false);
                    }
                }
            }
            this->pullFromGame();
            return;
        }

        // First use: both players start as what GD shows right now.
        this->pullFromGame();
        players[1] = players[0];
        for (auto& mode : players[1].colors) std::swap(mode[0], mode[1]);
        for (auto& look : players) {
            for (auto& mode : look.colors) {
                mode[static_cast<int>(Part::Extra)] = solid(12);
                mode[static_cast<int>(Part::Wave)] = solid(gm->getPlayerColor2());
                mode[static_cast<int>(Part::Trail)] = solid(gm->getPlayerColor2());
            }
        }
    }

    void Kit::pullFromGame() {
        auto* gm = GameManager::get();
        auto& look = players[0];
        for (int m = 0; m < MODES; ++m) {
            int const icon = gameIcon(m);
            auto const name = custom::available() ? custom::nameOf(custom::active(MODE_TYPES[m])) : look.custom[m];
            // Another icon picked in GD's own icon kit starts as it was drawn.
            if (name != look.custom[m] || (name.empty() && icon != look.icons[m])) look.recolor[m] = false;
            look.icons[m] = icon;
            look.custom[m] = name;
        }
        ++m_icons;
        look.glow = gm->getPlayerGlow();
        look.trail = std::max(1, gm->getPlayerStreak());
        look.shipFire = std::max(1, gm->getPlayerShipFire());

        // A colour that differs from the one we last saw was picked in GD's own
        // icon kit, so it replaces ours.
        std::array<int, 3> const current = {gm->getPlayerColor(), gm->getPlayerColor2(), gm->getPlayerGlowColor()};
        for (int c = 0; c < 3; ++c) {
            if (current[c] == m_gameColors[c]) continue;
            m_gameColors[c] = current[c];
            for (auto& mode : look.colors) {
                mode[c].effect = Effect::Solid;
                mode[c].index = current[c];
            }
        }
    }

    void Kit::pushToGame() {
        // Keep the profile, garage and other mods in step where GD can express
        // the choice. The cube's colours are the ones shown on a profile.
        auto* gm = GameManager::get();
        auto const& look = players[0];
        for (int c = 0; c < 3; ++c) {
            auto const& choice = look.colors[0][c];
            if (choice.effect != Effect::Solid || choice.index == m_gameColors[c]) continue;
            // A colour the player hasn't unlocked stays inside the level.
            if (!gm->isColorUnlocked(choice.index, c == 0 ? UnlockType::Col1 : UnlockType::Col2)) continue;
            m_gameColors[c] = choice.index;
            if (c == 0) gm->setPlayerColor(choice.index);
            else if (c == 1) gm->setPlayerColor2(choice.index);
            else gm->setPlayerColor3(choice.index);
        }
        gm->setPlayerGlow(look.glow);
        gm->setPlayerStreak(look.trail);
        gm->setPlayerShipStreak(look.shipFire);
        gm->setPlayerFrame(look.icons[0]);
        gm->setPlayerShip(look.icons[1]);
        gm->setPlayerJetpack(look.icons[2]);
        gm->setPlayerBall(look.icons[3]);
        gm->setPlayerBird(look.icons[4]);
        gm->setPlayerDart(look.icons[5]);
        gm->setPlayerRobot(look.icons[6]);
        gm->setPlayerSpider(look.icons[7]);
        gm->setPlayerSwing(look.icons[8]);
        for (int m = 0; m < MODES; ++m) custom::setActive(custom::find(look.custom[m], MODE_TYPES[m]), MODE_TYPES[m]);
    }

    void Kit::save() {
        configured = true;
        this->pushToGame();

        auto json = matjson::Value::object();
        json["configured"] = configured;
        json["linked"] = linked;
        json["shared"] = sharedColors;
        auto game = matjson::Value::array();
        for (int c : m_gameColors) game.push(c);
        json["game"] = game;
        auto list = matjson::Value::array();
        for (auto const& look : players) {
            auto out = matjson::Value::object();
            out["glow"] = look.glow;
            out["trail"] = look.trail;
            out["ship-fire"] = look.shipFire;
            auto icons = matjson::Value::array();
            auto customs = matjson::Value::array();
            auto recolor = matjson::Value::array();
            auto colors = matjson::Value::array();
            auto overrides = matjson::Value::array();
            for (int m = 0; m < MODES; ++m) {
                icons.push(look.icons[m]);
                customs.push(look.custom[m]);
                recolor.push(static_cast<bool>(look.recolor[m]));
                auto modeColors = matjson::Value::array();
                auto modeOverrides = matjson::Value::array();
                for (int c = 0; c < PARTS; ++c) {
                    modeColors.push(write(look.colors[m][c]));
                    modeOverrides.push(static_cast<bool>(look.overrides[m][c]));
                }
                colors.push(modeColors);
                overrides.push(modeOverrides);
            }
            out["icons"] = icons;
            out["custom"] = customs;
            out["recolor"] = recolor;
            out["colors"] = colors;
            out["overrides"] = overrides;
            list.push(out);
        }
        json["players"] = list;
        geode::Mod::get()->setSavedValue(SAVE_KEY, json);
    }

    bool Kit::active() const {
        return (configured && enabled()) || m_random.icons || m_random.colors;
    }

    ColorChoice const& Kit::color(int player, int mode, Part part) const {
        if (perPlayer(part)) mode = 0;
        if (player == 1 && linked) return players[0].colors[mode][static_cast<int>(mirrored(part))];
        return players[player].colors[mode][static_cast<int>(part)];
    }

    bool Kit::overridden(int player, int mode, Part part) const {
        if (perPlayer(part)) mode = 0;
        return players[linked ? 0 : player].overrides[mode][static_cast<int>(part)];
    }

    int Kit::icon(int player, int mode, bool saved) const {
        if (m_random.icons && !saved) return m_random.icon[linked ? 0 : player][mode];
        if (!saved && !enabled()) return gameIcon(mode);
        return players[linked ? 0 : player].icons[mode];
    }

    IconInfo* Kit::custom(int player, int mode, bool saved) const {
        if (m_random.icons && !saved) return nullptr;
        if (!saved && !enabled()) return custom::active(MODE_TYPES[mode]);
        return custom::find(players[linked ? 0 : player].custom[mode], MODE_TYPES[mode]);
    }

    int Kit::trail(int player) const { return players[linked || !enabled() ? 0 : player].trail; }
    int Kit::shipFire(int player) const { return players[linked || !enabled() ? 0 : player].shipFire; }

    Resolved Kit::resolve(int player, int mode, double seconds, bool saved) const {
        Resolved out;
        out.icon = this->icon(player, mode, saved);
        out.icons = m_icons;
        bool const own = saved || enabled();
        if (own) {
            out.col1 = this->color(player, mode, Part::Col1).at(seconds);
            out.col2 = this->color(player, mode, Part::Col2).at(seconds);
            out.gradient1 = this->color(player, mode, Part::Col1).gradient();
            out.gradient2 = this->color(player, mode, Part::Col2).gradient();
            out.glowColor = this->color(player, mode, Part::Glow).at(seconds);
            out.gradientGlow = this->color(player, mode, Part::Glow).gradient();
            out.glow = players[linked ? 0 : player].glow;
        } else {
            auto* gm = GameManager::get();
            out.col1 = gm->colorForIdx(player == 0 ? gm->getPlayerColor() : gm->getPlayerColor2());
            out.col2 = gm->colorForIdx(player == 0 ? gm->getPlayerColor2() : gm->getPlayerColor());
            out.glowColor = gm->colorForIdx(gm->getPlayerGlowColor());
            out.glow = gm->getPlayerGlow();
        }
        if (m_random.colors && !saved) {
            auto* gm = GameManager::get();
            auto const& random = m_random.color[linked ? 0 : player];
            bool const mirror = linked && player == 1;
            out.col1 = gm->colorForIdx(random[mirror ? 1 : 0]);
            out.col2 = gm->colorForIdx(random[mirror ? 0 : 1]);
            out.glowColor = gm->colorForIdx(random[2]);
            out.gradient1 = out.gradient2 = out.gradientGlow = {};
        }
        // An icon gradient has no plain colour; its last palette colour is one.
        auto plain = [&](Part part, cocos2d::ccColor3B shown, Gradient const& gradient) {
            return gradient.on ? GameManager::get()->colorForIdx(this->color(player, mode, part).index) : shown;
        };
        out.trail1 = plain(Part::Col1, out.col1, out.gradient1);
        out.trail2 = plain(Part::Col2, out.col2, out.gradient2);
        if (!own) return out;
        if (saved || !m_random.icons) {
            auto const& recolor = players[linked ? 0 : player].recolor;
            out.recolor = recolor[mode];
            out.recolorCube = recolor[0];
        }
        out.hasExtra = this->overridden(player, mode, Part::Extra);
        if (out.hasExtra) {
            out.extra = this->color(player, mode, Part::Extra).at(seconds);
            out.gradientExtra = this->color(player, mode, Part::Extra).gradient();
        }
        out.hasWave = this->overridden(player, mode, Part::Wave);
        if (out.hasWave) {
            out.wave = this->color(player, mode, Part::Wave).at(seconds);
            out.gradientWave = this->color(player, mode, Part::Wave).gradient();
        }
        out.hasTrail = this->overridden(player, mode, Part::Trail);
        if (out.hasTrail) out.trail = this->color(player, mode, Part::Trail).at(seconds);
        return out;
    }

    void Kit::setIcon(int player, int mode, int id) {
        auto& look = players[linked ? 0 : player];
        if (look.icons[mode] != id || !look.custom[mode].empty()) look.recolor[mode] = false;
        look.icons[mode] = id;
        look.custom[mode].clear();
        ++m_icons;
        this->save();
    }

    void Kit::setCustom(int player, int mode, std::string name) {
        auto& look = players[linked ? 0 : player];
        if (look.custom[mode] != name) look.recolor[mode] = false;
        look.custom[mode] = std::move(name);
        ++m_icons;
        this->save();
    }

    void Kit::setTrail(int player, int id) {
        players[linked ? 0 : player].trail = id;
        this->save();
    }

    void Kit::setShipFire(int player, int id) {
        players[linked ? 0 : player].shipFire = id;
        this->save();
    }

    void Kit::setGlow(int player, bool enabled) {
        players[linked ? 0 : player].glow = enabled;
        this->save();
    }

    void Kit::setColor(int player, int mode, Part part, ColorChoice const& choice) {
        if (linked && player == 1) part = mirrored(part);
        auto& look = players[linked ? 0 : player];
        auto const c = static_cast<int>(part);
        if (perPlayer(part)) look.colors[0][c] = choice;
        else if (sharedColors) for (auto& colors : look.colors) colors[c] = choice;
        else look.colors[mode][c] = choice;
        this->save();
    }

    void Kit::setOverride(int player, int mode, Part part, bool enabled) {
        auto& look = players[linked ? 0 : player];
        auto const c = static_cast<int>(part);
        if (perPlayer(part)) look.overrides[0][c] = enabled;
        else if (sharedColors) for (auto& overrides : look.overrides) overrides[c] = enabled;
        else look.overrides[mode][c] = enabled;
        this->save();
    }

    void Kit::setRecolor(int player, int mode, bool enabled) {
        auto& recolor = players[linked ? 0 : player].recolor[mode];
        if (recolor == enabled) return;
        recolor = enabled;
        this->save();
    }

    void Kit::setLinked(bool value) {
        if (linked == value) return;
        if (!value) {
            // Unlinking starts from what player 2 looked like a moment ago.
            players[1] = players[0];
            for (auto& mode : players[1].colors) std::swap(mode[0], mode[1]);
        }
        linked = value;
        ++m_icons;
        this->save();
    }

    void Kit::setSharedColors(bool value, int fromMode) {
        sharedColors = value;
        if (value) {
            for (auto& look : players) {
                auto const colors = look.colors[fromMode];
                auto const overrides = look.overrides[fromMode];
                for (int m = 0; m < MODES; ++m) {
                    for (int c = 0; c < PARTS; ++c) {
                        if (perPlayer(static_cast<Part>(c))) continue;
                        look.colors[m][c] = colors[c];
                        look.overrides[m][c] = overrides[c];
                    }
                }
            }
        }
        this->save();
    }

    void Kit::swapPlayers() {
        // Linked players differ only in which main colour comes first.
        if (linked) for (auto& mode : players[0].colors) std::swap(mode[0], mode[1]);
        else std::swap(players[0], players[1]);
        ++m_icons;
        this->save();
    }

    void Kit::randomise(bool icons, bool colors) {
        static std::mt19937 s_rng{std::random_device{}()};
        auto pick = [](int low, int high) { return std::uniform_int_distribution<int>(low, std::max(low, high))(s_rng); };
        auto* gm = GameManager::get();
        m_random.icons = icons;
        m_random.colors = colors;
        ++m_icons;
        for (int p = 0; p < 2; ++p) {
            for (int m = 0; m < MODES; ++m) m_random.icon[p][m] = pick(1, gm->countForType(MODE_TYPES[m]));
            for (auto& index : m_random.color[p]) index = pick(0, 106);
        }
    }

    void Kit::clearRandom() {
        m_random.icons = m_random.colors = false;
        ++m_icons;
    }
}
