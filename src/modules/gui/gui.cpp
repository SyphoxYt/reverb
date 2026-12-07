#include <modules/gui/namespace.hpp>
#include "gui.hpp"

#include <algorithm>
#include <modules/config/config.hpp>

#include "blur/blur.hpp"
#include "cocos/cocos.hpp"
#include "imgui/imgui.hpp"
#include "theming/manager.hpp"

#include "components/base-component.hpp"
#include "components/button.hpp"
#include "components/color.hpp"
#include "components/combo.hpp"
#include "components/filesystem-combo.hpp"
#include "components/float-toggle.hpp"
#include "components/input-float.hpp"
#include "components/input-int.hpp"
#include "components/input-text.hpp"
#include "components/int-toggle.hpp"
#include "components/keybind.hpp"
#include "components/label-settings.hpp"
#include "components/label.hpp"
#include "components/radio.hpp"
#include "components/slider.hpp"
#include "components/toggle.hpp"

namespace reverb::ui {
    MenuTab::MenuTab(std::string title, bool isSearchedFor)
        : m_title(std::move(title)), m_isSearchedFor(isSearchedFor) {}

    Component* MenuTab::addComponent(ComponentPtr component) {
        return m_components.emplace_back(std::move(component)).get();
    }

    void MenuTab::removeComponent(Component* component) {
        std::erase_if(m_components, [component](auto& ptr) {
            return ptr.get() == component;
        });
    }

    void MenuTab::sortComponents(std::initializer_list<std::string_view> order) {
        std::ranges::stable_sort(m_components, [order](auto const& left, auto const& right) {
            auto rank = [order](Component const& component) {
                auto const it = std::ranges::find(order, component.getId());
                return it == order.end()
                    ? order.size()
                    : static_cast<size_t>(std::distance(order.begin(), it));
            };
            return rank(*left) < rank(*right);
        });
    }

    LabelComponent* MenuTab::addLabel(std::string title) {
        return static_cast<LabelComponent*>(this->addComponent(
            std::make_unique<LabelComponent>(std::move(title))
        ));
    }

    ToggleComponent* MenuTab::addToggle(std::string id) {
        std::string name = id;
        return this->addToggle(std::move(name), std::move(id));
    }

    ToggleComponent* MenuTab::addToggle(std::string title, std::string id) {
        return static_cast<ToggleComponent*>(this->addComponent(
            std::make_unique<ToggleComponent>(std::move(id), std::move(title))
        ));
    }

    RadioButtonComponent* MenuTab::addRadioButton(
        std::string title, std::string id, int value
    ) {
        return static_cast<RadioButtonComponent*>(this->addComponent(
            std::make_unique<RadioButtonComponent>(std::move(id), std::move(title), value)
        ));
    }

    ComboComponent* MenuTab::addCombo(
        std::string title, std::string id, std::vector<std::string> items, int value
    ) {
        return static_cast<ComboComponent*>(this->addComponent(
            std::make_unique<ComboComponent>(std::move(id), std::move(title), std::move(items), value)
        ));
    }

    ComboComponent* MenuTab::addCombo(
        std::string id, std::vector<std::string> items, int value
    ) {
        std::string title = id;
        return this->addCombo(std::move(title), std::move(id), std::move(items), value);
    }

    FilesystemComboComponent* MenuTab::addFilesystemCombo(
        std::string title, std::string id, std::filesystem::path directory
    ) {
        return static_cast<FilesystemComboComponent*>(this->addComponent(
            std::make_unique<FilesystemComboComponent>(std::move(id), std::move(title), std::move(directory))
        ));
    }

    FilesystemComboComponent* MenuTab::addFilesystemCombo(
        std::string id, std::filesystem::path directory
    ) {
        std::string title = id;
        return this->addFilesystemCombo(std::move(title), std::move(id), std::move(directory));
    }

    SliderComponent* MenuTab::addSlider(
        std::string title, std::string id, float min, float max, std::string format
    ) {
        return static_cast<SliderComponent*>(this->addComponent(
            std::make_unique<SliderComponent>(std::move(title), std::move(id), min, max, std::move(format))
        ));
    }

    SliderComponent* MenuTab::addSlider(
        std::string id, float min, float max, std::string format
    ) {
        std::string title = id;
        return this->addSlider(std::move(title), std::move(id), min, max, std::move(format));
    }

    InputFloatComponent* MenuTab::addInputFloat(
        std::string title, std::string id, float min, float max, std::string format
    ) {
        return static_cast<InputFloatComponent*>(this->addComponent(
            std::make_unique<InputFloatComponent>(std::move(title), std::move(id), min, max, std::move(format))
        ));
    }

