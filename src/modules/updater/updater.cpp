#include "updater.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/web.hpp>
#include <matjson.hpp>
#include <optional>

using namespace geode::prelude;

namespace reverb::updater {
    namespace {
        constexpr std::string_view LATEST_RELEASE_URL = "https://api.github.com/repos/SyphoxYt/reverb/releases/latest";
        bool s_checkedThisSession = false;
        bool s_menuReady = false;
        geode::async::TaskHolder<web::WebResponse> s_checkTask;

        struct PendingUpdate {
            std::string downloadUrl;
            std::string currentVer;
            std::string latestVer;
            bool productionMigration = false;
        };
        std::optional<PendingUpdate> s_pendingUpdate;

        void tryShowPendingUpdate();

        class UpdateInstallPopup : public geode::Popup {
        protected:
            CCLabelBMFont* m_statusLabel = nullptr;
            geode::async::TaskHolder<web::WebResponse> m_downloadTask;
            std::string m_versionTag;

            void keyBackClicked() override {}
            void keyDown(cocos2d::enumKeyCodes, double) override {}

            bool init(std::string url, std::string versionTag) {
                if (!Popup::init(300.f, 140.f))
                    return false;

                m_versionTag = std::move(versionTag);
                this->setID("updater-popup"_spr);
                this->setTitle("Updating Reverb");
                if (m_closeBtn) m_closeBtn->setVisible(false);

                m_statusLabel = CCLabelBMFont::create("Downloading update... 0%", "bigFont.fnt");
                m_statusLabel->setScale(0.45f);
                m_mainLayer->addChildAtPosition(m_statusLabel, Anchor::Center, {0.f, -6.f});

                m_downloadTask.spawn(
                    web::WebRequest()
                        .userAgent("Reverb-Updater")
                        .onProgress([this](web::WebProgress const& progress) {
                            auto pct = progress.downloadProgress().value_or(0.f);
                            if (m_statusLabel) {
                                m_statusLabel->setString(fmt::format("Downloading update... {:.0f}%", pct).c_str());
                            }
                        })
                        .get(std::move(url)),
                    [this](web::WebResponse response) {
                        if (!response.ok()) {
                            this->showError(fmt::format("Download failed (HTTP {}).", response.code()));
                            return;
                        }

                        if (m_statusLabel) {
                            m_statusLabel->setString("Installing update...");
                        }

                        // Stage in Geode's update directory (applied automatically on restart)
                        // and also update the active package path if writable.
                        std::error_code ec;
                        auto updateDir = geode::dirs::getGeodeDir() / "update";
                        std::filesystem::create_directories(updateDir, ec);
                        auto updatePath = updateDir / "reverb.mod.geode";

                        auto writeRes = response.into(updatePath);
                        if (writeRes.isErr()) {
                            // Fallback directly to package path
                            auto pkgRes = response.into(Mod::get()->getPackagePath());
                            if (pkgRes.isErr()) {
                                this->showError(fmt::format("Failed to save update: {}", writeRes.unwrapErr()));
                                return;
                            }
                        } else {
                            std::filesystem::copy_file(
                                updatePath,
                                Mod::get()->getPackagePath(),
                                std::filesystem::copy_options::overwrite_existing,
                                ec
                            );
                        }

                        this->onClose(nullptr);

                        geode::createQuickPopup(
                            "Update Installed",
                            fmt::format(
                                "Reverb <cg>{}</c> has been installed!\n\n"
                                "Please <cy>restart Geometry Dash</c> to apply the update.",
                                m_versionTag
                            ),
                            "Later",
                            "Restart",
                            [](auto*, bool restart) {
                                if (restart) {
                                    geode::utils::game::restart(true);
                                }
                            }
                        );
                    }
                );

                return true;
            }

            void showError(std::string const& msg) {
                if (m_closeBtn) m_closeBtn->setVisible(true);
                if (m_statusLabel) {
                    m_statusLabel->setString(msg.c_str());
                    m_statusLabel->limitLabelWidth(260.f, 0.45f, 0.2f);
                }
            }

