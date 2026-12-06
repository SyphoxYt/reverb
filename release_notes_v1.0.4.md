# Reverb v1.0.4

### Added
- Added separate Player 2 wave-trail color settings, including a custom color or independent rainbow speed, saturation, and brightness.
- Added a smooth animated two-color fade for Custom Wave Trail, with configurable endpoint colors and transition speed alongside its existing rainbow option.
- Added Custom Particle Color for the player dash, swing, and trailing emitters, with custom and rainbow color modes. Original emitter colors are restored when the mod is disabled.
- Added eight coordinated palettes: Candy Blossom (with a lighter sky-blue accent), Bluebell Dream, Peach Sorbet, Glacier Cherry, Starlight Mint, Electric Bloom, Mango Mint, and Lavender Ice. The menu now includes 61 bundled themes in total.

### Changed
- Made Disable Cheats a pressable one-shot action that turns off Reverb controls corresponding to strictly disallowed entries and active replay automation. It leaves Click Between Frames and the allowed Frame Extrapolation feature enabled, always disables No Shaders as requested, and only switches off Custom Wave Trail when its configured pulse size is above 2.1.
- Expanded the action to include previously missed red-feature mappings such as No Shaders, Free Scroll, Force Ghost Trail, No Hide Trigger, Instant Mirror, and Pause Countdown. Blue entries remain conditional: Click Between Frames is not toggled mid-attempt, and Wave Pulse Size is only disabled above 2.1.

### Fixed
- Noclip uses an early Geode priority for `PlayLayer::destroyPlayer` and identifies P1/P2 from the colliding `PlayerObject`, avoiding missed deaths when PlayLayer's player pointers are not synchronized. The hidden anti-cheat spike no longer bypasses Noclip; configured progress, accuracy, and death limits remain respected.
- Let the nine-column menu use available horizontal space on wide displays, so ultrawide resolutions such as 2560×1080 no longer leave the columns cramped in the center. Layout sizing continues to follow the live display dimensions and reflows after a resolution change.
- Refresh label layout when its scale changes, and clamp invalid scale/opacity values. This keeps the Cheat Indicator visible and correctly aligned while scale and opacity are edited live.
- Removed the obsolete personal attribution comment from Mute Level Audio On Death; retained the project’s required bundled notices.
- Restricted Compact Editor Levels to local editor-level lists. Online and searched results keep their normal cell type, avoiding the local-level loader path shown in the supplied crash stack.

