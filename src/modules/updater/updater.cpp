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

        // Replaces the installed package, or changes nothing and says why.
        geode::Result<> installPackage(web::WebResponse& response) {
            auto* mod = Mod::get();
            auto const tempDir = geode::dirs::getTempDir();
            auto const download = tempDir / "reverb-update.geode";
            GEODE_UNWRAP(response.into(download));

            // A broken download, or one for another game or Geode version, would
            // only show up as "failed to load" after the restart.
            auto const metadata = ModMetadata::createFromGeodeFile(download);
            if (metadata.hasErrors() || metadata.getID() != mod->getID())
                return Err("the download is damaged, please try again");
            GEODE_UNWRAP(metadata.checkGameVersion());
            GEODE_UNWRAP(metadata.checkGeodeVersion());

            std::error_code ec;
            std::filesystem::rename(download, mod->getPackagePath(), ec);
            if (ec) return Err("could not replace the mod file: {}", ec.message());

            // On the next launch Geode empties our folder before it unpacks the
            // new version. Windows can't delete a DLL while the closing game
            // still has it loaded, and then Geode reports that the mod failed
            // to load. It can be moved though, so take it out of the way now.
            auto const oldBinary = tempDir / "reverb-old.dll";
            std::filesystem::remove(oldBinary, ec);
            std::filesystem::rename(mod->getBinaryPath(), oldBinary, ec);
            if (ec) log::warn("Updater: could not move the old binary: {}", ec.message());
            return Ok();
        }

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

                        if (auto res = installPackage(response); res.isErr()) {
                            this->showError(fmt::format("Update failed: {}", res.unwrapErr()));
                            return;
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
