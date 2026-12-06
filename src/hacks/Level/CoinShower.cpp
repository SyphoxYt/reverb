#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/CurrencyRewardLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

namespace reverb::hacks::Level {
    class $hack(CoinShower) {
        void init() override {
            reverb::ui::MenuTab::find("tab.player")
                ->addToggle("level.coinshower")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Coin Shower"; }
    };

    REGISTER_HACK(CoinShower)

    class $modify(CoinShowerPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.coinshower")

        void levelComplete() {
            PlayLayer::levelComplete();
            if (auto* reward = CurrencyRewardLayer::create(0, 0, 10, 0, CurrencySpriteType::Star, 0, CurrencySpriteType::Diamond, 0, this->getContentSize() / 2.f, CurrencyRewardType::Default, 0.f, 1.f)) {
                this->addChild(reward, 100);
            }
        }
    };
}
