#pragma once

namespace reverb::life {
    bool isOverlayVisible();
    bool isTextInputFocused();
    void renderOverlayFrame();
    // Cheap per-frame check that tears down overlay side effects (blur,
    // cursor, ImGui visibility) once the dashboard has finished closing.
    void syncOverlayState();
}
