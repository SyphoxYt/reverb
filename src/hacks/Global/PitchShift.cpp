#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/gui/components/float-toggle.hpp>
#include <modules/gui/components/label.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <random>

namespace reverb::hacks::Global {
    namespace {
        FMOD::DSP* g_pitchShifter = nullptr;
        FMOD::ChannelControl* g_attachedControl = nullptr;
        float g_currentPitch = 1.f;
        float g_shuffleTimer = 0.f;
        reverb::ui::LabelComponent* g_pitchStatusLabel = nullptr;

        void updateStatusLabel() {
            if (g_pitchStatusLabel) {
                g_pitchStatusLabel->setText(fmt::format("Current Pitch: {:.2f}x", g_currentPitch));
            }
        }

        void removePitchDSP() {
            if (g_pitchShifter) {
                if (g_attachedControl) {
                    g_attachedControl->removeDSP(g_pitchShifter);
                }
                g_pitchShifter->release();
                g_pitchShifter = nullptr;
                g_attachedControl = nullptr;
            }
        }

        void applyPitch(float pitch) {
            auto* fmod = FMODAudioEngine::sharedEngine();
            if (!fmod || !fmod->m_system) return;

            bool enabled = config::get<bool>("global.pitchshift.toggle", false);
            if (!enabled) {
                removePitchDSP();
                g_currentPitch = 1.f;
                updateStatusLabel();
                return;
            }

            pitch = std::clamp(pitch, 0.5f, 2.0f);
            if (std::abs(pitch - 1.f) < 0.001f && !config::get<bool>("global.pitchshift.shuffle", false)) {
                removePitchDSP();
                g_currentPitch = 1.f;
                updateStatusLabel();
                return;
            }

            FMOD::ChannelControl* targetControl = fmod->m_backgroundMusicChannel;
            if (!targetControl) {
                FMOD::ChannelGroup* masterGroup = nullptr;
                if (fmod->m_system->getMasterChannelGroup(&masterGroup) == FMOD_OK) {
                    targetControl = masterGroup;
                }
            }
            if (!targetControl) return;

            if (g_pitchShifter && g_attachedControl != targetControl) {
                removePitchDSP();
            }

            if (!g_pitchShifter) {
                if (fmod->m_system->createDSPByType(FMOD_DSP_TYPE_PITCHSHIFT, &g_pitchShifter) != FMOD_OK || !g_pitchShifter) {
                    g_pitchShifter = nullptr;
                    return;
                }
                g_pitchShifter->setParameterFloat(FMOD_DSP_PITCHSHIFT_FFTSIZE, 2048.f);
                targetControl->addDSP(0, g_pitchShifter);
                g_attachedControl = targetControl;
            }

            g_pitchShifter->setParameterFloat(FMOD_DSP_PITCHSHIFT_PITCH, pitch);
            g_currentPitch = pitch;
            updateStatusLabel();
        }

        void bypassReverbOnControl(FMOD::ChannelControl* ctrl, bool bypass) {
            if (!ctrl) return;
            if (bypass) {
                ctrl->setReverbProperties(0, 0.f);
            }
            int numDsps = 0;
            if (ctrl->getNumDSPs(&numDsps) != FMOD_OK) return;
            for (int i = 0; i < numDsps; ++i) {
                FMOD::DSP* dsp = nullptr;
                if (ctrl->getDSP(i, &dsp) == FMOD_OK && dsp) {
                    FMOD_DSP_TYPE type = FMOD_DSP_TYPE_UNKNOWN;
                    if (dsp->getType(&type) == FMOD_OK && type == FMOD_DSP_TYPE_SFXREVERB) {
                        dsp->setBypass(bypass);
                    }
                }
            }
        }

