#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayLayer.hpp>

#include "IconKit/Kit.hpp"

namespace reverb::hacks::Player {
    class $hack(IconRandomiser) {
        void init() override {
            config::setIfEmpty("player.iconrandomiser.icons", true);
            auto tab = reverb::ui::MenuTab::find("tab.player");
            tab->addToggle("player.iconrandomiser")
               ->handleKeybinds()
               ->setDescription()
               ->addOptions([](reverb::ui::MenuTab* options) {
                   options->addToggle("player.iconrandomiser.icons");
                   options->addToggle("player.iconrandomiser.colors");
               });

            config::addDelegate("player.iconrandomiser", [] {
                if (config::get<bool>("player.iconrandomiser", false)) return;
                // Back to the saved look at once. Earlier versions wrote the
                // random icons into the user's profile and lost the real ones.
                iconkit::Kit::get().clearRandom();
                iconkit::applyToLevel();
            });
        }

        [[nodiscard]] const char* getId() const override { return "Icon Randomiser"; }
    };

    REGISTER_HACK(IconRandomiser)

    class $modify(IconRandomiserPLHook, PlayLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("player.iconrandomiser")

        void resetLevel() override {
            iconkit::Kit::get().randomise(
                config::get<bool>("player.iconrandomiser.icons", true),
                config::get<bool>("player.iconrandomiser.colors", false)
            );
            PlayLayer::resetLevel();
        }
    };
}
