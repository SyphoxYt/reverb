# Reverb v1.0.7

Reverb is a Geometry Dash mod by Trampis. It brings gameplay and practice tools, level and creator utilities, replay recording, interface customization, and the Reverb Life activity dashboard into one menu. It supports Geometry Dash 2.2081 with Geode 5.11.2.

Website: [Reverb website](https://reverbb.pages.dev)

Bug reports: message **@tramp1s** on Discord.

## Features

- **Gameplay and practice:** Auto Deafen, Smart StartPos, optional Noclip activation by progress, death and accuracy limits, speed and timing tools, hitboxes, trajectories, player visuals, dual-player wave-trail colors with rainbow and animated two-color fade modes, independently configurable Player 1 and Player 2 glow with a sync option, configurable player-particle colors including rainbow mode, and a one-press action for Reverb controls mapped to Pointercrate-disallowed features.
- **Level and creator tools:** Layout Mode, standalone Shadow Mode, editor helpers, trigger/object utilities, playtest controls, music synchronization, and level presentation options.
- **Replay and run information:** input recording and playback, GDR-family files, session statistics, configurable labels with live scale/opacity layout updates, and run state displays.
- **Interface:** ImGui and Cocos layouts, search, animated theme changes, theme-picker keyboard navigation, a custom theme creator that immediately applies new palettes and saves their name, accent, and background colors, resolution-aware wide-screen panel sizing, automatic tab sorting after updates, expanded typed Mega Hack v9 settings import, settings export, selectable bundled or custom fonts, numeric drag controls, blur, and stretched-resolution modes.
- **Theme management and StartPos:** create, rename, recolor, and delete custom palettes from settings-only menu rows; optionally jump to StartPos slots 1–9 with number keys.
- **Reverb Life:** an in-game dashboard for playtime, levels, streaks, activity, records, themes, and local backups. Its Qt 6.8.3/QML runtime is bundled for Windows.

Gameplay-altering settings are optional. Check the rules of any leaderboard or event before submitting a run.

## Getting started

Press **Tab** to open the menu. Search for a feature by name or use **Auto Sort Tabs** to restore the default panel layout. In the Theme dropdown, type a theme's first letter to jump to it; repeat the letter to cycle through matches. Numeric fields support horizontal dragging and exact entry through Ctrl-click.

Open Reverb Life with **Ctrl+N** by default. Its close button, **X**, **Escape**, or **Ctrl+N** closes the dashboard. The Life shortcut can be changed in Keybinds. Rubik is the default menu font; Lato and Fira Sans are bundled alternatives alongside Poppins and Roboto. Custom TTF files in Reverb's `fonts` folder are also listed.

Noclip’s **Enable Noclip at Progress** option is off by default. Turn it on and set a percentage to keep normal collisions until that progress point on each attempt. Shadow Mode is a separate Level feature for reducing level decoration and simplifying the visual presentation. No Pulse includes an orb-size adjustment.

For Auto Deafen, set the deafen percentage and chord in its settings. Settings import and export are in the Reverb tab.

## Compatibility

- Geometry Dash **2.2081**
- Geode **5.11.2**
- Optional integrations: FFmpeg API, Globed, and CBF Extrapolate. Related features require a compatible version of the integration.
- Reverb Life currently runs on Windows.

## Credits and notices

Original Reverb contributions are covered by [LICENSE.md](LICENSE.md), with a copy bundled in the mod. Reverb also includes the SimplePatchLoader component under MIT, uses Qt 6.8.3 for Reverb Life, and bundles fonts under their respective Open Font Licenses. Their separate notices remain in `resources/Licenses/`.

See [changelog.md](changelog.md) for the v1 release changes.

The legacy wave-trail renderer uses Reverb's maintained stroke implementation. Enabling **Interface → Enable Blur** refreshes its screen-sized render targets and saves the setting.

## Development disclosure

AI tools were used only to assist productivity during development.
