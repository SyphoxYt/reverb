#pragma once

#include <cstdint>

extern "C" {
    struct LifeCoreFrame {
        const uint8_t* rgba = nullptr;
        int width = 0;
        int height = 0;
        bool dirty = false;
    };

    using FnLifeCoreInit = bool (*)(const wchar_t* dataFilePath, const wchar_t* lifeDir, int viewportW, int viewportH, const char* version);
    using FnLifeCoreShutdown = void (*)();
    using FnLifeCoreSetOpen = void (*)(bool open);
    using FnLifeCoreToggle = void (*)();
    using FnLifeCoreIsVisible = bool (*)();
    using FnLifeCoreNotifyReload = void (*)();
    using FnLifeCoreTickRender = bool (*)(int viewportW, int viewportH, float dpr, LifeCoreFrame* outFrame);
    using FnLifeCoreMouseMove = void (*)(float x, float y, int buttons, int mods);
    using FnLifeCoreMouseButton = void (*)(float x, float y, int button, bool down, int buttons, int mods);
    using FnLifeCoreWheel = void (*)(float x, float y, float deltaX, float deltaY, int mods);
    using FnLifeCoreKey = void (*)(int qtKey, bool down, int mods, const wchar_t* text);
    using FnLifeCoreGetBlur = float (*)();
    using FnLifeCoreIsTextFocused = bool (*)();
}