    InputFloatComponent* MenuTab::addInputFloat(
        std::string id, float min, float max, std::string format
    ) {
        std::string title = id;
        return this->addInputFloat(std::move(title), std::move(id), min, max, std::move(format));
    }

    InputIntComponent* MenuTab::addInputInt(
        std::string title, std::string id, int min, int max
    ) {
        return static_cast<InputIntComponent*>(this->addComponent(
            std::make_unique<InputIntComponent>(std::move(title), std::move(id), min, max)
        ));
    }

    InputIntComponent* MenuTab::addInputInt(std::string id, int min, int max) {
        std::string title = id;
        return this->addInputInt(std::move(title), std::move(id), min, max);
    }

    IntToggleComponent* MenuTab::addIntToggle(
        std::string title, std::string id, int min, int max
    ) {
        return static_cast<IntToggleComponent*>(this->addComponent(
            std::make_unique<IntToggleComponent>(std::move(title), std::move(id), min, max)
        ));
    }

    IntToggleComponent* MenuTab::addIntToggle(std::string id, int min, int max) {
        std::string title = id;
        return this->addIntToggle(std::move(title), std::move(id), min, max);
    }

    FloatToggleComponent* MenuTab::addFloatToggle(
        std::string title, std::string id, float min, float max, std::string format
    ) {
        return static_cast<FloatToggleComponent*>(this->addComponent(
            std::make_unique<FloatToggleComponent>(std::move(title), std::move(id), min, max, std::move(format))
        ));
    }

    FloatToggleComponent* MenuTab::addFloatToggle(
        std::string id, float min, float max, std::string format
    ) {
        std::string title = id;
        return this->addFloatToggle(std::move(title), std::move(id), min, max, std::move(format));
    }

    InputTextComponent* MenuTab::addInputText(std::string title, std::string id) {
        return static_cast<InputTextComponent*>(this->addComponent(
            std::make_unique<InputTextComponent>(std::move(title), std::move(id))
        ));
    }

    InputTextComponent* MenuTab::addInputText(std::string id) {
        std::string title = id;
        return this->addInputText(std::move(title), std::move(id));
    }

    ButtonComponent* MenuTab::addButton(std::string title) {
        return static_cast<ButtonComponent*>(this->addComponent(
            std::make_unique<ButtonComponent>(std::move(title))
        ));
    }

    ColorComponent* MenuTab::addColorComponent(
        std::string title, std::string id, bool hasOpacity
    ) {
        return static_cast<ColorComponent*>(this->addComponent(
            std::make_unique<ColorComponent>(std::move(title), std::move(id), hasOpacity)
        ));
    }

    ColorComponent* MenuTab::addColorComponent(std::string id, bool hasOpacity) {
        std::string title = id;
        return this->addColorComponent(std::move(title), std::move(id), hasOpacity);
    }

    KeybindComponent* MenuTab::addKeybind(
        std::string title, std::string id, bool canDelete
    ) {
        return static_cast<KeybindComponent*>(this->addComponent(
            std::make_unique<KeybindComponent>(std::move(title), std::move(id), canDelete)
        ));
    }

    LabelSettingsComponent* MenuTab::addLabelSetting(labels::LabelSettings* settings) {
        return static_cast<LabelSettingsComponent*>(this->addComponent(
            std::make_unique<LabelSettingsComponent>(settings)
        ));
    }

    MenuTab* MenuTab::find(std::string_view name) { return &Engine::get().findTab(name); }

    void Engine::setRenderer(RendererType type) {
        if (type != RendererType::ImGui && type != RendererType::Cocos2d)
            return;

        sortComponentsToDefaultOrder();

        auto tm = ThemeManager::get();
        if (m_renderer && type == m_renderer->getType()) return;
        if (m_renderer) {
            // Tear down the old renderer completely before constructing the
            // next one. In particular, Cocos popups must not survive into the
            // ImGui renderer's next frame as duplicate menu content.
            m_renderer->shutdown();
            m_renderer.reset();
        }

        switch (type) {
            default:
            case RendererType::ImGui:
                m_renderer = std::make_unique<reverb::ui::imgui::ImGuiRenderer>();
                break;
            case RendererType::Cocos2d:
                m_renderer = std::make_unique<cocos::CocosRenderer>();
                break;
        }

        m_renderer->init();

        // The theme manager owns the persistent blur preference. Reading the
        // transient UI config here reset blur to off during renderer changes.
        blur::toggle(tm->getBlurEnabled() && type != RendererType::Cocos2d);
    }

