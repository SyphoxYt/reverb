# Reverb — Changelog

## v1.1.6 — Gradient colors, updater, StartPos camera and FPS fixes

### Fixed
- **Updating no longer ends in "failed to load".** The in-game updater now checks the download first, replaces the mod file directly, and moves the old DLL out of the way so the next launch can unpack the new version. If something is wrong with the update it says so and keeps the version you have. This applies to updates made from v1.1.6 onwards.
- **Frame Extrapolation** no longer runs at the same time as the CBF Extrapolate mod. Both moved the picture, so every movement was predicted twice, which felt wrong and uneven. It now stays off while that mod is on. Physics was never changed by it.
- **FPS cap**: holds the set value again, and the game moves in even steps. Click Between Frames (its Precision Fix, on by default) times frames by itself, and Reverb's cap got in its way: at 720 FPS the game moved in steps of 1.04, 1.39 or 1.74 ms instead of 1.39 every time, which felt laggy. Reverb now gives every frame the same length, with or without that mod, and a frame that ran late is made up for by the next ones instead of being lost. The cap also no longer switches off GD's Smooth Fix.
- **Custom Wave Trail**: turning Custom Color off gives the trail your own colors back instead of leaving it white.
- **StartPos Reset Camera** (and Reset Camera in StartPos Switcher) starts the attempt with the level's normal camera. Zoom, offset and camera moves from earlier triggers used to carry on, which left the camera too high or too low.
- **End screen**: the Noclip and Deaths lines no longer overlap the StartPos warning, the coins or the end message. They now sit in the same list as Attempts, Jumps and Time, and all lines shrink together to fit the space.
- **Reverb Life** shows the version of Reverb that is really running; it was stuck on v1.1.4.
- **Labels** line up with the Cheat Indicator at the side of the screen when a texture pack changes the font.

### Added
- **Icon kit > Gradient** for Col 1, Col 2, Glow and Extra: pick a main color and an accent, such as blue with pink, and the icon fades from one to the other from top to bottom. The + under it sets both colors and Inverted swaps them. The wave trail is not changed by it. The normal trail and the progress bar can only have one color, so they use the main one.
- **Icon kit > Wave > Wave Trail** has a Gradient too, which runs from the main color at the icon to the accent further back, and a switch for Solid Wave Trail.
- **Icon kit > Recolor this icon**: Col 1 and Col 2 now also color texture pack icons that are a finished picture, which Geometry Dash never colors. Picking a color turns it on, and unticking it brings the picture's own colors back. Robots and spiders are not included.

### Changed
- **Auto Deafen > StartPos Settings**: type the number of the StartPos, the same one StartPos Switcher shows, instead of its percentage. The rules start with numbers 1 to 8; enabled rules need their number checked once.
- **StartPos Switcher**: with Show Label off, the number shows for about a second after you switch, then quickly fades out. After a switch only the arrow of the direction you moved in shows.
- **Icon kit**: the player button shows 1, and 2 after you click it. Only the icons at the top turn over to the other player, the rest of the menu stays still.
- **No Particles**: every setting inside it is on by default. This is applied once to existing settings; No Particles itself is not turned on.

## v1.1.5 — Steady FPS cap, new Shadow Mode, smoother Frame Extrapolation, and a full pause-screen icon kit

### Added
- **Pause-screen icon kit.** The cube button in the pause menu now opens an editor over the level instead of the garage, and every change shows on your player right away.
  - Icons for all nine gamemodes, ship fire, trails, and death effects.
  - Colors for color 1, color 2, glow, the extra (white) detail, the wave trail, and the regular trail. Pick from the palette, or use **RGB**, **Pastel**, **Custom**, **Fade 2**, or **Fade 3** with your own speed and colors.
  - **Player 2** can have its own icons and colors, or stay linked to player 1. Swap trades the two looks.
  - One set of colors for every icon, or different colors per gamemode.
  - Quick switches for trails, wave trail, effects, and the randomiser.
- **Custom icons in the icon kit**: pick icons, trails, ship fire and death effects loaded by the More Icons mod, for each player where it applies.
- **Icon kit animations**: icons run, jump and fly over a moving ground, pages and icons pop in, and the selection glides.
- Shadow Mode: **Keep Orb, Pad and Portal Colors**.

