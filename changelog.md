# Reverb — Changelog

## v1.0.3 — Immediate Auto Deafen reset and theme navigation

### Fixed
- Restore the configured deafen chord in the fatal collision hook itself, so it is sent on the spike/hazard touch in the current attempt instead of waiting for the death animation or next attempt.
- Keep immediate undeafen independent from Noclip and the attempt death-count guard; those checks only control counting and must not suppress a real collision reset.
- After a death clears an active Auto Deafen, latch it off until the attempt resets so the progress threshold cannot immediately reapply the chord. Contacts before Auto Deafen activates do not set the latch.

### Added
- Type a letter while the Theme dropdown is open to jump to the first theme starting with it. Press the same letter again to cycle through the next matching themes; short multi-letter prefixes also work.
- Added Neon Harbor, Frosted Berry, Canyon Flare, Deep Forest, Starship Blue, Ruby Circuit, Lavender Static, and Citrus Wave palettes. Signal Tide remains first and remains the default.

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