    void Engine::sortComponentsToDefaultOrder() {
        for (auto& tab : m_tabs) {
            auto const& title = tab.getTitle();
            if (title == "tab.bypass") tab.sortComponents({
                "bypass.charfilter", "bypass.challengelevel", "bypass.keymaster", "bypass.unlockmainlevels",
                "bypass.musiccustomizer", "creator.sliderlimit", "bypass.treasureroom", "bypass.unlockicons",
                "bypass.unlockshops", "bypass.unlockvaults", "bypass.unlockpaths", "bypass.charlimit",
                "bypass.levelkick", "bypass.instantcomplete", "bypass.showspamcomments", "bypass.swiftclick"
            });
            else if (title == "tab.creator") tab.sortComponents({
                "creator.accuratesave", "bypass.copybypass", "creator.customobjectbypass", "creator.defaultsongbypass",
                "creator.editorextension", "creator.freescroll", "creator.hideui", "creator.leveledit",
                "creator.multipletrails", "creator.nocopymark", "creator.placeover", "creator.smoothtrail",
                "creator.toolboxbypass", "creator.triggervaluebypass", "bypass.verifyhack", "creator.editorwave",
                "creator.noplaytestzoom", "creator.nodeathx", "creator.hidetriggers", "creator.resetpercentonsave"
            });
            else if (title == "tab.player") tab.sortComponents({
                "level.accuratepercentage", "player.ballrotation", "player.classicparticles", "level.legacypulse",
                "level.legacytrail", "player.legacywavetrail", "player.customwavetrail", "player.customglow",
                "player.customparticlecolor", "level.coinshower",
                "level.frozenanimations", "level.hidepausebtn", "level.hidepause", "player.hideplayer",
                "player.iconrandomiser", "level.nocamera", "level.nocircleeffect", "player.nodashfire",
                "player.nodeatheffect", "level.nodonotflip", "player.noghosttrail", "level.noglow", "level.nomirror",
                "level.noparticles", "level.noorbring", "level.noportalcircle",
                "level.noportallightning", "level.nopulse",
                "player.norespawnflash", "player.norobotfire", "level.noshader", "level.noshake",
                "player.nospiderdash", "player.noswingfire", "player.notrail", "player.alwaystrail",
                "player.nowavetrailbehind", "player.notrailbehindwave", "player.nowavetrail", "player.ontop",
                "player.solidwavetrail", "player.trailcutting", "player.wavetrailondeath", "player.forceghosttrail",
                "player.nohidetrigger", "player.noplatformersquish", "player.novehicleparticles",
                "player.pause-icon-changer", "player.mutelevelaudioondeath", "player.muterewardssfx"
            });
            else if (title == "tab.level") tab.sortComponents({
                "level.zeropercentpractice", "bypass.pausebuffering", "level.platgamemodes", "player.autoclick",
                "level.autodeafen", "level.autodeafen.chord-label", "level.autodeafen.capture",
                "player.autokill", "level.automusicsync", "level.autopickupcoins",
                "level.autosongdownload", "syzzi.click_between_frames.toggle", "bypass.checkpointlimit",
                "level.practicecoins", "level.confirmexit", "level.confirmfullreset", "level.confirmrestart",
                "level.confirmpractice", "level.forceice", "level.forceplatformer", "player.framestepper",
                "level.hitbox_multiplier", "level.instantmirror", "player.jumphack", "player.noclip",
                "player.noclip.limits",
                "level.allpassable", "level.pauseduringcomplete", "level.practicefix", "bypass.practicemusic",
                "level.randomseed", "level.replaylastcheckpoint", "player.respawndelay", "player.shipcopter",
                "level.showhitboxes", "level.showhitboxes.ondeath", "level.showtriggers", "level.smartstartpos", "level.startposresetcam",
                "level.startpos_switcher", "level.stoptrigondeath", "level.autoldm", "level.autopracticemode",
                "level.checkpointdelay", "level.alwaysshowcoins", "level.hidelevelcomplete", "level.layoutmode",
                "level.legacyreversephysics", "level.mutelevelsfx", "level.pausecount", "player.showtrajectory",
                "level.shadowmode", "player.clicktp"
            });
            else if (title == "tab.labels") tab.sortComponents({
                "labels.visible", "labels.show-in-editor", "labels.cheat-indicator.visible", "level.showtotalattempts",
                "level.matchlabelfonts", "global.show-taps", "labels.add-new", "labels.add-image", "labels.presets", "labels.import", "labels.export"
            });
            else if (title == "tab.global") tab.sortComponents({
                "bypass.allowlowvolume", "global.compacteditorlevels", "global.compactprofilecomments",
                "global.custombackground", "bypass.fastchests", "global.loadaudiotomemory", "global.lockcursor",
                "bypass.menugameplay", "level.nomusicfadeout", "global.notransition", "global.pitchshift",
                "global.pitchshift.shuffle",
                "global.threadpriority", "global.transitionspeed", "global.transparentlists", "global.noshortnumbers",
                "global.discordrpc", "global.hidetextalerts", "life.open-dashboard", "life.prevent-during-gameplay"
            });
            else if (title == "tab.safety") tab.sortComponents({
                "global.autosafemode", "global.safemode", "global.disablecheats"
            });
            else if (title == "tab.display") tab.sortComponents({
                "global.fpsbypass", "global.tpsbypass", "global.frame-extrapolation", "square3ang.cbfextrapolate.toggle",
                "global.vsync", "global.lockdelta", "interface.stretched-resolution"
            });
            else if (title == "tab.speedhack") tab.sortComponents({
                "global.speedhack", "global.audiospeed", "global.audiospeed.sync"
            });
            else if (title == "tab.interface") tab.sortComponents({
                "level.hideendscreenextras", "global.hidemenusnow", "uiScale", "interface.dpi-scaling",
                "fontIndex", "fontSize", "interface.reload-fonts", "layout", "style", "blurEnabled",
                "menu.animateWindows", "menu.horizontallyCenter", "interface.accent-color", "accent",
                "interface.background-color", "background", "interface.language", "language.index"
            });
            else if (title == "tab.recorder") tab.sortComponents({
                "common.new", "common.save", "common.load", "common.delete", "bot.ignore-inputs", "bot.autosave",
                "bot.import-convert", "bot.open-replays-folder", "recorder.start", "recorder.stop", "recorder.fps",
                "recorder.endscreen", "recorder.bitrate", "recorder.resolution.x", "recorder.resolution.y",
                "recorder.hide-preview", "recorder.codecIdx", "recorder.colorspace", "recorder.presets"
            });
            else if (title == "tab.screenshot") tab.sortComponents({ "ui.screenshot.mode", "ui.screenshot.capture" });
            else if (title == "tab.shortcuts") tab.sortComponents({
                "shortcuts.p1jump", "shortcuts.p2jump", "shortcuts.options", "shortcuts.uncomplete-level",
                "shortcuts.restart-level", "shortcuts.toggle-practice", "shortcuts.place-checkpoint",
                "shortcuts.remove-checkpoint", "shortcuts.save-folder", "shortcuts.reset-bg-volume",
                "shortcuts.reset-sfx-volume", "shortcuts.recount-secret-coins", "shortcuts.show-level-password",
                "shortcuts.show-graphic-settings", "shortcuts.devtools", "shortcuts.crashgame"
            });
        }
    }

