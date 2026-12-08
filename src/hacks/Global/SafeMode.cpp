#include <modules/api/mods.hpp>
#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/cocos/nodes/CCMenuItemExt.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/components/button.hpp>
#include <modules/hack/hack.hpp>
#include "SafeMode.hpp"

#include <Geode/binding/GameStatsManager.hpp>

#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelPage.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/RetryLevelLayer.hpp>

#include <modules.hpp>
#include <cctype>
#include <ranges>
#include <string>
#include <array>

namespace reverb::hacks::Labels {
    void disablePointercrateVelocityLabels();
}

namespace reverb::hacks::Global {
    enum class SafeModeState {
        Normal,   // no cheats detected
        Cheating, // cheats detected
        Tripped   // cheated in current attempt
    };

    // Contains the state of activated hacks in an attempt
    std::map<std::string_view, bool> s_attemptCheats;
    std::map<std::string_view, bool> const& getAttemptCheats() { return s_attemptCheats; }

    // Whether the last attempt had tripped any cheats
    bool s_trippedLastAttempt = false;

    int getCheatIndicatorStatus() {
        bool const active = config::getTemp("hasCheats", false);
        bool const tripped = config::getTemp("trippedSafeMode", false);
        bool const noclipActive = config::get<bool>("player.noclip", false);
        int const noclipDeaths = config::getTemp<int>("noclipDeaths", 0);
        // Noclip is amber while enabled but still clean; the first recorded
        // failed attempt changes it to the normal red cheating state.
        if (noclipActive && noclipDeaths > 0) return 2;
        if (!active) return (tripped || noclipActive) ? 1 : 0;

        // The default keeps the existing behavior. Pointercrate Reference is
        // deliberately conservative: known gameplay-changing toggles are red;
        // any other active Reverb cheat remains amber because the list's
        // published spreadsheet does not certify Reverb as a whole.
        if (config::get<int>("labels.cheat-indicator.ruleset", 0) == 0) return 2;

        static constexpr std::array<std::string_view, 47> knownDisallowed = {
            "Auto Clicker", "Pause Buffering", "Physics Bypass", "Lock Delta",
            "Coin Shower", "Frozen Animations", "Auto Pickup Coins", "Hide Pause Menu",
            "Hide Pause Button", "Hide Endscreen Cheats", "Hide Player", "Hide Endscreen Extras",
            "No Camera", "No Camera Zoom", "Bot", "No Dash Fire", "Speedhack", "Force Ice",
            "No Mirror", "All Modes in Platformer", "Force Platformer", "Frame Stepper",
            "Velocity", "Hitbox Multiplier", "Instant Complete", "Jump Hack", "Noclip",
            "Noclip Limits", "No Collision", "All Passable", "Random Seed", "Shipcopter",
            "Show Hitboxes", "Player on Top", "Layout Mode", "Shadow Mode", "Show Trajectory",
            "Show Triggers", "Click Teleport", "Legacy Reverse Physics", "Real Time",
            "No Shaders", "Free Scroll", "Force Ghost Trail", "No Hide Trigger",
            "Instant Mirror", "Pause Countdown"
        };

        for (auto const& item : hack::getCheatingHacks()) {
            if (!item || !item->isCheating()) continue;
            std::string_view const id = item->getId();
            if (std::ranges::find(knownDisallowed, id) != knownDisallowed.end()) return 2;
        }
        for (auto& [id, callback] : api::getCheats()) {
            if (!callback || !callback()) continue;
            std::string normalized(id);
            std::ranges::transform(normalized, normalized.begin(), [](unsigned char ch) {
                return static_cast<char>(std::tolower(ch));
            });
            if (normalized.find("noclip") != std::string::npos ||
                normalized.find("speedhack") != std::string::npos ||
                normalized.find("autoclick") != std::string::npos ||
                normalized.find("bot") != std::string::npos) return 2;
        }
        return 1;
    }

