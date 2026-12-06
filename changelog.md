## v1.0.7 — Glow controls, imports, and theme polish

### Added
- Added a standalone Custom Glow module directly below Custom Wave Trail. Player 1 and Player 2 can use separate colors, animated two-color fades, and rainbow settings, or share Player 1's appearance with Sync Players.
- Added an orb-size multiplier inside No Pulse settings; the default remains 1.00x so existing orb sizing is unchanged.

### Changed
- New custom themes now become the active theme immediately after creation and remain selected after restart. The creator row is labeled “Custom Themes.”
- Expanded Mega Hack v9 settings import to read the selected profile, more numeric and boolean settings, integer values, and supported string values. Imported profile toggles now turn off mapped Reverb options that are absent from that source profile.
- Removed the separate No Wave Pulse option from the Cosmetic list.

### Fixed
- Fixed Mega Hack speed import treating a 1.00 speed value as 0.01.
- Added type checks during import so a mismatched external value cannot overwrite an incompatible Reverb setting.
- Custom Glow now sends each selected solid, fade, or rainbow color through Geometry Dash’s player glow color update path, so the visible glow follows the animation.
- Removed the unrelated wave-trail polygon drawing path from Custom Glow; its settings now drive the native player glow directly.
- Added readable labels for Custom Glow controls and No Pulse’s orb-size field.

### Compatibility note
- Discord does not provide a supported public command for another app to toggle Streamer Mode at a game-progress threshold. Its documented automatic mode is tied to OBS/XSplit detection, so Reverb does not change Discord's private settings or simulate a keybind.
# Reverb — Changelog

## v1.0.6 — StartPos, labels, and theme management

### Added
- Added optional Smart StartPos quick switching: number keys 1–9 select the matching StartPos during a level.
- Made Custom Theme and Manage Themes settings-only rows, with no misleading on/off toggle state.

### Fixed
- Fixed Manage Themes filtering so custom palettes in Reverb's config theme folder are found reliably.
- Added the missing English labels for theme name and color fields, which previously appeared as raw localization keys.
- Repositioned the Noclip end-screen rows from the live transformed bounds of Geometry Dash's stat labels, and scaled them down only when the available screen space requires it. Native rows are left in place so repeated show animations cannot accumulate offsets.
- Updated the Reverb tab's own version label and Reverb Life's displayed version to v1.0.6.

### Performance review
- Reviewed the supplied settings export. The file has FPS bypass enabled at 320, while Shadow Mode and frame extrapolation are disabled; Custom Wave Trail is configured. The export alone cannot identify the cause of an FPS drop, so this release avoids speculative changes to timing-sensitive rendering hooks.

## v1.0.5 — Theme tools and gameplay fixes

### Added
- Added Manage Themes inside Custom Theme settings so saved custom palettes can be selected, renamed, recolored, saved, or deleted.
- Moved custom theme name, accent, background, and creation controls into the Custom Theme settings panel to keep the Reverb tab compact.
- Added a custom theme creator in the Reverb tab. Choose a custom-only name, accent color, and background color, then add the palette to the theme dropdown. Custom themes are saved under Reverb's Geode config folder and persist across updates.
- Added four bundled palettes: Tidal Glass, Berry Circuit, Minted Coral, and Copper Sky. The bundle now has 65 palettes.

### Fixed
- Fixed Custom Wave Trail scale updates while Pulse is enabled. Changing Scale now reapplies to the trail immediately without compounding the scale each frame.
- Restored the Noclip and Noclip Limits implementation from Reverb v1.0.3 as requested, replacing the later collision-hook changes.

### Maintenance
- Updated release metadata and documentation to v1.0.5.
- Replaced only Reverb's extracted Geode cache during local installation; user saves and other mods are preserved.

## v1.0.4 — Display fit and visual controls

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
- Restricted Compact Editor Levels to lists containing only local editor levels. Online and searched results keep their normal cell type, avoiding the local-level loader path shown in the supplied crash stack.

### Review
- Reviewed the changed UI sizing, label update, wave-trail, and particle-emitter paths for repeated allocations and state restoration. Particle colors are applied to the player’s four existing emitter types, and cached original colors are restored when disabled.

## v1.0.2 — Auto Deafen and interface fixes

### Interface polish
- Blend each menu panel from its previous colors to the new theme as the animated sweep crosses it; the theme change now follows the sweep instead of appearing all at once.
- Keep checkbox hover colors unchanged and give the settings triangle its own wider hit area and gap.

### Fixed
- Auto Deafen now respects its master toggle and restores the configured deafen chord if switched off during a level.
- The Death Limit now gates the regular percentage trigger as well as its custom trigger, so exceeding the configured failed-attempt maximum cannot still deafen the player.
- Noclip requires Auto Deafen's Death Limit to be enabled and the current level's Noclip failed-attempt count to remain within the configured maximum.
- StartPos rules now gate both Auto Deafen trigger paths. The custom Death Limit percentage can delay a matching StartPos rule but cannot bypass it or fire when no enabled rule matches.
- Font size initializes from the active theme, updates the ImGui font atlas after editing, and saves the chosen size to the theme.
- The Cheat Indicator shows orange for enabled Noclip before any failed attempt, then red after a Noclip failed attempt is recorded.
- Auto Deafen now restores the configured deafen chord as soon as a Noclip death is recorded, without waiting for the next attempt to start.
- Auto Deafen also restores the chord at the fatal collision hook itself, before the death animation and retry flow; this no longer depends on the per-attempt death counter.
- Translation validation now safely handles semicolons and other list characters in localized text.