### Reworked
- **FPS cap** holds the set value. The game's own timer rounds each frame and loses time after a slow one, which made 720 wander between roughly 709 and 716. Frames now follow a fixed schedule. The FPS label also measures over a steadier window.
- **Shadow Mode** removes all decoration and the glow around blocks, makes the background gray, and draws every object black, slopes included. Objects no longer fly or fade in at the screen edges and saws no longer spin. Blocks and hazards that triggers move still move, because their hitboxes do. Hidden decoration is dropped before the game draws it, and particles and shaders are off, so heavy levels run faster.
- **Less work per frame in heavy levels.** Shadow Mode and Hitbox Multiplier used to check every visible or rotated object on every frame even when they were off. They now only run while they are on. A plain FPS label no longer collects all the other label values either.
- **Frame Extrapolation** measures how the player, camera, and background really moved in the last tick and shifts them by the exact part of a tick that has passed. It no longer recalculates the camera while drawing, which caused the random stutter. The wave trail follows the icon.
- **Icon Randomiser** wears random icons only during the attempt. It used to overwrite your saved icons.
- **Menu animation** is quicker and smoother: windows fly in over 0.25 s instead of 0.42 s and slow down as they reach their place. Duration and easing you set yourself are kept.
- **Cheat Indicator** sits higher, and the labels next to it start a small, even gap after its shadow at any size.

## v1.1.4 — Smoother gameplay, Frame Extrapolation rework, and complete settings sharing

### Added
- **Reverb Life: Today card.** A ring shows how much of your usual day you've played (based on the days you actually play), with today's attempts, deaths, survival rate, and this week compared with last week.
- **Reverb Life: Career Rank.** A level and tier (Rookie → Jumper → Climber → Grinder → Veteran → Elite → Master → Legend) earned from playtime, clears, attempts, badges, and your longest streak, with a progress ring to the next level.
- **Reverb Life: greeting and clock** at the top of the Overview.
- **Animated version watermark:** the bottom-right version stamp slides and fades in when the menu opens, draws an accent underline, and plays in reverse when the menu closes, in step with the windows.
- **No Wave Trail Pulse** in Custom Wave Trail settings. Keeps the wave trail at a fixed width instead of pulsing to the music, and works together with Scale, Legacy Wave Trail, and Level → No Pulse (which used to shrink the trail to the orb size). Anyone who had turned the old "Wave Trail Pulse" switch off gets this enabled automatically.
- Settings exports now include every custom theme made with **Custom Themes**, so the other player gets them too.
- Reverb Life now remembers whether it was maximized.

### Reworked
- **Panel layout redesign.** New header with a pulsing status dot, the active tab's name, the version, and a round close button; a navigation rail with a smoothly sliding selection and hover highlight and a dot on tabs that match your search; a content area with a section title whose underline draws in on tab change; an accent edge glow and a slow highlight along the top. Ultrawide screens get a sensibly proportioned panel instead of a very wide one.
- **Frame Extrapolation** now predicts at draw time instead of during the physics update. The player, camera, ground, middleground, and background are moved to where they will be at the moment the frame is shown, drawn, then put back exactly as they were, so physics never sees the prediction. The old version moved only the icon, clamped away half of every tick and left the camera stepping in tick-sized jumps, which looked like random speed changes. It respects Physics Bypass, CBF Extrapolate, pausing, death, respawns, the level flip animation, and the end of the level.
- **Settings import** now makes your settings match the file exactly: every setting in the file is applied (including ones you had never changed), settings the exporter never changed go back to their defaults, and modules the exporter didn't use are turned off. Values with the wrong type are ignored instead of breaking a feature, and window positions and one-time upgrade markers stay local. Keybinds, labels, and the menu update immediately.
- **Settings export** skips data that only makes sense on the exporting computer (window positions, list indexes, upgrade markers) and records the Reverb version it came from.

