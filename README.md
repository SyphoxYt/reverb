# Reverb v1.1.4

Reverb is a Geometry Dash mod by Trampis that brings practice tools, level utilities, player effects, replays, live labels, interface customization, and the Reverb Life dashboard into one menu. It supports Geometry Dash 2.2081 with Geode 5.11.2.

Website: [Reverb](https://reverbb.pages.dev)
Bug reports: message **@tramp1s** on Discord.

## Features

- **Practice and gameplay:** Auto Deafen, Smart StartPos, Noclip and limits, speed and timing controls, hitboxes, trajectories, and replay tools.
- **Player effects:** custom wave trails with dual-player colors, fades, rainbow modes, and an optional fixed-width No Wave Trail Pulse; Custom Glow; configurable player-particle colors with solid, two-color fade, and rainbow modes; Solid Wave Trail; No Pulse orb-size control; and No Portal Circle.
- **Level and creator tools:** Shadow Mode, editor helpers, trigger/object utilities, playtest controls, music synchronization, and level presentation options.
- **No Particles:** broad particle controls plus individually named effect-family options for boost, bubble, bump, burst, chest, coin, dash, destroy, drag, end portal, explode, fireball, firework, glitter, key, land, portal, ring, ship drag, speed, star, and swing burst. Individual controls apply when Reverb can identify the game’s particle group or particle-list name.
- **Labels and status:** editable text labels and imported image labels, live absolute positioning across viewport sizes, configurable alignment, font, scale, color, opacity, and rounded image corners, plus FPS, session, replay, and run labels.
- **Interface:** ImGui and Cocos layouts, selectable fonts and themes, custom palettes, search, numeric controls, blur, resolution-aware panels, and stretched-resolution modes.
- **Reverb Life:** an in-game dashboard for playtime, levels, streaks, activity, records, themes, and local backups, with a daily summary and a Career Rank that levels up as you play. Its Qt 6.8.3 runtime is bundled for Windows.

Gameplay-altering settings are optional. Check the rules of any leaderboard or event before submitting a run.

## Getting started

Press **Tab** to open Reverb. Use search to find a feature, or choose **Auto Sort Tabs** to restore the default panel layout. Numeric fields support horizontal dragging and exact entry through Ctrl-click. Reverb Life opens with **Ctrl+N** by default; its close button, **X**, **Escape**, and **Ctrl+N** close the dashboard, and it reopens where you left it, at the same size.

To share a setup, use **Export Settings** and **Import Settings** in the Reverb tab. An import replaces your settings with the file's, including which modules are on, keybinds, labels, the theme, and custom themes. Window positions measured for your own screen are kept.

**Frame Extrapolation** (Display) smooths motion when your FPS is above or out of step with the physics rate by drawing the icon and camera where they will be at that moment. Gameplay and physics are not changed.

Noclip’s **Enable Noclip at Progress** option is off by default. Turn it on and set a percentage to keep normal collisions until that progress point on each attempt. No Pulse provides an orb-size multiplier with a 0.5x default and a 0.01x minimum. Edit the FPS label’s text to remove or change its `FPS:` prefix.

Custom particle colors are configured in **Cosmetic → Custom Particle Color**. Choose Solid, Two-Color Fade, or Rainbow, then set the relevant colors and speed.

To add a picture overlay, use **Labels → Add Image Label** and choose a PNG or JPEG file. Reverb keeps a copy in its Geode data folder so the label remains available after restarting. Open that label’s settings (in either the ImGui or Cocos menu) to change the image or adjust opacity, size, and corner radius.

See [changelog.md](changelog.md) for release history. Original Reverb contributions are covered by [LICENSE.md](LICENSE.md); third-party component and font notices are bundled separately in `resources/Licenses/`.

## Development disclosure

AI tools were used only to assist productivity during development.