### Added
- Added eight built-in palettes: Neon Dusk, Glacier Pulse, Crimson Voltage, Jade Horizon, Solar Drift, Lunar Orchid, Cobalt Mirage, and Peach Static. Signal Tide remains the default and stays first in the picker.

## v1.0.1 — Menu and performance update

### Menu organization
- Place Auto Deafen's chord display and Record Deafen Keys directly below Auto Deafen, in that order.
- Place Hitboxes on Death directly below Show Hitboxes; its death-object option remains nested under that row.
- Add a Noclip Limits row below Noclip and move Accuracy Limit and Death Limit into its options. Existing enabled limits are carried over automatically.
- Keep Click Between Steps in Click Between Frames and remove the duplicate standalone Click on Steps row.
- Keep Shuffle Pitches as its own row directly below Pitch Shift.
- Add five built-in palettes: Coral Circuit, Blue Hour, Copper Leaf, Violet Static, and Graphite Gold.
- Add five more palettes: Neon Orchard, Tidal Ember, Obsidian Bloom, Polar Circuit, and Solar Iris.
- Position end-screen Deaths and Noclip statistics below Geometry Dash's Time row using the live label bounds and scale.
- Refresh Practice Music Sync's cached PlayLayer setting on each retry, so changes made mid-level apply on the next attempt.
- Refresh Cheat Indicator visibility, color rules, scale, opacity, and end-screen options as soon as they change.
- Add the new sibling controls to the tab sort map so they remain directly beneath their parent modules on launch and after Auto Sort.

### Performance
- Avoid rescanning every child sprite when Geometry Dash adds a glow to an object; Shadow Mode now updates the new glow sprite directly while retaining its existing object and decoration handling.

## v1.0.0 — Production release

### Gameplay and practice
- Auto Deafen, Smart StartPos, configurable start-position rules, practice helpers, and Noclip with optional per-attempt progress activation and death limits.
- Timing and input tools including Click Between Frames, frame stepping, autoclicker, click teleport, and speed/tick controls.
- Player and gameplay visual tools including hitboxes, trajectories, icon options, wave trails, trail controls, and particle controls.

### Level and creator tools
- Level presentation options including Layout Mode, Shadow Mode, background/ground controls, camera and transition settings, and effects visibility controls.
- Start-position, checkpoint, practice, coin, trigger, and level-state utilities.
- Creator tools for editor limits, object placement and copying, trail previews, trigger visibility, save behavior, and editor interface controls.

### Global, display, and audio
- FPS/TPS bypass, speed and timing controls, frame extrapolation integrations, vertical sync, cursor and thread options.
- Stretched-resolution presets with menu/game text options, custom backgrounds, transition settings, and menu presentation controls.
- Audio speed and pitch controls, level audio options, audio loading, and Discord Rich Presence.

### Progression and quality of life
- Optional unlock and bypass tools for icons, main levels, shops, vaults, paths, music, chests, and other menu actions.
- Searchable tabs, shortcuts, keybinds, themes, automatic tab sorting, settings import/export, and numeric drag controls.
- Safe Mode, Auto-Safe Mode, configurable labels, and run/session statistics.

### Reverb interface
- Added the native Reverb control style to the existing dropdown and panel layouts, with rounded switch controls, clearer settings affordances, and a subtle color accent across dropdown panels.
- Removed an unused alternate renderer and mapped older saved style values to the current Reverb appearance.
- Updated the square Reverb icon crop so the artwork fills Geode's icon tile more closely.
- Aligned the Interface and Screenshot panels with their requested Bypass and Creator columns, and refreshed the tab-order revision so Auto Sort applies the layout on next launch.
- Enlarged and strengthened the bottom-right version watermark while keeping its translucent backing.
- Fixed font discovery for bundled fonts and the user's `fonts` folder; the Interface font selector now lists the included Poppins, Roboto, and Rubik faces as well as custom TTF files.
- Set Rubik as the default menu font and added bundled Lato and Fira Sans options; their Open Font License texts ship with the mod.
- Restyled label settings into Content, Appearance, and Placement sections with a larger code editor and consistent Reverb controls.
- Updated the bottom-right version mark to lowercase `v1.0.0` and darkened its backing for readability.
- Fixed blur framebuffer sizing on display changes, refreshed render targets when Enable Blur is switched on, and persisted the blur setting.
- Reworked the legacy wave-trail stroke builder with duplicate-point cleanup and bounded miter joins for more stable classic ribbons.
- Renamed the project folder, bundled icon, theme asset, Life runtime archive, and release package for Reverb. The internal Geode ID remains stable for installed copies and saved preferences.

### Replay and Reverb Life
- Record, play, manage, and export gameplay input recordings, with replay input controls and GDR-family file support.
- Reverb Life activity dashboard for playtime, levels, streaks, records, themes, and local backups.

### Fixes and refinements
- Shadow Mode avoids repeated full-object scans during color updates and preserves the native visibility and color of gameplay orbs and portals, including speed portals; it does not change level timing or player speed.
- Stretched resolution now stays off in menus by default, with an opt-in menu setting. In levels it reapplies twice after a short delay following setup, start, resume, or restart to overcome Geometry Dash's viewport reset.
- Release packaging verifies that the staged `.geode` file matches the completed build before replacing the project package.
- Safe Mode branding, label dialogs, dashboard closing and runtime updates, automatic tab sorting, end-screen statistics scaling, and particle-category handling were refined for the production release.
