#include <modules/config/config.hpp>
#include <hacks/Level/DecorativeObjectIDs.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

namespace reverb::hacks::Level {

    // thanks toby for permission!
    // https://github.com/TobyAdd/GDH/blob/main/src/layoutMode.cpp

    static std::unordered_set<int> s_objectFilter = { 16, 17, 221, 743, 744, 899, 900, 915, 1006, 32, 33, 899, 900, 29, 30, 104, 105, 717, 718, 1007, 1520, 2903, 3029, 3030, 3031, 2999, 3606, 3612, 3009, 3010, 3014, 3015, 3021, 3020, 1818, 1819, 32, 33, 1612, 1613, 3608};

    class $modify(LayoutModePLHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("level.layoutmode")

        struct Fields {
            bool m_hasLayoutMode = false;
        };

        void processCreateObjectsFromSetup() {
            m_fields->m_hasLayoutMode = true;
            PlayLayer::processCreateObjectsFromSetup();
        }

        void addObject(GameObject* obj) {
            if (s_objectFilter.contains(obj->m_objectID)) {
                obj->m_isHide = true;
                return;
            }

            obj->m_hasNoGlow = true;
            obj->m_activeMainColorID = -1;
            obj->m_activeDetailColorID = -1;
            obj->m_detailUsesHSV = false;
            obj->m_baseUsesHSV = false;
            obj->m_isHide = false;
            obj->setOpacity(255);
            PlayLayer::addObject(obj);
        }
    };

    class $hack(LayoutMode) {
        void init() override {
            config::setIfEmpty("level.layoutmode.background", reverb::ui::Color::fromCCColor3B({ 40, 125, 255 }));
            config::setIfEmpty("level.layoutmode.ground1", reverb::ui::Color::fromCCColor3B({ 0, 102, 255 }));
            config::setIfEmpty("level.layoutmode.ground2", reverb::ui::Color::fromCCColor3B({ 0, 102, 255 }));
            config::setIfEmpty("level.layoutmode.line", reverb::ui::Color::fromCCColor3B({ 255, 255, 255 }));
            config::setIfEmpty("level.layoutmode.middleground1", reverb::ui::Color::fromCCColor3B({ 40, 125, 255 }));
            config::setIfEmpty("level.layoutmode.middleground2", reverb::ui::Color::fromCCColor3B({ 40, 125, 255 }));
            config::setIfEmpty("level.layoutmode.override-bg", true);
            config::setIfEmpty("level.layoutmode.override-ground1", true);
            config::setIfEmpty("level.layoutmode.override-ground2", true);
            config::setIfEmpty("level.layoutmode.override-line", true);
            config::setIfEmpty("level.layoutmode.override-mg1", true);
            config::setIfEmpty("level.layoutmode.override-mg2", true);

            auto tab = reverb::ui::MenuTab::find("tab.level");
            tab->addToggle("level.layoutmode")
                ->handleKeybinds()
                ->setDescription()
                ->addOptions([](auto options) {
                    options->addToggle("level.layoutmode.override-bg");
                    options->addColorComponent("level.layoutmode.background");
                    options->addToggle("level.layoutmode.override-ground1");
                    options->addColorComponent("level.layoutmode.ground1");
                    options->addToggle("level.layoutmode.override-ground2");
                    options->addColorComponent("level.layoutmode.ground2");
                    options->addToggle("level.layoutmode.override-line");
                    options->addColorComponent("level.layoutmode.line");
                    options->addToggle("level.layoutmode.override-mg1");
                    options->addColorComponent("level.layoutmode.middleground1");
                    options->addToggle("level.layoutmode.override-mg2");
                    options->addColorComponent("level.layoutmode.middleground2");
                });
        }

        [[nodiscard]] bool isCheating() const override {
            if (config::get<"level.layoutmode", bool>(false)) {
                return true;
            }

            if (auto pl = utils::get<PlayLayer>()) {
                return static_cast<LayoutModePLHook*>(pl)->m_fields->m_hasLayoutMode;
            }

            return false;
        }

        [[nodiscard]] const char* getId() const override { return "Layout Mode"; }
    };

    REGISTER_HACK(LayoutMode)

    class $modify(LayoutModeGOHook, GameObject) {
        ADD_HOOKS_DELEGATE("level.layoutmode")

        void addGlow(gd::string p0) {
            GameObject::addGlow(std::move(p0));
            if (!utils::get<PlayLayer>()) return; // don't modify in editor

            if ((m_objectType == GameObjectType::Decoration && m_objectID != 44 && m_objectID != 38 && m_objectID != 749 && m_objectID != 747) || m_isNoTouch || s_decoIDs.contains(m_objectID)) { // 44 being practice mode checkpoint, because thats a "decoration"
                m_isHide = true;
            } else {
                m_isHide = false;
            }
        }
    };

    class $modify(LayoutModeGJBGLHook, GJBaseGameLayer) {
        ADD_HOOKS_DELEGATE("level.layoutmode")

        void updateColor(
            cocos2d::ccColor3B& color,
            float fadeTime,
            int colorID,
            bool blending,
            float opacity,
            cocos2d::ccHSVValue& copyHSV,
            int colorIDToCopy,
            bool copyOpacity,
            EffectGameObject* callerObject,
            int unk1,
            int unk2
        ) override {
            if (!m_isEditor) {
                switch (colorID) {
                    case 1000: { // BG
                        if (!config::get<bool>("level.layoutmode.override-bg", false)) break;
                        color = config::get<reverb::ui::Color>("level.layoutmode.background", reverb::ui::Colors::BLUE).toCCColor3B();
                        break;
                    }
                    case 1001: { // G1
                        if (!config::get<bool>("level.layoutmode.override-ground1", false)) break;
                        color = config::get<reverb::ui::Color>("level.layoutmode.ground1", reverb::ui::Colors::BLUE).toCCColor3B();
                        break;
                    }
                    case 1002: { // Line
                        if (!config::get<bool>("level.layoutmode.override-line", false)) break;
                        color = config::get<reverb::ui::Color>("level.layoutmode.line", reverb::ui::Colors::BLUE).toCCColor3B();
                        break;
                    }
                    case 1009: { // G2
                        if (!config::get<bool>("level.layoutmode.override-ground2", false)) break;
                        color = config::get<reverb::ui::Color>("level.layoutmode.ground2", reverb::ui::Colors::BLUE).toCCColor3B();
                        break;
                    }
                    case 1013: { // MG1
                        if (!config::get<bool>("level.layoutmode.override-mg1", false)) break;
                        color = config::get<reverb::ui::Color>("level.layoutmode.middleground1", reverb::ui::Colors::BLUE).toCCColor3B();
                        break;
                    }
                    case 1014: { // MG2
                        if (!config::get<bool>("level.layoutmode.override-mg2", false)) break;
                        color = config::get<reverb::ui::Color>("level.layoutmode.middleground2", reverb::ui::Colors::BLUE).toCCColor3B();
                        break;
                    }
                    default: break;
                }
            }

            GJBaseGameLayer::updateColor(
                color,
                fadeTime,
                colorID,
                blending,
                opacity,
                copyHSV,
                colorIDToCopy,
                copyOpacity,
                callerObject,
                unk1,
                unk2
            );
        }
    };

}
