#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <unordered_map>

namespace reverb::hacks::Level {
    namespace {
        std::unordered_map<cocos2d::CCParticleSystemQuad*, bool> s_originalParticleVisibility;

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
                    particle->setVisible(found->second);
                    s_originalParticleVisibility.erase(found);
                }
                return;
            }
            if (found == s_originalParticleVisibility.end())
                found = s_originalParticleVisibility.emplace(particle, particle->isVisible()).first;
            particle->setVisible(hide ? false : found->second);
        }
    }

    void onHideParticles(bool state) {
        bool customParticlesHidden = state && config::get<bool>("level.noparticles.nocustomparticles", false);
        bool miscParticlesHidden = state && config::get<bool>("level.noparticles.nomiscparticles", false);
        bool portalParticlesHidden = state && config::get<bool>("level.noparticles.noportalparticles", false);
        bool playerBurstsHidden = state && config::get<bool>("level.noparticles.noplayerbursts", false);

        if (state && !customParticlesHidden && !miscParticlesHidden && !portalParticlesHidden && !playerBurstsHidden)
            config::set("level.noparticles", false);

        auto* gjbgl = utils::get<GJBaseGameLayer>();

        if (!gjbgl) return;

        // ambient particles visible after entering a portal
        applyParticleVisibility(gjbgl->m_glitterParticles, state, portalParticlesHidden);

        for (const auto& [name, array] : geode::cocos::CCDictionaryExt<gd::string, cocos2d::CCArray*>{gjbgl->m_particlesDict}) {
            for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{array}) {
                applyParticleVisibility(particle, state, miscParticlesHidden);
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

            tab->addToggle("level.noparticles")->handleKeybinds()->setDescription()
               ->callback(onHideParticles)
               ->addOptions([](auto options) {
                   options->addToggle("level.noparticles.nomiscparticles")->setDescription();
                   options->addToggle("level.noparticles.nocustomparticles")->setDescription();
                   options->addToggle("level.noparticles.noportalparticles")->setDescription();
                   options->addToggle("level.noparticles.noplayerbursts")->setDescription();
               });
        }

        void update() override {
            onHideParticles(config::get<bool>("level.noparticles", false));
        }

        [[nodiscard]] const char* getId() const override { return "No Particles"; }
    };

    REGISTER_HACK(NoParticles)

    // Keep a final render guard for particle systems that aren't stored in the
    // game's misc/custom arrays (including effects spawned by other hooks).
    // When all categories are selected, nothing particle-based is drawn.
    class $modify(NoParticlesRenderHook, cocos2d::CCParticleSystemQuad) {
        void draw() {
            if (hideEveryParticleCategory()) return;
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