        void applyNoReverb(FMODAudioEngine* fmod, bool enabled) {
            if (!fmod) return;
            if (enabled && fmod->m_reverbPreset != static_cast<FMODReverbPreset>(0)) {
                fmod->updateReverb(static_cast<FMODReverbPreset>(0), true);
            }
            if (enabled && fmod->m_system) {
                fmod->m_system->setReverbProperties(0, nullptr);
            }
            bypassReverbOnControl(fmod->m_backgroundMusicChannel, enabled);
            bypassReverbOnControl(fmod->m_reverbChannel, enabled);
            bypassReverbOnControl(fmod->m_globalChannel, enabled);
            for (auto& [id, grp] : fmod->m_reverbChannelGroups) {
                bypassReverbOnControl(grp, enabled);
            }
            for (auto& [id, grp] : fmod->m_globalChannelGroups) {
                bypassReverbOnControl(grp, enabled);
            }
            if (fmod->m_system) {
                FMOD::ChannelGroup* masterGroup = nullptr;
                if (fmod->m_system->getMasterChannelGroup(&masterGroup) == FMOD_OK) {
                    bypassReverbOnControl(masterGroup, enabled);
                }
            }
        }

        float pickRandomPitch() {
            float minP = static_cast<float>(config::get<double>("global.pitchshift.shuffle.min", 0.75));
            float maxP = static_cast<float>(config::get<double>("global.pitchshift.shuffle.max", 1.35));
            minP = std::clamp(minP, 0.5f, 2.0f);
            maxP = std::clamp(maxP, 0.5f, 2.0f);
            if (minP > maxP) std::swap(minP, maxP);
            if (maxP - minP < 0.01f) return minP;

            static std::mt19937 rng{std::random_device{}()};
            std::uniform_real_distribution<float> dist(minP, maxP);
            float next = dist(rng);
            for (int i = 0; i < 4 && std::abs(next - g_currentPitch) < 0.08f; ++i) {
                next = dist(rng);
            }
            return next;
        }
    }

    class $hack(PitchShift) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.global");

            config::setIfEmpty("global.pitchshift.toggle", false);
            config::setIfEmpty("global.pitchshift", 1.0);
            config::setIfEmpty("global.pitchshift.shuffle", false);
            config::setIfEmpty("global.pitchshift.shuffle.mode", 1); // 0 = Timer, 1 = Every Attempt, 2 = Both
            config::setIfEmpty("global.pitchshift.shuffle.interval", 0.75);
            config::setIfEmpty("global.pitchshift.shuffle.min", 0.75);
            config::setIfEmpty("global.pitchshift.shuffle.max", 1.35);
            config::setIfEmpty("global.pitchshift.noreverb", false);

            tab->addFloatToggle("global.pitchshift", 0.5f, 2.f, "%.2f")
               ->valueCallback([](float val) {
                   if (config::get<bool>("global.pitchshift.toggle", false) && !config::get<bool>("global.pitchshift.shuffle", false)) {
                       applyPitch(val);
                   }
               })
               ->handleKeybinds()
               ->setDescription()
               ->toggleCallback([] {
                   if (config::get<bool>("global.pitchshift.toggle", false)) {
                       g_shuffleTimer = 0.f;
                       if (config::get<bool>("global.pitchshift.shuffle", false)) {
                           applyPitch(pickRandomPitch());
                       } else {
                           applyPitch(static_cast<float>(config::get<double>("global.pitchshift", 1.0)));
                       }
                   } else {
                       applyPitch(1.f);
                   }
               });

