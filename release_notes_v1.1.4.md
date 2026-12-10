# Reverb v1.1.4

## Smoother gameplay, Frame Extrapolation rework, and complete settings sharing

### Added
- **Reverb Life:** a Today card (today's playtime vs your usual day, attempts, deaths, survival, this week vs last), a Career Rank with levels and tiers from Rookie to Legend, and a greeting with a clock.
- An animated version watermark that slides and fades in with the menu and out when it closes.
- **No Wave Trail Pulse** in Custom Wave Trail settings: a fixed-width wave trail that ignores the music. Works with Scale, Legacy Wave Trail, and Level → No Pulse.
- Settings exports now include your custom themes.
- Reverb Life remembers whether it was maximized.

### Reworked
- **Panel layout redesign:** new header with close button and version, a smoother navigation rail, a titled content area, and better proportions on ultrawide screens.
- **Frame Extrapolation** predicts at draw time: the player, camera, ground, middleground, and background are drawn where they will be when the frame is shown, then restored, so physics never sees the prediction. The old version moved only the icon and left the camera stepping in tick-sized jumps, which looked like random speed changes.
- **Settings import** now makes your settings match the file exactly, including which modules are on, keybinds, labels, the theme, and custom themes. Window positions and internal upgrade markers stay local, and mistyped values are ignored instead of breaking features.
- **Settings export** leaves out computer-specific data and records the Reverb version it came from.

### Fixed
- Themes flickering and stuttering when picked (they now only change colors, not your scale or font).
- Panel layout drifting while dragging, dragging from the close button, and content not fading with the panel.
- Settings popups (like Status label settings) sticking to the screen edge when the menu closes.
- The gap between the Cheat Indicator and the labels below it at larger sizes (seen on 2560×1080); the indicator stays at the top of the screen.
- Stretched Resolution glitching at the start of attempts and after resuming.
- Settings falling back to 0 instead of their default after being removed.
- Lag after opening and closing Reverb Life (background data reloads, looping animations, and the background blur kept running while it was closed).
- Blur, cursor, and menu input staying active after closing Reverb Life with X, Escape, or its close animation.
- Reverb Life not remembering its position and size (it was being overwritten by a startup resize).
- An old Reverb Life runtime could keep running after an update.
- Icon colors changed from the pause menu reverting after one attempt.
- Custom Particle Color only recoloring 4 of the player's 11 particle emitters; ground dust, ship/UFO fire, robot boost, and landing particles are now included.
- Custom Particle Color settings showing raw setting names.
- Cheat Indicator disappearing or jumping after changing its scale.
- Settings import (and the first-launch Mega Hack / Eclipse import) turning modules on in the background and causing lag.

### Performance
- Number settings are cached, removing a full settings-list search from every per-frame read.
- Reverb Life no longer re-renders every frame while open when nothing is changing.
- Custom Particle Color's per-particle hook only runs while the feature is on.
- Reverb Life saves at respawn instead of rebuilding its save every 12 seconds mid-run.
- Labels skip variable updates when only the Cheat Indicator is shown and refresh level info at 4 Hz.
