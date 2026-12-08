# Reverb v1.1.2

## Life initialization and gameplay performance

- Added an enabled-by-default **Show with Noclip** option under Hitboxes On Death. It follows **Only Show Death Object**, flashes for 100 ms, and draws once per collision flash to avoid repeated level scans.
- Fresh installs now use a 0.5 Show Hitboxes border-size default.

- Added a guard against loading Reverb Life into a process that already has the same Qt runtime DLL names loaded from another mod's directory. This avoids mixed Qt builds that can crash inside Qt Quick text layout during QML creation and gives a diagnostic instead.
- Rejected Qt Core-only hosts before creating QML items and set a stable fallback font for the embedded Qt Quick application.
- Sized the Life scene from the current game viewport and retained live resizing for ultrawide displays including 2560×1080.
- Added throttled update cadences for background polling features while preserving per-frame behavior for cursor locking and label/FPS sampling.
- Removed Auto Safe Mode's second duplicate scan of local and external cheat callbacks.

The crash report placed the fault in `Qt6Quick.dll` during `QQuickTextPrivate::updateLayout` while Reverb Life created its QML tree. The new Qt-runtime guard prevents the unsafe duplicate-runtime case from reaching that code path; the crash should be retested with the rest of the user's Geode mod set enabled.