            tab->addToggle("global.pitchshift.shuffle")
               ->callback([](bool enabled) {
                   g_shuffleTimer = 0.f;
                   if (config::get<bool>("global.pitchshift.toggle", false)) {
                       applyPitch(enabled ? pickRandomPitch() : static_cast<float>(config::get<double>("global.pitchshift", 1.0)));
                   }
               })
               ->addOptions([](reverb::ui::MenuTab* options) {
                   g_pitchStatusLabel = options->addLabel(fmt::format("Current Pitch: {:.2f}x", g_currentPitch));
                   options->addCombo("global.pitchshift.shuffle.mode", {"Timer", "Every Attempt", "Both"}, 1);
                   options->addInputFloat("global.pitchshift.shuffle.interval", 0.1f, 5.f, "%.2fs");
                   options->addInputFloat("global.pitchshift.shuffle.min", 0.5f, 2.f, "%.2f");
                   options->addInputFloat("global.pitchshift.shuffle.max", 0.5f, 2.f, "%.2f");
                   options->addToggle("global.pitchshift.noreverb")
                          ->callback([](bool enabled) {
                              applyNoReverb(FMODAudioEngine::sharedEngine(), enabled);
                          });
               });
        }

        void lateInit() override {
            if (config::get<bool>("global.pitchshift.toggle", false)) {
                applyPitch(config::get<bool>("global.pitchshift.shuffle", false)
                    ? pickRandomPitch()
                    : static_cast<float>(config::get<double>("global.pitchshift", 1.0)));
            }
        }

        [[nodiscard]] const char* getId() const override { return "Pitch Shift"; }
        [[nodiscard]] int32_t getPriority() const override { return -9; }
    };

    REGISTER_HACK(PitchShift)

    class $modify(PitchShiftFMODHook, FMODAudioEngine) {
        FMOD::ChannelGroup* getChannelGroup(int id, bool reverb) {
            if (config::get<bool>("global.pitchshift.noreverb", false)) {
                return FMODAudioEngine::getChannelGroup(id, false);
            }
            return FMODAudioEngine::getChannelGroup(id, reverb);
        }

        void updateReverb(FMODReverbPreset preset, bool force) {
            if (config::get<bool>("global.pitchshift.noreverb", false)) {
                FMODAudioEngine::updateReverb(static_cast<FMODReverbPreset>(0), true);
                applyNoReverb(this, true);
                return;
            }
            FMODAudioEngine::updateReverb(preset, force);
        }

        void update(float dt) override {
            FMODAudioEngine::update(dt);

            if (config::get<bool>("global.pitchshift.noreverb", false)) {
                applyNoReverb(this, true);
            }

            if (!config::get<bool>("global.pitchshift.toggle", false)) {
                if (g_pitchShifter) {
                    applyPitch(1.f);
                }
                return;
            }

            FMOD::ChannelControl* activeControl = m_backgroundMusicChannel;
            bool channelChanged = activeControl && (g_attachedControl != activeControl);

            if (config::get<bool>("global.pitchshift.shuffle", false)) {
                int mode = config::get<int>("global.pitchshift.shuffle.mode", 1);
                if (mode == 0 || mode == 2) {
                    float interval = static_cast<float>(config::get<double>("global.pitchshift.shuffle.interval", 0.75));
                    interval = std::clamp(interval, 0.05f, 10.f);
                    g_shuffleTimer += dt;
                    if (!g_pitchShifter || g_shuffleTimer >= interval) {
                        g_shuffleTimer = 0.f;
                        applyPitch(pickRandomPitch());
                    } else if (channelChanged) {
                        applyPitch(g_currentPitch);
                    }
                } else if (!g_pitchShifter || channelChanged) {
                    applyPitch(g_pitchShifter ? g_currentPitch : pickRandomPitch());
                }
            } else {
                float target = static_cast<float>(config::get<double>("global.pitchshift", 1.0));
                if (!g_pitchShifter || channelChanged || std::abs(target - g_currentPitch) > 0.001f) {
                    applyPitch(target);
                }
            }
        }
    };

    class $modify(PitchShiftPLHook, PlayLayer) {
        void resetLevel() override {
            PlayLayer::resetLevel();
            if (!config::get<bool>("global.pitchshift.toggle", false)) return;
            if (!config::get<bool>("global.pitchshift.shuffle", false)) return;
            int mode = config::get<int>("global.pitchshift.shuffle.mode", 1);
            if (mode == 1 || mode == 2) {
                g_shuffleTimer = 0.f;
                applyPitch(pickRandomPitch());
            }
        }
    };
}
