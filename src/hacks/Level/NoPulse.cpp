#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/AudioEffectsLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <algorithm>
#include <cmath>

namespace reverb::hacks::Level {
    static float getOrbScale() {
        auto value = config::get<double>("level.nopulse.orb-size", 0.5);
        if (!std::isfinite(value)) value = 0.5;
        return static_cast<float>(std::clamp(value, 0.01, 3.0));
    }

    static void applyOrbScale(GJBaseGameLayer* layer) {
        auto const scale = getOrbScale();
        if (layer && layer->m_audioEffectsLayer)
            layer->m_audioEffectsLayer->m_audioScale = scale;
        if (auto* fmod = FMODAudioEngine::sharedEngine()) {
            fmod->m_pulse1 = scale;
            fmod->m_pulse2 = scale;
            fmod->m_pulse3 = scale;
        }
    }

    class $hack(NoPulse) {
        void init() override {
            config::setIfEmpty("level.nopulse.orb-size", 0.5f);
            if (!config::get<bool>("level.nopulse.orb-size-default-v110", false)) {
                auto oldValue = config::get<double>("level.nopulse.orb-size", 0.5);
                if (oldValue == 1.0) config::set("level.nopulse.orb-size", 0.5f);
                config::set("level.nopulse.orb-size-default-v110", true);
                config::save();
            }
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.nopulse")
                ->setDescription()
                ->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addInputFloat("level.nopulse.orb-size", "level.nopulse.orb-size", 0.01f, 3.f, "%.2fx")
                        ->setDescription();
                });
        }

        [[nodiscard]] const char* getId() const override { return "No Pulse"; }
    };

    REGISTER_HACK(NoPulse)

    class $modify(NoPulseGJBGLHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.nopulse")

        void update(float dt) override {
            if (config::get<bool>("level.nopulse", false)) applyOrbScale(this);
            GJBaseGameLayer::update(dt);
            if (config::get<bool>("level.nopulse", false)) applyOrbScale(this);
        }

        void updateAudioVisualizer() {
            GJBaseGameLayer::updateAudioVisualizer();
            if (config::get<bool>("level.nopulse", false)) applyOrbScale(this);
        }
    };
}