    class $hack(AutoSafeMode) {
        static bool hasCheats() {
            for (auto& callback : api::getCheats() | std::views::values) {
                if (callback()) return true;
            }

            auto const& hacks = hack::getCheatingHacks();
            return std::ranges::any_of(hacks, [](auto& hack) {
                return hack->isCheating();
            });
        }

        static bool shouldEnable() {
            if (!config::get<bool>("global.autosafemode", false))
                return false;

            return s_trippedLastAttempt || hasCheats();
        }

        static bool updateCheatStates() {
            bool hasActiveCheats = false;
            for (auto const& hack : hack::getCheatingHacks()) {
                if (hack->isCheating()) {
                    s_attemptCheats[hack->getId()] = true;
                    hasActiveCheats = true;
                } else if (s_attemptCheats.contains(hack->getId())) {
                    s_attemptCheats[hack->getId()] = false;
                }
            }
            for (auto& [id, active] : api::getCheats()) {
                if (active()) {
                    s_attemptCheats[id] = true;
                    hasActiveCheats = true;
                } else if (s_attemptCheats.contains(id)) {
                    s_attemptCheats[id] = false;
                }
            }
            return hasActiveCheats;
        }

        static std::string constructMessage() {
            std::string message = "";
            message.reserve(s_attemptCheats.size() * 20);
            for (auto const& [id, active] : s_attemptCheats) {
                auto const displayId = id == "Show Layout" && config::get<bool>("level.shadowmode", false)
                    ? std::string_view("Shadow Mode")
                    : id;
                fmt::format_to(std::back_inserter(message), "- {}{}</c>\n", active ? "<cr>" : "<co>", displayId);
            }

            // Remove the last newline
            if (!message.empty())
                message.pop_back();

            return message;
        }

        static void showPopup(std::string const& message) {
            if (!s_trippedLastAttempt && !hasCheats())
                return;

            FLAlertLayer::create(
                nullptr,
                "Cheats Detected", message, "OK",
                nullptr, 400, true, 0, 1
            )->show();
        }

        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.safety");

            config::setIfEmpty("global.autosafemode", true);
            config::setIfEmpty("global.autosafemode.warn-popup", true);

            tab->addToggle("global.autosafemode")->handleKeybinds()->setDescription()->addOptions([](auto options) {
                options->addToggle("global.autosafemode.warn-popup")->setDescription();
            });
        }

        void update() override {
            // This pass already evaluates every local and external callback.
            // Reuse the result instead of scanning all modules a second time.
            auto hasCheats = this->updateCheatStates();
            s_trippedLastAttempt |= hasCheats;
            config::setTemp("hasCheats", hasCheats);
            config::setTemp("trippedSafeMode", s_trippedLastAttempt);
        }

        float updateInterval() const override { return 0.1f; }

