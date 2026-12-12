#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <array>
#include <cctype>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>

namespace reverb::hacks::Level {
    namespace {
        std::unordered_map<cocos2d::CCParticleSystemQuad*, bool> s_originalParticleVisibility;
        bool s_lastMasterState = false;
        bool s_hideEveryCategory = false;

        // GD keeps many built-in effects in named particle groups. Matching
        // those group/PLIST identifiers lets users hide individual families
        // while leaving unrelated level effects alone.
        constexpr std::array<std::pair<std::string_view, std::string_view>, 22> EFFECTS = {{
            {"boost", "boost"}, {"bubble", "bubble"}, {"bump", "bump"}, {"burst", "burst"},
            {"chest", "chest"}, {"coin", "coin"}, {"dash", "dash"}, {"destroy", "destroy"},
            {"drag", "drag"}, {"end-portal", "endportal"}, {"explode", "explod"},
            {"fireball", "fireball"}, {"firework", "firework"}, {"glitter", "glitter"},
            {"key", "key"}, {"land", "land"}, {"portal", "portal"}, {"ring", "ring"},
            {"ship-drag", "shipdrag"}, {"speed", "speed"}, {"star", "star"}, {"swing-burst", "swingburst"}
        }};

        bool matchesEffect(std::string_view name, std::string_view token) {
            std::string lower(name);
            std::ranges::transform(lower, lower.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            std::string normalized;
            normalized.reserve(lower.size());
            for (char ch : lower) if (std::isalnum(static_cast<unsigned char>(ch))) normalized.push_back(ch);
            return normalized.find(token) != std::string::npos;
        }

        bool hideNamedEffect(std::string_view name) {
            if (!config::get<bool>("level.noparticles", false)) return false;
            for (auto const& [id, token] : EFFECTS) {
                if (config::get<bool>(std::string("level.noparticles.effect.") + std::string(id), false) && matchesEffect(name, token))
                    return true;
            }
            return false;
        }

        bool anyNamedEffectEnabled() {
            return std::ranges::any_of(EFFECTS, [](auto const& effect) {
                return config::get<bool>(std::string("level.noparticles.effect.") + std::string(effect.first), false);
            });
        }

        bool hideEveryParticleCategory() {
            return config::get<bool>("level.noparticles", false) &&
                config::get<bool>("level.noparticles.nomiscparticles", false) &&
                config::get<bool>("level.noparticles.nocustomparticles", false) &&
                config::get<bool>("level.noparticles.noportalparticles", false) &&
                config::get<bool>("level.noparticles.noplayerbursts", false);
        }

        void applyParticleVisibility(cocos2d::CCParticleSystemQuad* particle, bool active, bool hide) {
            if (!particle) return;
            auto found = s_originalParticleVisibility.find(particle);
            if (!active) {
                if (found != s_originalParticleVisibility.end()) {
                    if (particle->isVisible() != found->second) particle->setVisible(found->second);
                    s_originalParticleVisibility.erase(found);
                }
                return;
            }
            if (found == s_originalParticleVisibility.end())
                found = s_originalParticleVisibility.emplace(particle, particle->isVisible()).first;
            bool const target = hide ? false : found->second;
            if (particle->isVisible() != target) particle->setVisible(target);
        }
    }

    void onHideParticles(bool state) {
        s_lastMasterState = state;
        bool customParticlesHidden = state && config::get<bool>("level.noparticles.nocustomparticles", false);
        bool miscParticlesHidden = state && config::get<bool>("level.noparticles.nomiscparticles", false);
        bool portalParticlesHidden = state && config::get<bool>("level.noparticles.noportalparticles", false);
        bool playerBurstsHidden = state && config::get<bool>("level.noparticles.noplayerbursts", false);
        s_hideEveryCategory = customParticlesHidden && miscParticlesHidden && portalParticlesHidden && playerBurstsHidden;

        if (state && !customParticlesHidden && !miscParticlesHidden && !portalParticlesHidden && !playerBurstsHidden && !anyNamedEffectEnabled())
            config::set("level.noparticles", false);

        auto* gjbgl = utils::get<GJBaseGameLayer>();

        if (!gjbgl) return;

        // ambient particles visible after entering a portal
        applyParticleVisibility(gjbgl->m_glitterParticles, state, portalParticlesHidden);

        for (const auto& [name, array] : geode::cocos::CCDictionaryExt<gd::string, cocos2d::CCArray*>{gjbgl->m_particlesDict}) {
            for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{array}) {
                applyParticleVisibility(particle, state, miscParticlesHidden || hideNamedEffect(name.c_str()));
            }
        }

        for (const auto& [name, array] : geode::cocos::CCDictionaryExt<gd::string, cocos2d::CCArray*>{gjbgl->m_claimedParticles}) {
            for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{array}) {
                applyParticleVisibility(particle, state, customParticlesHidden);
            }
        }

