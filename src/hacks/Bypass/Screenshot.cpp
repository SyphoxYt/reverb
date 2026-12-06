#include <modules/config/config.hpp>
#include <modules/gui/components/button.hpp>
#include <modules/gui/components/combo.hpp>
#include <modules/gui/gui.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/Geode.hpp>
#include <Geode/cocos/CCDirector.h>
#include <Geode/cocos/misc_nodes/CCRenderTexture.h>
#include <fmt/format.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif

namespace reverb::hacks::Bypass {
    namespace {
        bool copyImageToClipboard(cocos2d::CCImage* image) {
#ifdef GEODE_IS_WINDOWS
            if (!image || !image->getData()) return false;

            auto const width = static_cast<LONG>(image->getWidth());
            auto const height = static_cast<LONG>(image->getHeight());
            if (width <= 0 || height <= 0) return false;

            auto const rowBytes = static_cast<size_t>(width) * 4;
            auto const imageBytes = rowBytes * static_cast<size_t>(height);
            auto const totalBytes = sizeof(BITMAPINFOHEADER) + imageBytes;
            auto memory = GlobalAlloc(GMEM_MOVEABLE, totalBytes);
            if (!memory) return false;

            auto* bytes = static_cast<unsigned char*>(GlobalLock(memory));
            if (!bytes) {
                GlobalFree(memory);
                return false;
            }

            BITMAPINFOHEADER header{};
            header.biSize = sizeof(BITMAPINFOHEADER);
            header.biWidth = width;
            header.biHeight = -height; // Top-down rows match the captured RGBA buffer.
            header.biPlanes = 1;
            header.biBitCount = 32;
            header.biCompression = BI_RGB;
            std::memcpy(bytes, &header, sizeof(header));

            auto const* source = image->getData();
            auto* destination = bytes + sizeof(header);
            auto const pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
            for (size_t i = 0; i < pixels; ++i) {
                auto const src = i * 4;
                auto const dst = i * 4;
                destination[dst + 0] = source[src + 2]; // B
                destination[dst + 1] = source[src + 1]; // G
                destination[dst + 2] = source[src + 0]; // R
                destination[dst + 3] = 0xff;
            }
            GlobalUnlock(memory);

            if (!OpenClipboard(nullptr)) {
                GlobalFree(memory);
                return false;
            }
            EmptyClipboard();
            auto const transferred = SetClipboardData(CF_DIB, memory) != nullptr;
            CloseClipboard();
            if (!transferred) GlobalFree(memory);
            return transferred;
#else
            (void)image;
            return false;
#endif
        }

        void captureScreenshot() {
            auto* director = cocos2d::CCDirector::get();
            auto* scene = director ? director->getRunningScene() : nullptr;
            if (!director || !scene) {
                geode::Notification::create("Screenshot is unavailable right now", geode::NotificationIcon::Warning)->show();
                return;
            }

            auto const pixelSize = director->getWinSizeInPixels();
            auto const width = std::max(1, static_cast<int>(pixelSize.width));
            auto const height = std::max(1, static_cast<int>(pixelSize.height));
            auto* target = cocos2d::CCRenderTexture::create(
                width, height, cocos2d::kCCTexture2DPixelFormat_RGBA8888);
            if (!target) {
                geode::Notification::create("Could not create screenshot buffer", geode::NotificationIcon::Error)->show();
                return;
            }

            target->beginWithClear(0.f, 0.f, 0.f, 1.f);
            scene->visit();
            target->end();

            std::unique_ptr<cocos2d::CCImage> image(target->newCCImage(true));
            if (!image) {
                geode::Notification::create("Could not read screenshot pixels", geode::NotificationIcon::Error)->show();
                return;
            }

            auto const outputDirectory = geode::Mod::get()->getSaveDir() / "screenshots";
            std::error_code ec;
            std::filesystem::create_directories(outputDirectory, ec);
            if (ec) {
                geode::Notification::create("Could not create the Reverb screenshots folder", geode::NotificationIcon::Error)->show();
                return;
            }

            auto const milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            auto const output = outputDirectory / fmt::format("reverb-screenshot-{}.png", milliseconds);
            auto const outputString = output.string();
            if (!image->saveToFile(outputString.c_str())) {
                geode::Notification::create("Could not save screenshot", geode::NotificationIcon::Error)->show();
                return;
            }

            auto const wantsClipboard = config::get<int>("ui.screenshot.mode", 0) == 1;
            if (wantsClipboard && copyImageToClipboard(image.get())) {
                geode::Notification::create("Screenshot saved and copied to clipboard", geode::NotificationIcon::Info)->show();
            } else if (wantsClipboard) {
                geode::Notification::create("Screenshot saved; clipboard copy is unavailable", geode::NotificationIcon::Warning)->show();
            } else {
                geode::Notification::create("Screenshot saved to the Reverb screenshots folder", geode::NotificationIcon::Info)->show();
            }
        }
    }

    class $hack(Screenshot) {
        void init() override {
            auto tab = reverb::ui::MenuTab::find("tab.screenshot");
            config::setIfEmpty<int>("ui.screenshot.mode", 0);
            tab->addCombo("ui.screenshot.mode", {"Save", "Save & copy"}, config::get<int>("ui.screenshot.mode", 0))
                ->callback([](int value) {
                    config::set("ui.screenshot.mode", std::clamp(value, 0, 1));
                    config::save();
                })
                ->setDescription();
            tab->addButton("ui.screenshot.capture")
                ->callback([] {
                    // Capture after the menu frame finishes so the button click
                    // cannot leave the renderer halfway through its draw pass.
                    reverb::ui::Engine::queueAfterDrawing([] { captureScreenshot(); });
                })
                ->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Screenshot"; }
    };

    REGISTER_HACK(Screenshot)
}