        [[nodiscard]] const char* getId() const override { return "Auto Safe Mode"; }
    };

    class $hack(SafeMode) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.safety");

            config::setIfEmpty("global.safemode", false);
            config::setIfEmpty("global.safemode.freeze_attempts", true);
            config::setIfEmpty("global.safemode.freeze_jumps", true);
            config::setIfEmpty("global.safemode.freeze_best_run", false);
            config::setIfEmpty("global.safemode.warn-popup", true);

            tab->addToggle("global.safemode")->handleKeybinds()->setDescription()
               ->addOptions([](auto options) {
                   options->addToggle("global.safemode.warn-popup")->setDescription();
                   options->addToggle("global.safemode.freeze_attempts");
                   options->addToggle("global.safemode.freeze_jumps");
                   options->addToggle("global.safemode.freeze_best_run");
               });
        }

        [[nodiscard]] const char* getId() const override { return "Safe Mode"; }
    };

    REGISTER_HACK(AutoSafeMode)
    REGISTER_HACK(SafeMode)

    class $hack(DisableCheats) {
        // Keep this map limited to disallowed gameplay features and their
        // Reverb equivalents; do not blanket-reset unrelated visual settings.
        // No Shaders is included as an explicit always-disable exception.
        static constexpr std::array<std::string_view, 44> disallowedSettings = {
            "bypass.pausebuffering",
            "global.tpsbypass.toggle",
            "global.lockdelta",
            "global.lockdelta.realtime",
            "global.speedhack.toggle",
            "level.platgamemodes",
            "level.allpassable",
            "level.autopickupcoins",
            "level.coinshower",
            "level.frozenanimations",
            "level.forceice",
            "level.forceplatformer",
            "level.hidepause",
            "level.hidepausebtn",
            "level.hideendscreenextras",
            "level.nocamera",
            "level.nocamerazoom",
            "level.layoutmode",
            "level.randomseed",
            "level.nomirror",
            "level.layoutmode.shadowmode",
            "level.shadowmode",
            "level.showhitboxes",
            "level.showtriggers",
            "level.hitbox_multiplier",
            "player.autoclick",
            "player.framestepper",
            "player.hideplayer",
            "player.jumphack",
            "player.noclip",
            "player.noclip.limits",
            "player.nodashfire",
            "player.ontop",
            "player.shipcopter",
            "player.showtrajectory",
            "player.forceghosttrail",
            "player.nohidetrigger",
            "bypass.instantcomplete",
            "player.clicktp",
            "level.legacyreversephysics",
            "level.noshader",
            "creator.freescroll",
            "level.instantmirror",
            "level.pausecount"
        };

        static void turnOffActiveCheats() {
            // Stop the bot first: it restores the timing settings it borrowed,
            // so the disallowed-feature pass must run after that restoration.
            if (config::get<int>("bot.state", 0) != 0) config::set("bot.state", 0);

            for (auto key : disallowedSettings) {
                if (config::get<bool>(key, false)) config::set(key, false);
            }

            // The configured wave-pulse size is allowed up to 2.1. Preserve
            // normal trail settings and only switch off the custom trail when
            // its requested size exceeds that limit.
            if (config::get<bool>("player.customwavetrail", false) &&
                config::get<double>("player.customwavetrail.scale", 1.0) > 2.1)
                config::set("player.customwavetrail", false);

            // This display preference hides the run's cheat state from the
            // completion screen; the rules mark hiding that information as disallowed.
            if (!config::get<bool>("labels.cheat-indicator.endscreen", true))
                config::set("labels.cheat-indicator.endscreen", true);
            Labels::disablePointercrateVelocityLabels();
        }

        void init() override {
            reverb::ui::MenuTab::find("tab.safety")->addButton("global.disablecheats")
                ->setDescription()
                ->callback([] { turnOffActiveCheats(); });
        }

        [[nodiscard]] const char* getId() const override { return "Disable Cheats"; }
    };
    REGISTER_HACK(DisableCheats)

    class $modify(SafeModePLHook, PlayLayer) {
        struct Fields {
            std::uint32_t totalJumps;
            std::uint32_t totalAttempts;
        };

        ENABLE_SAFE_HOOKS_ALL()

        bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
            auto* GSM = utils::get<GameStatsManager>();

            m_fields->totalJumps = GSM->getStat("1");
            m_fields->totalAttempts = GSM->getStat("2");

            if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

            return true;
        }

        void destroyPlayer(PlayerObject* player, GameObject* object) override {
            bool original = this->m_isTestMode;
            bool safeMode = config::get<bool>("global.safemode", false);

            if (safeMode || AutoSafeMode::shouldEnable()) {
                this->m_isTestMode = true;

                auto* GSM = utils::get<GameStatsManager>();

                if (config::get<bool>("global.safemode.freeze_jumps", true))
                    GSM->setStat("1", m_fields->totalJumps);
                if (config::get<bool>("global.safemode.freeze_attempts", true))
                    GSM->setStat("2", m_fields->totalAttempts);
            }

            PlayLayer::destroyPlayer(player, object);

            this->m_isTestMode = original;
        }

        void resetLevel() override {
            bool safeMode = config::get<bool>("global.safemode", false);

            if ((safeMode || AutoSafeMode::shouldEnable()) && config::get<bool>("global.safemode.freeze_attempts", true))
                this->m_level->m_attempts = this->m_level->m_attempts - 1;

            s_trippedLastAttempt = false;
            s_attemptCheats.clear();
            config::setTemp("currentRunJumps", int64_t{0});
            PlayLayer::resetLevel();
        }

        void levelComplete() {
            bool original = this->m_isTestMode;
            bool safeMode = config::get<bool>("global.safemode", false);

            if (safeMode || AutoSafeMode::shouldEnable())
                this->m_isTestMode = true;

            PlayLayer::levelComplete();

            this->m_isTestMode = original;
        }
    };

    class $modify(SafeModePOHook, PlayerObject) {
        ENABLE_SAFE_HOOKS_ALL()

        void incrementJumps() {
            auto jumps = config::getTemp<int64_t>("currentRunJumps", 0);
            config::setTemp("currentRunJumps", jumps + 1);
            if ((config::get<bool>("global.safemode", false) || AutoSafeMode::shouldEnable())
                && config::get<bool>("global.safemode.freeze_jumps", true))
                return;

            PlayerObject::incrementJumps();
        }
    };

    #define NormalColor reverb::ui::Colors::GREEN
    #define CheatingColor reverb::ui::Colors::RED
    #define TrippedColor reverb::ui::Color { 1.f, 0.48f, 0.08f }

    static CCMenuItemSpriteExtra* createCI() {
        auto ci = cocos2d::CCLabelBMFont::create(".", "bigFont.fnt");
        auto const indicatorStatus = getCheatIndicatorStatus();
        auto color = indicatorStatus == 2 ? CheatingColor : indicatorStatus == 1 ? TrippedColor : NormalColor;
        ci->setColor(color.toCCColor3B());
        auto msg = AutoSafeMode::constructMessage();
        auto btn = reverb::ui::cocos::createSpriteExtra(ci, [msg = std::move(msg)](auto) {
            AutoSafeMode::showPopup(msg);
        });
        btn->setAnchorPoint({0.45f, 0.2f});
        btn->setPosition({-165, 100});
        btn->setID("cheat-indicator"_spr);
        return btn;
    }

    class $modify(SafeModeRLLHook, RetryLevelLayer) {
        void customSetup() override {
            RetryLevelLayer::customSetup();
            if (!config::get<bool>("labels.cheat-indicator.endscreen", true))
                return;

            m_mainMenu->addChild(createCI());
        }
    };

    class $modify(SafeModeELLHook, EndLevelLayer) {
        ENABLE_FIRST_HOOKS_ALL()

        void customSetup() override {
            EndLevelLayer::customSetup();

            if (s_attemptCheats.contains("Bot")) {
                CCNode* chainlt = m_mainLayer->getChildByID("chain-left");
                if (!chainlt) chainlt = m_mainLayer->getChildByType<cocos2d::CCSprite*>(0);
                if (chainlt) chainlt->setPositionX(chainlt->getPositionX() - 10.f);

                CCNode* chainrt = m_mainLayer->getChildByID("chain-right");
                if (!chainrt) chainrt = m_mainLayer->getChildByType<cocos2d::CCSprite*>(1);
                if (chainrt) chainrt->setPositionX(chainrt->getPositionX() + 10.f);
            }

            if (!config::get<bool>("labels.cheat-indicator.endscreen", true))
                return;

            auto btn = createCI();
            if (this->getChildByIDRecursive("absolllute.megahack/cheat-indicator")) {
                btn->setPosition({-168, 90});
            }

            auto menu = m_mainLayer->getChildByID("button-menu");
            if (!menu) menu = m_mainLayer->getChildByType<cocos2d::CCMenu>(0);
            if (menu) menu->addChild(btn);
        }
    };

    /// ==========
    /// "Cheats Enabled" warning popup
    /// ==========

    static bool manualSafeModePopup() {
        if (!config::get<"global.safemode", bool>(false)) {
            return false;
        }

        if (!config::get<"global.safemode.warn-popup", bool>(true)) {
            return false;
        }

        s_attemptCheats.clear();
        AutoSafeMode::updateCheatStates();

        // edge case: noclip is only considered a cheat if you die while using it
        if (config::get<"player.noclip", bool>()) {
            s_attemptCheats["Noclip"] = false;
        }

        if (config::get<"level.showhitboxes", bool>()) {
            s_attemptCheats["Show Hitboxes"] = true;
        }

        FLAlertLayer* popup;
        if (s_attemptCheats.empty() ) {
            popup = FLAlertLayer::create(
                nullptr,
                "Safe Mode (Reverb)",
                "<cr>Progress saving is disabled.</c>\n\n"
                "<cy>Safe Mode is enabled. Progress will NOT be saved for any attempts until you disable Safe Mode.</c>",
                "OK", nullptr, 400, true, 0, 1
            );
        } else {
            popup = FLAlertLayer::create(
                nullptr,
                "Safe Mode (Reverb)",
                fmt::format(
                    "<cr>Progress saving is disabled.</c>\n\n"
                    "<cy>Safe Mode is enabled. Progress will NOT be saved for any attempts until you disable Safe Mode.</c>"
                    "\n\n<cy>Active cheats ({}):</c>\n{}",
                    s_attemptCheats.size(),
                    AutoSafeMode::constructMessage()
                ), "OK",
                nullptr, 400, true, 0, 1
            );
        }

        if (popup->m_scrollingLayer) {
            popup->m_scrollingLayer->m_contentLayer->setPositionY(0.f);
        }
	    popup->show();

        return true;
    }

    static bool showCheatWarn() {
        if (manualSafeModePopup()) {
            return true;
        }

        if (!config::get<"global.autosafemode.warn-popup", bool>(true)) {
            return false;
        }

        if (!config::get<"global.autosafemode", bool>(true)) {
            return false;
        }

        s_attemptCheats.clear();
        AutoSafeMode::updateCheatStates();

        // edge case: noclip is only considered a cheat if you die while using it
        if (config::get<"player.noclip", bool>()) {
            s_attemptCheats["Noclip"] = false;
        }

        if (config::get<"level.showhitboxes", bool>()) {
            s_attemptCheats["Show Hitboxes"] = true;
        }

        if (s_attemptCheats.empty() ) {
            return false;
        }

        auto popup = FLAlertLayer::create(
            nullptr,
            "Auto-Safe Mode (Reverb)",
            fmt::format(
                "<cr>Progress saving is disabled.</c>\n\n"
                "<cy>Auto-Safe Mode is active because cheats are enabled.</c>\n"
                "While this is active, progress will <cr>NOT</c> be saved.\n\n"
                "<cy>Active cheats ({}):</c>\n{}",
                s_attemptCheats.size(),
                AutoSafeMode::constructMessage()
            ), "OK",
            nullptr, 400, true, 0, 1
        );

        if (popup->m_scrollingLayer) {
            popup->m_scrollingLayer->m_contentLayer->setPositionY(0.f);
        }
        popup->show();

        return true;
    }

#define DEFINE_WARN_HOOK(name, cls, ...)           \
    class $modify(name, cls) {                     \
        ENABLE_FIRST_HOOKS_ALL()                   \
        struct Fields {                            \
            bool m_shownCheatWarn = false;         \
        };                                         \
        void onPlay(CCObject* sender) {            \
            if (!m_fields->m_shownCheatWarn __VA_ARGS__) { \
                m_fields->m_shownCheatWarn = true; \
                if (showCheatWarn()) return;       \
            }                                      \
            cls::onPlay(sender);                   \
        }                                          \
    }

    DEFINE_WARN_HOOK(CheatsEnabledWarnLPHook, LevelPage, && m_level->m_levelID >= 0);
    DEFINE_WARN_HOOK(CheatsEnabledWarnELLHook, EditLevelLayer);
    DEFINE_WARN_HOOK(CheatsEnabledWarnLILHook, LevelInfoLayer);
}
