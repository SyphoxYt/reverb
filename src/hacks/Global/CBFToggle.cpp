#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/labels/variables.hpp>

#include <Geode/modify/GameManager.hpp>

namespace reverb::hacks::Player {
    class $hack(CBFToggle) {
        geode::Mod* m_cbf = nullptr;
        reverb::ui::ToggleComponent* m_toggle = nullptr;

        void init() override {
            config::setTemp("syzzi.click_between_frames.toggle", false);
            reverb::ui::MenuTab::find("tab.level")->addToggle("global.clickonsteps")
                ->handleKeybinds()
                ->setDescription()
                ->callback([](bool enabled) {
                    utils::get<GameManager>()->setGameVariable(GameVar::ClickOnSteps, enabled);
                    if (auto* layer = utils::get<GJBaseGameLayer>())
                        layer->m_clickOnSteps = enabled;
                })
                ->disableSaving();
            m_toggle = reverb::ui::MenuTab::find("tab.level")
                ->addToggle("player.click-between-frames", "syzzi.click_between_frames.toggle");
            m_toggle->handleKeybinds()->setDescription("Requires the Click Between Frames mod.")
                ->callback([this](bool enabled) {
                    if (m_cbf) {
                        m_cbf->setSettingValue<bool>("soft-toggle", !enabled);
                    } else {
                        config::setTemp("syzzi.click_between_frames.toggle", false);
                        if (enabled)
                            geode::Notification::create("Install Click Between Frames to use this option", geode::NotificationIcon::Warning)->show();
                    }
                })
                ->disableSaving();
            m_toggle->addOptions([](reverb::ui::MenuTab* options) {
                options->addToggle("global.clickbetweensteps")
                    ->handleKeybinds()
                    ->setDescription()
                    ->callback([](bool enabled) {
                        utils::get<GameManager>()->setGameVariable(GameVar::ClickBetweenSteps, enabled);
                        if (auto* layer = utils::get<GJBaseGameLayer>())
                            layer->m_clickBetweenSteps = enabled;
                    })
                    ->disableSaving();
            });
        }

        void lateInit() override {
            m_cbf = geode::Loader::get()->getLoadedMod("syzzi.click_between_frames");
            if (!m_cbf) return;

            listenForSettingChanges<bool>("soft-toggle", [](bool disabled) {
                bool enabled = !disabled;
                config::setTemp("syzzi.click_between_frames.toggle", enabled);
                labels::VariableManager::get().setVariable("cbf", enabled);
            }, m_cbf);

            bool enabled = !m_cbf->getSettingValue<bool>("soft-toggle");
            config::setTemp("syzzi.click_between_frames.toggle", enabled);
            config::setTemp("global.clickbetweensteps", utils::get<GameManager>()->getGameVariable(GameVar::ClickBetweenSteps));
            config::setTemp("global.clickonsteps", utils::get<GameManager>()->getGameVariable(GameVar::ClickOnSteps));
            labels::VariableManager::get().setVariable("cbf", enabled);
        }

        [[nodiscard]] const char* getId() const override { return "Click Between Frames"; }
    };

    REGISTER_HACK(CBFToggle)
}

namespace reverb::hacks::Global {
    class $hack(CBFExtrapolateToggle) {
        geode::Mod* m_cbfExtrapolate = nullptr;

        void init() override {
            config::setTemp("square3ang.cbfextrapolate.toggle", false);
            reverb::ui::MenuTab::find("tab.display")
                ->addToggle("global.cbf-extrapolate", "square3ang.cbfextrapolate.toggle")
                ->handleKeybinds()
                ->setDescription()
                ->callback([this](bool enabled) {
                    if (m_cbfExtrapolate) {
                        m_cbfExtrapolate->setSettingValue<bool>("soft-toggle", !enabled);
                    } else if (enabled) {
                        geode::Notification::create("Install CBF Extrapolate v2.4.0+ to use this option", geode::NotificationIcon::Warning)->show();
                    }
                })
                ->disableSaving();
        }

        void lateInit() override {
            m_cbfExtrapolate = geode::Loader::get()->getLoadedMod("square3ang.cbfextrapolate");
            if (!m_cbfExtrapolate) return;

            listenForSettingChanges<bool>("soft-toggle", [](bool disabled) {
                config::setTemp("square3ang.cbfextrapolate.toggle", !disabled);
            }, m_cbfExtrapolate);
            config::setTemp("square3ang.cbfextrapolate.toggle", !m_cbfExtrapolate->getSettingValue<bool>("soft-toggle"));
        }

        [[nodiscard]] const char* getId() const override { return "CBF Extrapolate"; }
        [[nodiscard]] int32_t getPriority() const override { return -12; }
    };

    REGISTER_HACK(CBFExtrapolateToggle)

    class $modify(CBSCOSGMHook, GameManager) {
        void setGameVariable(char const* key, bool value) {
            GameManager::setGameVariable(key, value);
            if (strcmp(key, GameVar::ClickBetweenSteps) == 0)
                config::setTemp("global.clickbetweensteps", value);
            else if (strcmp(key, GameVar::ClickOnSteps) == 0)
                config::setTemp("global.clickonsteps", value);
        }
    };
}