        public:
            static UpdateInstallPopup* create(std::string url, std::string versionTag) {
                auto ret = new UpdateInstallPopup();
                if (ret->init(std::move(url), std::move(versionTag))) {
                    ret->autorelease();
                    return ret;
                }
                delete ret;
                return nullptr;
            }
        };
    }

    void checkForUpdates() {
        if (s_checkedThisSession) return;
        s_checkedThisSession = true;

        s_checkTask.spawn(
            web::WebRequest()
                .userAgent("Reverb-Updater")
                .get(std::string(LATEST_RELEASE_URL)),
            [](web::WebResponse response) {
                if (!response.ok()) return;

                auto jsonRes = response.json();
                if (jsonRes.isErr()) return;

                auto json = std::move(jsonRes).unwrap();
                auto tagRes = json["tag_name"].asString();
                if (tagRes.isErr()) return;
                auto tag = std::move(tagRes).unwrap();

                auto remoteVerRes = VersionInfo::parse(tag);
                if (remoteVerRes.isErr()) return;
                auto remoteVer = remoteVerRes.unwrap();
                auto currentVer = Mod::get()->getVersion();
                auto remoteText = remoteVer.toVString();
                auto currentText = currentVer.toVString();
                bool const productionMigration = remoteText.starts_with("v1.") && currentText.starts_with("v6.");

                // Production v1.x intentionally restarts the public version line after
                // the v6.x development builds. Allow that one explicit transition through
                // our updater, and ignore leftover v6.x releases once production is installed.
                if (remoteVer <= currentVer && !productionMigration) return;
                if (currentText.starts_with("v1.") && remoteText.starts_with("v6.")) return;

                std::string downloadUrl;
                if (auto assetsRes = json["assets"].asArray(); assetsRes.isOk()) {
                    for (auto const& asset : assetsRes.unwrap()) {
                        auto name = asset["name"].asString().unwrapOrDefault();
                        auto url = asset["browser_download_url"].asString().unwrapOrDefault();
                        if (name == "reverb.mod.geode" && !url.empty()) {
                            downloadUrl = url;
                            break;
                        }
                        if (name.ends_with(".geode") && !url.empty() && downloadUrl.empty()) {
                            downloadUrl = url;
                        }
                    }
                }

                if (downloadUrl.empty()) return;

                s_pendingUpdate = PendingUpdate{
                    std::move(downloadUrl),
                    std::move(currentText),
                    std::move(remoteText),
                    productionMigration
                };
                geode::Loader::get()->queueInMainThread([] {
                    tryShowPendingUpdate();
                });
            }
        );
    }

    namespace {
        void tryShowPendingUpdate() {
            if (!s_pendingUpdate.has_value()) return;
            auto* scene = CCDirector::get()->getRunningScene();
            if (!scene || (!s_menuReady && !scene->getChildByType<MenuLayer>(0))) return;

            auto info = std::move(*s_pendingUpdate);
            s_pendingUpdate.reset();

            auto message = info.productionMigration
                ? fmt::format(
                    "The <cl>Reverb {} production release</c> is available.\n\n"
                    "Reverb is the rebranded continuation of RawTrampis. This replaces the earlier build <cy>{}</c>.\n\n"
                    "After installing, future updates will come from <cg>github.com/SyphoxYt/reverb</c>.\n\n"
                    "Download and install now?",
                    info.latestVer,
                    info.currentVer
                )
                : fmt::format(
                    "A new version of <cl>Reverb</c> is available!\n\n"
                    "Installed: <cy>{}</c>\n"
                    "Latest: <cg>{}</c>\n\n"
                    "Download and install now?",
                    info.currentVer,
                    info.latestVer
                );

            geode::createQuickPopup(
                "New Version Available",
                message,
                "Later",
                "Update",
                [downloadUrl = std::move(info.downloadUrl), tag = std::move(info.latestVer)](auto*, bool update) {
                    if (!update) return;
                    if (auto* popup = UpdateInstallPopup::create(downloadUrl, tag)) {
                        popup->show();
                    }
                }
            );
        }

        class $modify(UpdaterMenuLayerHook, MenuLayer) {
            void onEnterTransitionDidFinish() override {
                MenuLayer::onEnterTransitionDidFinish();
                s_menuReady = true;
                tryShowPendingUpdate();
            }
        };
    }
}
