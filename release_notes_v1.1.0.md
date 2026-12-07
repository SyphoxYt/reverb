# Reverb v1.1.0

## Labels and viewport support

- Absolute label positions now recalculate against the live Geometry Dash viewport, including when a display mode or resolution changes while a level is open.
- Label alignment containers resize with the active design size, improving placement on ultrawide and super-resolution displays.
- Cheat Indicator scaling now updates its layout bounds directly; removed the compressed-height adjustment that could make the indicator disappear or collapse spacing during scale edits.
- The FPS label’s existing text editor can remove the `FPS:` prefix without changing the label scale.
- Added image labels: choose a PNG/JPEG from the computer, keep a persistent copy in Reverb’s data folder, and adjust size, opacity, and rounded corners from its settings.

## Player visuals

- Added a standalone No Portal Circle control for the inner circle drawn when a portal changes the player’s mode.
- No Pulse orb size now defaults to 0.5x and supports values down to 0.01x.
- Custom Particle Color now has Solid, Two-Color Fade, and Rainbow modes with adjustable colors and animation speed.
- Solid Wave Trail now follows its saved toggle state during trail setup, game-mode changes, and live updates, including dual-player play.

## Particle and performance work

- Added individual No Particles controls for boost, bubble, bump, burst, chest, coin, dash, destroy, drag, end portal, explode, fireball, firework, glitter, key, land, portal, ring, ship drag, speed, star, and swing burst effect families.
- Particle groups are refreshed only when settings change or on a short interval, rather than traversed on every simulation update. Existing visibility is restored when the master switch is turned off.
- Added human-readable English names for all individual particle effect controls instead of exposing internal setting keys in the menu.
- Frame Extrapolation now rejects invalid or long frame deltas, clears stale velocity after discontinuities, avoids backward visual prediction, and limits invalid simulation-step counts. It remains a render-only predictor and does not alter collision positions.

## Compatibility note

No Particles effect-family controls match particle group and particle-list names exposed by Geometry Dash. Some game effects use unnamed or differently named emitters and may remain governed by the broad category controls.
