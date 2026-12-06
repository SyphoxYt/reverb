#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <algorithm>

namespace reverb::hacks::Creator {
    class $hack(EditorExtension) {
        void init() override {
            reverb::ui::MenuTab::find("tab.creator")
                ->addToggle("creator.editorextension")
                ->handleKeybinds()
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Editor Extension"; }
    };

    REGISTER_HACK(EditorExtension)

    class $hack(NoPlaytestZoom) {
        void init() override {
            config::setIfEmpty("creator.noplaytestzoom", false);
            reverb::ui::MenuTab::find("tab.creator")->addToggle("creator.noplaytestzoom")
                ->handleKeybinds()->setDescription();
        }
        [[nodiscard]] const char* getId() const override { return "No Playtest Zoom"; }
    };

    class $hack(NoDeathX) {
        void init() override {
            config::setIfEmpty("creator.nodeathx", false);
            reverb::ui::MenuTab::find("tab.creator")->addToggle("creator.nodeathx")
                ->handleKeybinds()->setDescription();
        }
        [[nodiscard]] const char* getId() const override { return "No Death X"; }
    };
    REGISTER_HACK(NoPlaytestZoom)
    REGISTER_HACK(NoDeathX)

    class $modify(EditorExtensionUIHook, EditorUI) {
        ENABLE_SAFE_HOOKS_ALL()

        void zoomIn(cocos2d::CCObject* sender) {
            if (config::get<bool>("creator.noplaytestzoom", false) && m_editorLayer &&
                m_editorLayer->m_playbackMode != PlaybackMode::Not) return;
            if (!config::get<bool>("creator.editorextension", false)) {
                EditorUI::zoomIn(sender);
                return;
            }
            if (!m_editorLayer || !m_editorLayer->m_objectLayer) {
                EditorUI::zoomIn(sender);
                return;
            }
            float next = std::clamp(m_editorLayer->m_objectLayer->getScale() * 1.15f, 0.02f, 10.0f);
            this->updateZoom(next);
        }

        void zoomOut(cocos2d::CCObject* sender) {
            if (config::get<bool>("creator.noplaytestzoom", false) && m_editorLayer &&
                m_editorLayer->m_playbackMode != PlaybackMode::Not) return;
            if (!config::get<bool>("creator.editorextension", false)) {
                EditorUI::zoomOut(sender);
                return;
            }
            if (!m_editorLayer || !m_editorLayer->m_objectLayer) {
                EditorUI::zoomOut(sender);
                return;
            }
            float next = std::clamp(m_editorLayer->m_objectLayer->getScale() / 1.15f, 0.02f, 10.0f);
            this->updateZoom(next);
        }

        void constrainGameLayerPosition(float width, float height) {
            if (!config::get<bool>("creator.editorextension", false)) {
                EditorUI::constrainGameLayerPosition(width, height);
                return;
            }
            if (config::get<bool>("creator.freescroll", false) || !m_editorLayer ||
                !m_editorLayer->m_objectLayer || !m_editorLayer->m_levelSettings) return;

            // Keep Geometry Dash's normal vertical bounds, but extend the
            // horizontal edit region by the same 128x factor used by the
            // classic Editor Extension behavior.
            auto* objectLayer = m_editorLayer->m_objectLayer;
            auto* director = cocos2d::CCDirector::get();
            auto const pos = objectLayer->getPosition();
            auto const maxBlocksHeight = m_editorLayer->m_levelSettings->m_dynamicLevelHeight ? 1000.f : 80.f;
            auto const worldBottomLeft = objectLayer->convertToWorldSpace({width * 30.f - 30.f, height * 30.f + 90.f});
            auto const worldTopRight = objectLayer->convertToWorldSpace({240030.f * 128.f, maxBlocksHeight * 30.f + 120.f});
            auto const x = std::clamp(pos.x, director->getScreenLeft() - worldBottomLeft.x,
                director->getScreenRight() - worldTopRight.x);
            auto const y = std::clamp(pos.y, director->getScreenBottom() - worldBottomLeft.y,
                director->getScreenTop() - worldTopRight.y);
            objectLayer->setPosition({x, y});
        }
    };

    class $modify(NoDeathXLayerHook, LevelEditorLayer) {
        ENABLE_SAFE_HOOKS_ALL()
        struct Fields { bool originalVisible = true; bool hiddenByFeature = false; };

        void update(float dt) {
            LevelEditorLayer::update(dt);
            if (!m_playtestDeathSprite) return;
            auto fields = m_fields.self();
            auto enabled = config::get<bool>("creator.nodeathx", false);
            if (enabled && !fields->hiddenByFeature) {
                fields->originalVisible = m_playtestDeathSprite->isVisible();
                fields->hiddenByFeature = true;
            } else if (!enabled && fields->hiddenByFeature) {
                fields->hiddenByFeature = false;
                m_playtestDeathSprite->setVisible(fields->originalVisible);
            }
            if (enabled) m_playtestDeathSprite->setVisible(false);
        }
    };
}