### Fixed
- **Themes flickering and stuttering when picked** (worst in Panel). Each theme file carried its own UI scale, font, and font size, so every switch resized the menu and rebuilt the font texture, which showed a blank frame. Switching themes now only changes colors and keeps your scale and font.
- **Panel layout bugs:** the window was nudged every frame to fake a slide-in, which fought with dragging and made it drift; dragging could start when pressing the close button; and module content stayed fully opaque while the panel faded. Opening now fades cleanly, dragging only starts from empty header space, and everything fades together.
- **Settings popups (e.g. Status label settings) glitching when closing the menu.** While the windows flew off-screen, the popup was clamped to the screen edge, then vanished all at once. It now moves out with its window.
- **Cheat Indicator gap to the labels below it at larger sizes (seen on 2560×1080).** Its box kept empty space under the dot that grew with the indicator's size. That space is now trimmed to the dot, while the dot stays at the same spot at the top of the screen as before.
- **Stretched Resolution glitching at the start of attempts.** Every respawn and resume turned off the "fix the view if the game resets it" check for 0.35 s; it now stays on and repairs the view immediately. Entering a level also applies the stretch on the first frame instead of after a delay.
- **Settings resetting to 0 instead of their default** when a setting was removed (for example by an import or reset): Physics Bypass could read 0 TPS. Cached settings now fall back to the feature's real default.
- **Lag after opening and closing Reverb Life.** Its Qt runtime shares Geometry Dash's message loop; once opened, it kept re-reading the whole career file every 2.5 s and on every tracker save, and kept its looping animations running while closed. All of that now stops when the dashboard closes, and a pending refresh runs once when it is reopened.
- **Blur, cursor, and menu input staying active after closing Reverb Life** with its X button, Escape, or the end of its close animation. The background blur kept rendering the whole scene twice per frame, which was a large part of the lag after closing.
- **Reverb Life position and size not being remembered.** The layout was saved but never loaded back, and at startup the window's width arrived before its height, so the first "keep on screen" pass ran against a 1-pixel-tall window, shrank and moved the panel, and that result replaced your layout. Life now keeps the layout you chose separately from what fits on screen: it is only changed by dragging, resizing, or maximizing, is saved shortly after you stop, and is restored exactly the next time you open Life or start the game.
- Reverb Life's runtime is now re-extracted whenever the packaged copy changes, not only when its size or the mod version changes, so an old Life DLL can't keep running after an update.
- **Custom icon colors reverting after one attempt** when changed from the pause menu's icon kit. The level re-applied the colors it started with on every reset; your chosen colors, second color, and glow are now re-applied each attempt.
- **Custom Particle Color not visibly working.** It recolored only 4 of the player's 11 emitters; the cube ground dust, ship and UFO fire, robot boost, landing puffs, and vehicle ground particles kept their stock colors. All 11 are now covered, including particles already on screen.
- Custom Particle Color's **Color Mode**, **Fade Color A**, **Fade Color B**, and **Fade Speed** showed raw setting names; they now have proper names.
- **Cheat Indicator disappearing or jumping after changing its scale.** Its box was re-shrunk from the already-shrunk height on every scale change, collapsing it after a few edits. It now always starts from the label's real height.
- **Settings import turning random modules on and causing lag.** Imported values were written behind the cache that every on/off check reads, so features stayed in their old state while the menu showed the new one. The first-launch Mega Hack / Eclipse import had the same problem and could also copy Eclipse's window positions and internal markers into Reverb; both are fixed.

### Performance
- **Faster setting reads everywhere.** Settings are stored as one long list that was searched by name on every read (about 400 entries), and features read their speeds, sizes, and percentages every frame. Number settings are now cached like on/off settings, which cuts a lot of per-frame work across all modules.
- **Reverb Life renders only when something changes.** Endless pulse and shimmer animations kept it redrawing and copying a full-screen frame to the game every frame while open; they now play a few times when Life opens and then rest.
- Custom Particle Color's per-particle hook (it runs for every particle on screen, every frame) is now only installed while the feature is on.
- Reverb Life's tracker no longer rebuilds the whole career save on the game thread every 12 s while you play; it saves at respawn instead, with a 2-minute safety save for very long attempts.
- Labels skip the variable refresh entirely when only the Cheat Indicator is shown, and refresh level information (name, rating, orbs, best) 4 times per second instead of every frame.

## v1.1.2 — Life stability, gameplay overhead, and ultrawide support

### Fixed
- Added an enabled-by-default **Show with Noclip** option under Hitboxes On Death. It follows **Only Show Death Object**, flashes for 100 ms, and draws once per collision flash to avoid repeated level scans.
- Set the fresh-install Show Hitboxes border-size default to 0.5.

### Fixed
- Replaced the Panel layout's asymmetrical close easing with a timed smoothstep, so closing fades at the same pace as opening instead of disappearing abruptly.
- Matched open module-settings popups to the Panel close animation, preventing them from lingering or snapping away after the main panel starts closing.
- Stopped rebuilding the live ImGui palette every frame during Panel theme transitions. The selected palette now stays stable while the Panel-only accent sweep animates, avoiding dropdown and widget flicker; Tabbed theme transitions are unchanged.
- Prevented Reverb Life from initializing against an incompatible Qt runtime already loaded by another Geode mod. The loader now reports the conflicting runtime instead of allowing a later Qt Quick text-layout access violation.
- Rejected a Qt Core-only application host before creating Qt Quick objects; Reverb Life now logs a clear initialization error instead of proceeding without a valid GUI application.
- Set a known-good application font for the embedded QML runtime and aligned Life's starting scene dimensions with its initialized viewport before rendering.
- Kept Reverb Life's live viewport sizing tied to the game display dimensions, including 2560×1080 ultrawide displays.

### Performance
- Added per-hack update intervals for low-frequency background polling. Discord RPC, Auto Safe Mode, No Particles, and Click Teleport no longer repeat polling work at the game's full render rate; cursor locking and frame-sensitive label/FPS sampling retain per-frame updates.
- Removed Auto Safe Mode's duplicate full scan of Reverb and external cheat callbacks on each poll.
- Kept these changes active while the Reverb menu is closed, targeting gameplay-time overhead rather than requiring the overlay to be open.