    RendererType Engine::getRendererType() {
        auto& engine = Engine::get();
        if (!engine.isInitialized()) return RendererType::None;
        if (!engine.m_renderer) return RendererType::None;
        return engine.m_renderer->getType();
    }

    Engine& Engine::get() {
        static Engine s_engine;
        return s_engine;
    }

    void Engine::init() {
        m_initialized = true;
        setRenderer(ThemeManager::get()->getRenderer());
    }

    void Engine::toggle() const {
        if (!m_renderer) return;
        m_renderer->toggle();
    }

    MenuTab& Engine::findTab(std::string_view name) {
        for (auto& tab : m_tabs) {
            if (tab.getTitle() == name) {
                return tab;
            }
        }

        // If the tab does not exist, create a new one.
        m_tabs.emplace_back(std::string(name), false);

        // Make sure built-in tabs are sorted in a specific way and come first
        static constexpr std::array<std::string_view, 15> builtInTabs = {
            "tab.reverb", "tab.keybinds", "tab.bypass", "tab.screenshot", "tab.creator",
            "tab.interface", "tab.player", "tab.level", "tab.labels", "tab.global",
            "tab.recorder", "tab.safety", "tab.shortcuts", "tab.display", "tab.speedhack"
        };

        std::ranges::sort(m_tabs, [](auto const& a, auto const& b) {
            auto aIt = std::ranges::find(builtInTabs, a.getTitle());
            auto bIt = std::ranges::find(builtInTabs, b.getTitle());
            if (aIt != builtInTabs.end() && bIt != builtInTabs.end()) {
                return aIt - builtInTabs.begin() < bIt - builtInTabs.begin();
            }

            if (aIt != builtInTabs.end()) return true;
            if (bIt != builtInTabs.end()) return false;

            return a.getTitle() < b.getTitle();
        });

        // tell the renderer to update the tabs if we're past the initialization stage
        if (m_initialized && m_renderer) m_renderer->updateTabs();

        // find the tab again (now that we sorted them)
        return findTab(name);
    }

    Engine::Engine() {
        m_tabs.reserve(16);
    }
}