        for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{gjbgl->m_unclaimedParticles}) {
            applyParticleVisibility(particle, state, customParticlesHidden);
        }

        for (const auto& [name, array] : geode::cocos::CCDictionaryExt<gd::string, cocos2d::CCArray*>{gjbgl->m_customParticles}) {
            for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{array}) {
                applyParticleVisibility(particle, state, customParticlesHidden);
            }
        }
    }

    class $hack(NoParticles) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.player");

            config::setIfEmpty("level.noparticles", false);
            config::setIfEmpty("level.noparticles.nomiscparticles", true);
            config::setIfEmpty("level.noparticles.nocustomparticles", true);
            config::setIfEmpty("level.noparticles.noportalparticles", true);
            config::setIfEmpty("level.noparticles.noplayerbursts", true);
            for (auto const& [id, _] : EFFECTS)
                config::setIfEmpty(std::string("level.noparticles.effect.") + std::string(id), true);

            // Older releases defaulted these categories off, which made the
            // master No Particles switch leave visible effects behind. Migrate
            // that old default once; players can then customize categories.
            if (!config::get<bool>("level.noparticles.categoryDefaults.v622", false)) {
                config::set("level.noparticles.nomiscparticles", true);
                config::set("level.noparticles.nocustomparticles", true);
                config::set("level.noparticles.noportalparticles", true);
                config::set("level.noparticles.noplayerbursts", true);
                config::set("level.noparticles.categoryDefaults.v622", true);
                config::save();
            }

            // The single effects were off by default until v1.1.6. Same one-time move.
            if (!config::get<bool>("level.noparticles.effectDefaults.v116", false)) {
                for (auto const& [id, _] : EFFECTS)
                    config::set(std::string("level.noparticles.effect.") + std::string(id), true);
                config::set("level.noparticles.effectDefaults.v116", true);
                config::save();
            }

            tab->addToggle("level.noparticles")->handleKeybinds()->setDescription()
               ->callback(onHideParticles)
               ->addOptions([](auto options) {
                   options->addToggle("level.noparticles.nomiscparticles")->setDescription()
                       ->callback([](bool) { onHideParticles(config::get<bool>("level.noparticles", false)); });
                   options->addToggle("level.noparticles.nocustomparticles")->setDescription()
                       ->callback([](bool) { onHideParticles(config::get<bool>("level.noparticles", false)); });
                   options->addToggle("level.noparticles.noportalparticles")->setDescription()
                       ->callback([](bool) { onHideParticles(config::get<bool>("level.noparticles", false)); });
                   options->addToggle("level.noparticles.noplayerbursts")->setDescription()
                       ->callback([](bool) { onHideParticles(config::get<bool>("level.noparticles", false)); });
                   for (auto const& [id, _] : EFFECTS)
                       options->addToggle(std::string("level.noparticles.effect.") + std::string(id))->setDescription()
                           ->callback([](bool) { onHideParticles(config::get<bool>("level.noparticles", false)); });
               });
        }

        void update() override {
            bool const enabled = config::get<bool>("level.noparticles", false);
            if (!enabled) {
                s_hideEveryCategory = false;
                if (s_lastMasterState) onHideParticles(false);
                return;
            }
            // Some emitters are inserted outside spawnParticle; the shared
            // scheduler runs this fallback scan at the declared 160 ms cadence.
            onHideParticles(true);
        }

        float updateInterval() const override { return 0.16f; }

        [[nodiscard]] const char* getId() const override { return "No Particles"; }
    };

    REGISTER_HACK(NoParticles)

    // Keep a final render guard for particle systems that aren't stored in the
    // game's misc/custom arrays (including effects spawned by other hooks).
    // When all categories are selected, nothing particle-based is drawn.
    class $modify(NoParticlesRenderHook, cocos2d::CCParticleSystemQuad) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.noparticles")

        void draw() {
            if (s_hideEveryCategory) return;
            CCParticleSystemQuad::draw();
        }
    };

    class $modify(NoParticlesLevelResetHook, PlayLayer) {
        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            s_originalParticleVisibility.clear();
            return PlayLayer::init(level, useReplay, dontCreateObjects);
        }
    };

    class $modify(NoParticlesBGLHook, GJBaseGameLayer) {
        ENABLE_SAFE_HOOKS_ALL()

        cocos2d::CCParticleSystemQuad* spawnParticle(char const* plist, int zOrder, cocos2d::tCCPositionType positionType, cocos2d::CCPoint position) {
            if (plist && hideNamedEffect(plist)) return nullptr;
            if (config::get<bool>("level.noparticles", false) &&
                config::get<bool>("level.noparticles.nomiscparticles", false))
                return nullptr;

            return GJBaseGameLayer::spawnParticle(plist, zOrder, positionType, position);
        }

#ifndef GEODE_IS_WINDOWS
        void playSpeedParticle(float speed) {
            auto gm = reverb::utils::get<GameManager>();

            bool noMiscParticles = config::get<bool>("level.noparticles", false) &&
                config::get<bool>("level.noparticles.nomiscparticles", false);
            bool original = gm->m_performanceMode;

            gm->m_performanceMode = noMiscParticles || original;
            GJBaseGameLayer::playSpeedParticle(speed);
            gm->m_performanceMode = original;
        }
#endif
    };


#ifdef GEODE_IS_WINDOWS
    // GJBaseGameLayer::playSpeedParticle is inlined on windows :broken_heart:
    class $modify(NoParticlesPOHook, PlayerObject) {
        ENABLE_SAFE_HOOKS_ALL()

        void updateTimeMod(float p0, bool p1) {
            auto gm = reverb::utils::get<GameManager>();

            bool noMiscParticles = config::get<bool>("level.noparticles", false) &&
                config::get<bool>("level.noparticles.nomiscparticles", false);
            bool original = gm->m_performanceMode;

            gm->m_performanceMode = noMiscParticles || original;
            PlayerObject::updateTimeMod(p0, p1);
            gm->m_performanceMode = original;
        }
    };
#endif
}