### Release
- Updated the mod manifest, in-game version labels, Life metadata, README, About page, and release notes to v1.1.2.

## v1.1.1 — Label handling & image label fixes

### Fixed
- Restored v1.0.7 label creation, positioning, and font-picker settings handling so all existing label options and settings work reliably again.
- Fixed custom image labels rendering invisible on screen by bypassing `CCClippingNode` for rectangular images and whenever the active OpenGL context lacks a stencil buffer.
- Prevented label events from overwriting an image label's content size with an empty text font pass, and applied initial tint/opacity immediately on load.
- Added **Choose Image** and **Corner Radius** controls for image labels directly in the ImGui label settings editor (matching the Cocos popup).
- Capped label-editor popup dimensions before ImGui lays out the page and enabled vertical scrolling, keeping every tab and action available on shorter screens.
- Repositioned the actual Start Pos warning text node below the Deaths row, instead of moving a surrounding text container that left the message in place.
- Kept recursive file enumeration out of per-frame menu drawing; replay files refresh only when the picker opens.
- Removed per-frame hash-map insert/erase churn while checking closed module-settings popups; popup positions are now stored only for popups that are actually open.
- Restricted Shadow Mode decoration hiding to objects Geometry Dash identifies as decorations, preserving spikes and other gameplay hazards that can appear in broad no-touch/ID lists.
- Avoided Shadow Mode's duplicate full-level sprite-tree pass immediately after level setup.
- Made Reverb Life's close button, Escape, X, and Ctrl+N use the same animated close transition instead of hiding the panel immediately.
- Removed the redundant synchronous dashboard-data parse from Life open/toggle; initial load, file watching, and explicit refresh remain in place.
- Restored full-resolution Reverb Life rendering and explicitly clear its transparent target on each redraw to prevent stale black bars at viewport edges.
- Use a fenced pixel-buffer readback for Reverb Life on supported OpenGL drivers, so full-resolution frames reach the game without waiting synchronously for the GPU; retain a compatibility fallback.
- Cached the ImGui style inputs so the full style/color table is rebuilt only when the theme, scale, or layout metrics change.
- Removed the full-screen panel's continuously animated multi-circle glow layer while keeping its open/close animation, reducing per-frame UI geometry work.
- Stopped writing an unchanged idle drag flag into the temporary config every menu frame.
- Scaled label-settings popup bounds with the interface scale and clamped them to the viewport so settings stay usable on high-DPI and ultrawide displays.
- Made Reverb Life's in-game backdrop blur default to off on fresh installs; saved user-selected blur values are preserved.
- Batch Reverb Life's gameplay-time bookkeeping to 10 Hz while retaining accumulated frame time, avoiding a mutex and system-clock query on every gameplay frame.
- Updated in-game version strings, README, About, and release notes to v1.1.1.

## v1.1.0 — Labels, particles, and player visuals

### Added
- Added image labels with a PNG/JPEG picker. Reverb copies selected images into its persistent data folder; each image label supports opacity, scale, and a configurable rounded-corner radius.
- Added readable English display names for all individual No Particles effect controls, replacing the raw internal setting keys.
- Added No Portal Circle and named individual No Particles controls for boost, bubble, bump, burst, chest, coin, dash, destroy, drag, end portal, explode, fireball, firework, glitter, key, land, portal, ring, ship drag, speed, star, and swing burst effects.
- Added Solid, Two-Color Fade, and Rainbow modes to Custom Particle Color.

### Changed
- No Pulse orb-size default is now 0.5x with a 0.01x minimum.
- No Pulse applies its replacement scale through Geometry Dash's audio scale path, so edits take effect during the current attempt.
- Solid Wave Trail reapplies its saved state during live trail updates, setup, and blend refreshes, including dual-player play.
- Particle visibility refreshes periodically instead of traversing every emitter on every simulation update.
- Frame Extrapolation discards invalid timing and stale movement samples and only predicts forward for rendering.
- Labels now stack from the top of each selected alignment with zero row gap; alignment and viewport changes apply live.
- Fixed custom image label clipping so the image mask and sprite use the same local origin.
- No Portal Circle also suppresses jump-pad activation visuals without affecting their gameplay effects.
- Absolute label positions and alignment containers track live display-size changes; Cheat Indicator scaling uses its true layout height.
- Updated the Reverb tab label to v1.1.0.

### Compatibility note
- Individual particle controls use the group/list names exposed by Geometry Dash. Some unnamed effects may still require the broad category controls.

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
