# Reverb v1.1.5

## Steady FPS cap, new Shadow Mode, smoother Frame Extrapolation, and a full pause-screen icon kit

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
