#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/button.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/gui/components/input-float.hpp>
#include <modules/gui/components/label-settings.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <modules/labels/setting.hpp>
#include <modules/labels/variables.hpp>

#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/UILayer.hpp>
#include <modules/gui/cocos/cocos.hpp>

#include "Label.hpp"

#include <cctype>
#include <chrono>
#include <filesystem>

namespace reverb::hacks::Labels {
    static std::vector<labels::LabelSettings> s_labels;

    static std::optional<std::filesystem::path> storeLabelImage(std::filesystem::path const& source, size_t id) {
        auto extension = source.extension().string();
        std::ranges::transform(extension, extension.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        if (extension != ".png" && extension != ".jpg" && extension != ".jpeg") return std::nullopt;

        auto const directory = geode::Mod::get()->getSaveDir() / "label-images";
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
        if (ec) return std::nullopt;

        auto const nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        auto const destination = directory / fmt::format("image-{}-{}{}", id, nonce, extension);
        std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) return std::nullopt;
        return destination;
    }

    time_t getTimestamp() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch()
        ).count();
    }

    // timestamps, total clicks (reset on death)
    using ClickInfo = std::pair<std::deque<time_t>, size_t>;

    struct ClickStorage {
        ClickInfo jumpClicks;
        ClickInfo leftClicks;
        ClickInfo rightClicks;
        int jumpMaxCPS;
        int leftMaxCPS;
        int rightMaxCPS;

        void reset() {
            jumpClicks = {};
            leftClicks = {};
            rightClicks = {};
        }

        void cleanup() {
            auto const now = getTimestamp();
            auto removeOld = [now](ClickInfo& info) {
                while (!info.first.empty() && now - info.first.front() > 1000) {
                    info.first.pop_front();
                }
            };

            removeOld(jumpClicks);
            removeOld(leftClicks);
            removeOld(rightClicks);

            updateMaxCPS(PlayerButton::Jump);
            updateMaxCPS(PlayerButton::Left);
            updateMaxCPS(PlayerButton::Right);
        }

        void resetOnDeath() {
            jumpClicks.second = 0;
            leftClicks.second = 0;
            rightClicks.second = 0;
            jumpMaxCPS = 0;
            leftMaxCPS = 0;
            rightMaxCPS = 0;
            reset();
        }

        void addClick(PlayerButton const btn) {
            ClickInfo* clickInfo;
            switch (btn) {
                case PlayerButton::Jump:
                    clickInfo = &jumpClicks;
                    break;
                case PlayerButton::Left:
                    clickInfo = &leftClicks;
                    break;
                case PlayerButton::Right:
                    clickInfo = &rightClicks;
                    break;
                default: return;
            }

            clickInfo->first.push_back(getTimestamp());
            clickInfo->second++;
        }

        int getCPS(PlayerButton const btn) const {
            switch (btn) {
                case PlayerButton::Jump: return jumpClicks.first.size();
                case PlayerButton::Left: return leftClicks.first.size();
                case PlayerButton::Right: return rightClicks.first.size();
                default: return 0;
            }
        }

        int getMaxCPS(PlayerButton const btn) const {
            switch (btn) {
                case PlayerButton::Jump: return jumpMaxCPS;
                case PlayerButton::Left: return leftMaxCPS;
                case PlayerButton::Right: return rightMaxCPS;
                default: return 0;
            }
        }

        void updateMaxCPS(PlayerButton const btn) {
            auto cps = getCPS(btn);
            switch (btn) {
                case PlayerButton::Jump:
                    jumpMaxCPS = std::max(cps, jumpMaxCPS);
                    break;
                case PlayerButton::Left:
                    leftMaxCPS = std::max(cps, leftMaxCPS);
                    break;
                case PlayerButton::Right:
                    rightMaxCPS = std::max(cps, rightMaxCPS);
                    break;
                default: break;
            }
        }

        int getClicks(PlayerButton const btn) const {
            switch (btn) {
                case PlayerButton::Jump: return jumpClicks.second;
                case PlayerButton::Left: return leftClicks.second;
                case PlayerButton::Right: return rightClicks.second;
                default: return 0;
            }
        }
    };

    static ClickStorage s_clicksP1;
    static ClickStorage s_clicksP2;

    class $modify(LabelsPOHook, PlayerObject) {
        bool pushButton(PlayerButton btn) {
            bool result = PlayerObject::pushButton(btn);

            auto const* gjbgl = utils::get<GJBaseGameLayer>();
            if (!gjbgl) return result;

            bool const isP1 = this == gjbgl->m_player1;
            bool const isP2 = this == gjbgl->m_player2;

            if (isP1)
                s_clicksP1.addClick(btn);
            else if (isP2)
                s_clicksP2.addClick(btn);

            return result;
        }
    };

    class $modify(LabelsPLHook, PlayLayer) {
        bool init(GJGameLevel* level, bool unk1, bool unk2) {
            if (!PlayLayer::init(level, unk1, unk2)) return false;

            // removes the testmode label (thank you mat for this :D)
            if (this->getChildrenCount()) {
                geode::cocos::CCArrayExt<cocos2d::CCNode*> children = this->getChildren();
                for (auto* child : children) {
                    using namespace std::literals::string_view_literals;
                    if (auto* label = geode::cast::typeinfo_cast<cocos2d::CCLabelBMFont*>(child); label && label->getString() == "Testmode"sv) {
                        label->setVisible(false);
                        break;
                    }
                }
            }

            return true;
        }

        void resetLevel() {
            PlayLayer::resetLevel();
            s_clicksP1.resetOnDeath();
            s_clicksP2.resetOnDeath();
        }
    };

    // A plain FPS counter uses nothing but the frame rate, which is kept up to
    // date on its own. Collecting every other variable for it is wasted work.
    static bool needsOnlyFrameRate() {
        static constexpr std::array<std::string_view, 6> allowed = {"fps", "realFps", "round", "floor", "ceil", "int"};
        for (auto const& setting : s_labels) {
            if (setting.hasEvents()) return false;
            if (!setting.visible || setting.imageLabel) continue;
            std::string_view const text = setting.text;
            int depth = 0;
            for (size_t i = 0; i < text.size();) {
                auto const ch = static_cast<unsigned char>(text[i]);
                if (ch == '{') ++depth;
                if (ch == '}') --depth;
                if (depth <= 0 || !(std::isalpha(ch) || ch == '_')) {
                    ++i;
                    continue;
                }
                auto const start = i;
                while (i < text.size() && (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_')) ++i;
                if (std::ranges::find(allowed, text.substr(start, i - start)) == allowed.end()) return false;
            }
        }
        return true;
    }

    class $modify(LabelsUILHook, UILayer) {
        struct Fields {
            cocos2d::CCNode* m_mainContainer;
            std::array<LabelsContainer*, 9> m_containers;
            std::vector<std::pair<SmartLabel*, size_t>> m_absoluteLabels;
            bool m_isEditor = false;
            bool m_lastActualVisibility = true;
            cocos2d::CCSize m_lastWinSize{};
            size_t m_textLabelCount = 0;
        };

        static void positionAbsoluteLabel(SmartLabel* label, labels::LabelSettings const& setting, cocos2d::CCSize const& winSize) {
            auto const offset = setting.offset;
            switch (setting.alignment) {
                case LabelsContainer::Alignment::TopLeft:
                    label->setPosition(offset.x, winSize.height - offset.y);
                    label->setAnchorPoint({0, 1});
                    break;
                case LabelsContainer::Alignment::TopCenter:
                    label->setPosition(winSize.width / 2 + offset.x, winSize.height - offset.y);
                    label->setAnchorPoint({0.5, 1});
                    break;
                case LabelsContainer::Alignment::TopRight:
                    label->setPosition(winSize.width - offset.x, winSize.height - offset.y);
                    label->setAnchorPoint({1, 1});
                    break;
                case LabelsContainer::Alignment::CenterLeft:
                    label->setPosition(offset.x, winSize.height / 2 - offset.y);
                    label->setAnchorPoint({0, 0.5});
                    break;
                case LabelsContainer::Alignment::Center:
                    label->setPosition(winSize.width / 2 + offset.x, winSize.height / 2 - offset.y);
                    label->setAnchorPoint({0.5, 0.5});
                    break;
                case LabelsContainer::Alignment::CenterRight:
                    label->setPosition(winSize.width - offset.x, winSize.height / 2 - offset.y);
                    label->setAnchorPoint({1, 0.5});
                    break;
                case LabelsContainer::Alignment::BottomLeft:
                    label->setPosition(offset.x, offset.y);
                    label->setAnchorPoint({0, 0});
                    break;
                case LabelsContainer::Alignment::BottomCenter:
                    label->setPosition(winSize.width / 2 + offset.x, offset.y);
                    label->setAnchorPoint({0.5, 0});
                    break;
                case LabelsContainer::Alignment::BottomRight:
                    label->setPosition(winSize.width - offset.x, offset.y);
                    label->setAnchorPoint({1, 0});
                    break;
            }
        }

        void createLabels() {
            auto* fields = m_fields.self();

            // Create the containers
            auto alignment = LabelsContainer::Alignment::TopLeft;
            for (auto& container : fields->m_containers) {
                container = LabelsContainer::create(alignment);
                container->setID(fmt::format("label-container-{}", static_cast<int>(alignment)));
                fields->m_mainContainer->addChild(container);
                alignment = static_cast<LabelsContainer::Alignment>(static_cast<int>(alignment) + 1);
            }

            // Add the cheat indicator
            {
                auto* cheatIndicator = SmartLabel::create(".", "bigFont.fnt");
                if (!cheatIndicator) {
                    geode::log::error("Failed to create cheat indicator label");
                    return;
                }
                cheatIndicator->setHeightMultiplier(0.26f);
                cheatIndicator->setID("cheat-indicator"_spr);
                auto* container = fields->m_containers[config::get<int>("labels.cheat-indicator.alignment", 0)];
                container->addLabel(cheatIndicator);
                container->setIndicator(cheatIndicator);
            }

            // Add the labels
            fields->m_textLabelCount = 0;
            {
                size_t i = 0;
                auto winSize = utils::get<cocos2d::CCDirector>()->getWinSize();
                for (auto& setting : s_labels) {
                    if (!setting.visible && !setting.hasEvents()) continue; // Skip invisible labels

                    auto label = SmartLabel::create(setting.text, setting.font);
                    label->setID(fmt::format("label-{}", i++));
                    label->setScale(setting.scale);
                    label->setColor(setting.color.toCCColor3B());
                    label->setOpacity(setting.color.getAlphaByte());
                    label->setVisible(setting.visible);
                    label->setAlignment(setting.fontAlignment);
                    label->setSettings(&setting);
                    // Event conditions are scripts too, so they also need variables.
                    if (!setting.imageLabel || setting.hasEvents()) ++fields->m_textLabelCount;
                    if (setting.imageLabel && !setting.imagePath.empty() &&
                        !label->setImage(setting.imagePath, setting.imageCornerRadius)) {
                        geode::log::warn("Could not load custom label image: {}", setting.imagePath);
                    }

                    if (setting.absolutePosition) {
                        positionAbsoluteLabel(label, setting, winSize);
                        fields->m_absoluteLabels.emplace_back(label, setting.id);
                        fields->m_mainContainer->addChild(label);
                    } else {
                        fields->m_containers[static_cast<int>(setting.alignment)]->addLabel(label);
                    }
                }
            }
        }

        void realignContainers(bool recreate = false) {
            auto fields = m_fields.self();
            if (recreate) {
                fields->m_mainContainer->removeAllChildren();
                fields->m_absoluteLabels.clear();
                createLabels();
            }

            updateLabels(0.f);
            for (auto* container : m_fields->m_containers) {
                container->updateLayout(false);
            }
        }

        void updateLabels(float) {
            auto visible = config::get<"labels.visible", bool>(true);
            auto showInEditor = config::get<"labels.show-in-editor", bool>();

            auto fields = m_fields.self();
            bool actualVisibility = visible && (showInEditor || !fields->m_isEditor);

            if (!actualVisibility) {
                if (fields->m_lastActualVisibility) {
                    fields->m_lastActualVisibility = false;
                    for (auto& container : fields->m_containers) {
                        container->setVisible(false);
                    }
                    for (auto const& [label, _] : fields->m_absoluteLabels) {
                        label->setVisible(false);
                    }
                }
                return;
            }
            fields->m_lastActualVisibility = true;

            auto const winSize = utils::get<cocos2d::CCDirector>()->getWinSize();
            if (std::abs(winSize.width - fields->m_lastWinSize.width) > 0.5f ||
                std::abs(winSize.height - fields->m_lastWinSize.height) > 0.5f) {
                fields->m_lastWinSize = winSize;
                for (auto* container : fields->m_containers) {
                    if (container) container->updatePosition();
                }
                for (auto const& [label, id] : fields->m_absoluteLabels) {
                    auto it = std::ranges::find_if(s_labels, [id](labels::LabelSettings const& s) {
                        return s.id == id;
                    });
                    if (it != s_labels.end()) {
                        positionAbsoluteLabel(label, *it, winSize);
                    }
                }
            }

            static auto s_lastLabelRefresh = std::chrono::steady_clock::time_point{};
            auto const now = std::chrono::steady_clock::now();
            if (now - s_lastLabelRefresh < std::chrono::milliseconds(16)) return;
            s_lastLabelRefresh = now;

            // The cheat indicator needs no variables. Skip the whole refresh
            // when it is the only thing on screen.
            if (fields->m_textLabelCount > 0) {
                // Other mods and Discord Rich Presence can read the variables
                // too, so they still get refreshed now and then.
                static auto s_lastRefetch = std::chrono::steady_clock::time_point{};
                if (!needsOnlyFrameRate() || now - s_lastRefetch >= std::chrono::milliseconds(250)) {
                    s_lastRefetch = now;
                    labels::VariableManager::get().refetch();
                }
            }

            for (auto& container : fields->m_containers) {
                container->setVisible(true);
                container->update();
            }
            for (auto const& [label, _] : fields->m_absoluteLabels) {
                label->setVisible(true);
                label->update();
            }
        }

        bool init(GJBaseGameLayer* bgl) {
            if (!UILayer::init(bgl)) return false;

            auto fields = m_fields.self();
            fields->m_isEditor = geode::cast::typeinfo_cast<LevelEditorLayer*>(bgl) != nullptr;
            fields->m_mainContainer = cocos2d::CCNode::create();
            fields->m_mainContainer->setID("label-containers"_spr);

            createLabels();

            // Update layouts for containers
            geode::queueInMainThread([this] {
                updateLabels(0.f);
                for (auto& container : m_fields->m_containers) {
                    container->updateLayout(false);
                }
            });

            this->addChild(fields->m_mainContainer, 1000);
            this->schedule(schedule_selector(LabelsUILHook::updateLabels));

            return true;
        }
    };

    class $hack(Labels) {
        static void updateLabels(bool recreate = false) {
            auto* layer = utils::get<UILayer>();
            if (!layer) return;

            auto* labelsLayer = reinterpret_cast<LabelsUILHook*>(layer);
            labelsLayer->realignContainers(recreate);
        }

        static void refreshCocosUI() {
            if (auto cocos = reverb::ui::cocos::CocosRenderer::get()) {
                cocos->refreshPage();
            }
        }

        static std::vector<labels::LabelSettings> const DEFAULT_LABELS;

        void init() override {
            s_labelsInstance = this;
            auto tab = reverb::ui::MenuTab::find("tab.labels");
            config::setIfEmpty("labels.visible", true);
            config::setIfEmpty("labels.cheat-indicator.endscreen", true);
            constexpr std::string_view indicatorScaleKey = "labels.cheat-indicator.scale";
            constexpr std::string_view indicatorScaleMigrationKey = "labels.cheat-indicator.default-scale-v618-fix1";
            if (!config::get<bool>(indicatorScaleMigrationKey, false)) {
                auto savedScale = config::get<double>(indicatorScaleKey, 1.0);
                // 0.5 was the old default. Move that legacy default to 1.0
                // while leaving any other custom scale untouched.
                if (!config::has(indicatorScaleKey) || savedScale == 0.5f)
                    config::set(indicatorScaleKey, 1.0f);
                config::set(indicatorScaleMigrationKey, true);
                config::save();
            }
            config::setIfEmpty("labels.cheat-indicator.opacity", 0.35f);
            config::setIfEmpty("labels.cheat-indicator.ruleset", 0);

            s_labels = config::get<std::vector<labels::LabelSettings>>("labels", DEFAULT_LABELS);

            tab->addToggle("labels.visible")
               ->callback([](bool) { updateLabels(); })
               ->setDescription()
               ->handleKeybinds();
            tab->addToggle("labels.show-in-editor")
               ->callback([](bool) { updateLabels(); })
               ->setDescription()
               ->handleKeybinds();
            tab->addToggle("labels.cheat-indicator.visible")
               ->callback([](bool) { updateLabels(); })
               ->setDescription()
               ->handleKeybinds()
               ->addOptions([](auto options) {
                   options->addToggle("labels.cheat-indicator.endscreen")
                          ->setDescription()
                          ->callback([](bool) { updateLabels(); });
                   options->addToggle("labels.cheat-indicator.only-cheating")
                          ->setDescription()
                          ->callback([](bool) { updateLabels(); });
                   options->addCombo("labels.cheat-indicator.ruleset", {
                              i18n::get_("labels.cheat-indicator.ruleset.all"),
                              i18n::get_("labels.cheat-indicator.ruleset.pointercrate")
                          }, 0)->setDescription()
                          ->callback([](int) { updateLabels(); });
                   options->addInputFloat("labels.cheat-indicator.scale", 0.1f, 2.f, "%.1f")
                          ->setDescription()
                          ->callback([](float) { updateLabels(); });
                   options->addInputFloat("labels.cheat-indicator.opacity", 0.f, 1.f, "%.2f")
                          ->setDescription()
                          ->callback([](float) { updateLabels(); });
                   options->addCombo("labels.cheat-indicator.alignment", {
                              i18n::get_("labels.alignment.top-left"),
                              i18n::get_("labels.alignment.top-center"),
                              i18n::get_("labels.alignment.top-right"),
                              i18n::get_("labels.alignment.center-left"),
                              i18n::get_("labels.alignment.center"),
                              i18n::get_("labels.alignment.center-right"),
                              i18n::get_("labels.alignment.bottom-left"),
                              i18n::get_("labels.alignment.bottom-center"),
                              i18n::get_("labels.alignment.bottom-right"),
                          }, 2
                      )->callback([](int) { updateLabels(true); })
                      ->setDescription();
               });
            tab->addButton("labels.import")->callback([this] {
                geode::utils::file::FilePickOptions::Filter filter;
                filter.description = "Reverb Label (*.ecl)";
                filter.files.insert("*.ecl");

                geode::async::spawn(
                    geode::utils::file::pick(
                        geode::utils::file::PickMode::OpenFile,
                        {geode::Mod::get()->getSaveDir(), {std::move(filter)}}
                    ),
                    [this](geode::utils::file::PickResult res) {
                        if (!res) return;
                        auto pathOpt = std::move(res).unwrapOr(std::nullopt);
                        if (!pathOpt.has_value()) return;

                        auto path = std::move(pathOpt).value();
                        std::error_code ec;
                        if (!std::filesystem::exists(path, ec)) return;

                        reverb::ui::Engine::queueAfterDrawing([this, path = std::move(path)] {
                            auto res = geode::utils::file::readFromJson<labels::LabelSettings>(path);
                            if (!res) {
                                return Popup::create(
                                    i18n::get_("labels.import-failed"),
                                    i18n::get_("labels.import-failed.msg")
                                );
                            }

                            s_labels.emplace_back(std::move(res).unwrap());
                            config::set("labels", s_labels);
                            updateLabels(true);
                            createLabelComponent();
                        });
                    }
                );
            });
            tab->addButton("labels.add-new")->callback([this] {
                reverb::ui::Engine::queueAfterDrawing([this] {
                    labels::LabelSettings newSetting;
                    if (!s_labels.empty()) {
                        // Copy some settings from existing labels
                        auto& last = s_labels.back();
                        newSetting.color = last.color;
                        newSetting.font = last.font;
                        newSetting.scale = last.scale;
                        newSetting.alignment = last.alignment;
                    }
                    newSetting.name = fmt::format("New label {}", newSetting.id);
                    s_labels.push_back(newSetting);
                    config::set("labels", s_labels);
                    updateLabels(true);
                    createLabelComponent();
                });
            });
            tab->addButton("labels.add-image")->callback([this] {
                geode::utils::file::FilePickOptions::Filter filter;
                filter.description = "Image files (*.png, *.jpg, *.jpeg)";
                filter.files = {"*.png", "*.jpg", "*.jpeg"};
                geode::async::spawn(
                    geode::utils::file::pick(
                        geode::utils::file::PickMode::OpenFile,
                        {geode::Mod::get()->getSaveDir(), {std::move(filter)}}
                    ),
                    [this](geode::utils::file::PickResult result) {
                        if (!result) return;
                        auto source = std::move(result).unwrapOr(std::nullopt);
                        if (!source) return;
                        reverb::ui::Engine::queueAfterDrawing([this, source = *source] {
                            labels::LabelSettings image;
                            image.imageLabel = true;
                            image.name = source.stem().string();
                            auto saved = storeLabelImage(source, image.id);
                            if (!saved) {
                                Popup::create("Image Import Failed", "Choose a PNG or JPEG image and make sure Reverb can write to its data folder.");
                                return;
                            }
                            image.imagePath = saved->string();
                            image.text.clear();
                            image.scale = 1.f;
                            image.color = reverb::ui::Color{1.f, 1.f, 1.f, 1.f};
                            s_labels.push_back(std::move(image));
                            config::set("labels", s_labels);
                            updateLabels(true);
                            createLabelComponent();
                        });
                    }
                );
            });
            std::vector<std::string> presets;
            presets.reserve(DEFAULT_LABELS.size());
            for (auto const& preset : DEFAULT_LABELS) {
                presets.push_back(preset.name);
            }
            tab->addCombo("labels.presets", presets, 0)
               ->callback([this](int value) {
                   if (value < 0 || value >= DEFAULT_LABELS.size()) return;
                   reverb::ui::Engine::queueAfterDrawing([this, value] {
                       auto preset = DEFAULT_LABELS[value];
                       preset.id = labels::LabelSettings::instanceCount++;
                       preset.visible = true;
                       s_labels.push_back(std::move(preset));
                       config::set("labels", s_labels);
                       updateLabels(true);
                       createLabelComponent();
                   });
               });
            createLabelComponent();
        }

        void update() override {
            auto& manager = labels::VariableManager::get();

            // call this once per frame
            if (!config::get<"labels.visible", bool>(false)) return;
            manager.updateFPS();

            // player 1
            {
                s_clicksP1.cleanup();
                auto const jumpTotal = s_clicksP1.getClicks(PlayerButton::Jump);
                auto const leftTotal = s_clicksP1.getClicks(PlayerButton::Left);
                auto const rightTotal = s_clicksP1.getClicks(PlayerButton::Right);
                auto const jumpCPS = s_clicksP1.getCPS(PlayerButton::Jump);
                auto const leftCPS = s_clicksP1.getCPS(PlayerButton::Left);
                auto const rightCPS = s_clicksP1.getCPS(PlayerButton::Right);
                auto const maxJumpCPS = s_clicksP1.getMaxCPS(PlayerButton::Jump);
                auto const maxLeftCPS = s_clicksP1.getMaxCPS(PlayerButton::Left);
                auto const maxRightCPS = s_clicksP1.getMaxCPS(PlayerButton::Right);
                manager.setVariable("cps1", jumpCPS);
                manager.setVariable("cps2", leftCPS);
                manager.setVariable("cps3", rightCPS);
                manager.setVariable("clicks1", jumpTotal);
                manager.setVariable("clicks2", leftTotal);
                manager.setVariable("clicks3", rightTotal);
                manager.setVariable("maxCps1", maxJumpCPS);
                manager.setVariable("maxCps2", maxLeftCPS);
                manager.setVariable("maxCps3", maxRightCPS);
                manager.setVariable("cps", jumpCPS + leftCPS + rightCPS);
                manager.setVariable("clicks", jumpTotal + leftTotal + rightTotal);
                manager.setVariable("maxCps", maxJumpCPS + maxLeftCPS + maxRightCPS);
            }

            // player 2
            {
                s_clicksP2.cleanup();
                auto const jumpTotal = s_clicksP2.getClicks(PlayerButton::Jump);
                auto const leftTotal = s_clicksP2.getClicks(PlayerButton::Left);
                auto const rightTotal = s_clicksP2.getClicks(PlayerButton::Right);
                auto const jumpCPS = s_clicksP2.getCPS(PlayerButton::Jump);
                auto const leftCPS = s_clicksP2.getCPS(PlayerButton::Left);
                auto const rightCPS = s_clicksP2.getCPS(PlayerButton::Right);
                auto const maxJumpCPS = s_clicksP2.getMaxCPS(PlayerButton::Jump);
                auto const maxLeftCPS = s_clicksP2.getMaxCPS(PlayerButton::Left);
                auto const maxRightCPS = s_clicksP2.getMaxCPS(PlayerButton::Right);
                manager.setVariable("cps1P2", jumpCPS);
                manager.setVariable("cps2P2", leftCPS);
                manager.setVariable("cps3P2", rightCPS);
                manager.setVariable("clicks1P2", jumpTotal);
                manager.setVariable("clicks2P2", leftTotal);
                manager.setVariable("clicks3P2", rightTotal);
                manager.setVariable("maxCps1P2", maxJumpCPS);
                manager.setVariable("maxCps2P2", maxLeftCPS);
                manager.setVariable("maxCps3P2", maxRightCPS);
                manager.setVariable("cpsP2", jumpCPS + leftCPS + rightCPS);
                manager.setVariable("clicksP2", jumpTotal + leftTotal + rightTotal);
                manager.setVariable("maxCpsP2", maxJumpCPS + maxLeftCPS + maxRightCPS);
            }
        }

        [[nodiscard]] char const* getId() const override { return "Labels"; }

        void createLabelComponent() {
            auto tab = reverb::ui::MenuTab::find("tab.labels");
            for (auto toggle : m_labelToggles) {
                tab->removeComponent(toggle);
            }

            m_labelToggles.clear();
            for (auto& setting : s_labels) {
                auto toggle = tab->addLabelSetting(&setting);
                toggle->deleteCallback([this, &setting] {
                          Popup::create(
                              i18n::get_("labels.delete-prompt"),
                              i18n::get_("labels.delete-prompt.msg"),
                              i18n::get_("common.yes"),
                              i18n::get_("common.no"),
                              [this, &setting](bool yes) {
                                  if (!yes) return;
                                  reverb::ui::Engine::queueAfterDrawing(
                                      [&] {
                                          auto it = std::ranges::find_if(
                                              s_labels, [&setting](labels::LabelSettings const& s) {
                                                  return s.id == setting.id;
                                              }
                                          );

                                          if (it == s_labels.end()) return;

                                          s_labels.erase(it);
                                          config::set("labels", s_labels);
                                          updateLabels(true);
                                          createLabelComponent();
                                      }
                                  );
                              }
                          );
                      })
                      ->editCallback([] {
                          config::set("labels", s_labels);
                          updateLabels(true);
                      })
                      ->exportCallback([&setting] {
                          setting.promptSave();
                      })
                      ->moveCallback([this, &setting](bool up) {
                          auto it = std::ranges::find_if(
                              s_labels, [&setting](labels::LabelSettings const& s) {
                                  return s.id == setting.id;
                              }
                          );

                          if (it == s_labels.end())
                              return; // should never happen but just in case
                          if ((up && it == s_labels.begin()) || (!up && it == s_labels.end() - 1))
                              return; // index out of bounds

                          // swap the elements
                          auto index = std::distance(s_labels.begin(), it);
                          auto newIndex = up ? index - 1 : index + 1;
                          std::iter_swap(it, s_labels.begin() + newIndex);

                          // update the config
                          config::set("labels", s_labels);
                          updateLabels(true);

                          // refresh ui
                          reverb::ui::Engine::queueAfterDrawing([this] {
                              createLabelComponent();
                          });
                      })
                      ->handleKeybinds();

                m_labelToggles.push_back(toggle);
            }

            refreshCocosUI();
        }

        std::vector<reverb::ui::LabelSettingsComponent*> m_labelToggles;
        static inline Labels* s_labelsInstance = nullptr;
    };

    // Called after a settings import replaced the "labels" config value. The
    // menu rows and the in-level labels keep pointers into s_labels, so both
    // are rebuilt right after the list is swapped.
    void reloadLabelsFromConfig() {
        s_labels = config::get<std::vector<labels::LabelSettings>>("labels", Labels::DEFAULT_LABELS);
        if (Labels::s_labelsInstance) Labels::s_labelsInstance->createLabelComponent();
        Labels::updateLabels(true);
    }

    std::vector<labels::LabelSettings> const Labels::DEFAULT_LABELS = {
        {"FPS", "FPS: {round(fps)}", false},
        {"Testmode", "{isPracticeMode ? emojis.practice + 'Practice' : isTestMode ?? emojis.startPos + 'Testmode'}", false},
        {"Run From", "{!isPlatformer && (isPracticeMode || isTestMode) ?? 'From: ' + floor(runStart) + '%'}", false},
        {"Attempt", "Attempt {attempt}", false},
        {"Percentage", "{isPlatformer ? time : progress + '%'}", false},
        {"Level Time", "{time}", false},
        {"Session Time", "{sessionTime}", false},
        {"Jumps", "Jumps: {jumps}", false},
        {"Replay State", "Replay: {replayState} ({replayInputCount})", false},
        {"Best Run", "Best run: {runFrom}-{bestRun}%", false},
        {"Clock", "{clock}", false},
        {
            "CPS", "{cps}/{clicks}/{maxCps} CPS", false,
            false, 0.35f, reverb::ui::Color(1.f, 1.f, 1.f, 0.3f),
            "bigFont.fnt", LabelsContainer::Alignment::TopLeft,
            BMFontAlignment::Left, {0, 0}, {{
                true, labels::LabelEvent::Type::OnButtonHold,
                "", std::nullopt, std::nullopt,
                reverb::ui::Color(0, 1, 0), 0.6f, std::nullopt,
                0.f, 0.f, 0.1f
            }}
        },
        {
            "Noclip Accuracy", "{ noclip ?? $'Accuracy: {noclipAccuracy}%'}", false,
            false, 0.35f, reverb::ui::Color(1.f, 1.f, 1.f, 0.3f),
            "bigFont.fnt", LabelsContainer::Alignment::TopLeft,
            BMFontAlignment::Left, {0, 0}, {{
                true, labels::LabelEvent::Type::OnNoclipDeath,
                "", std::nullopt, std::nullopt,
                reverb::ui::Color(1, 0, 0), 0.6f, std::nullopt,
                0.f, 0.f, 0.1f
            }}
        },
        {
            "Noclip Deaths", "{ noclip ?? 'Deaths: ' + noclipDeaths}", false,
            false, 0.35f, reverb::ui::Color(1.f, 1.f, 1.f, 0.3f),
            "bigFont.fnt", LabelsContainer::Alignment::TopLeft,
            BMFontAlignment::Left, {0, 0}, {{
                true, labels::LabelEvent::Type::OnNoclipDeath,
                "", std::nullopt, std::nullopt,
                reverb::ui::Color(1, 0, 0), 0.6f, std::nullopt,
                0.f, 0.f, 0.1f
            }}
        },
    };



    void disablePointercrateVelocityLabels() {
        bool changed = false;
        for (auto& setting : s_labels) {
            std::string searchable = setting.name + " " + setting.text;
            std::ranges::transform(searchable, searchable.begin(), [](unsigned char ch) {
                return static_cast<char>(std::tolower(ch));
            });
            if (searchable.find("velocity") == std::string::npos) continue;
            if (setting.visible) {
                setting.visible = false;
                changed = true;
            }
        }

        if (!changed) return;
        config::set("labels", s_labels);
        Labels::updateLabels(true);
        Labels::refreshCocosUI();
    }

    REGISTER_HACK(Labels)
}
