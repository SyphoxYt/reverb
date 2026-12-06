# Reverb v1.0.1

## Menu organization
- Place Auto Deafen's chord display and Record Deafen Keys directly below Auto Deafen, in that order.
- Place Hitboxes on Death directly below Show Hitboxes, with Only Show Death Object nested beneath it.
- Add a Noclip Limits row below Noclip for Accuracy Limit and Death Limit; previously enabled limits remain enabled.
- Keep Click Between Steps under Click Between Frames and remove the duplicate standalone Click on Steps row.
- Keep Shuffle Pitches as a separate row directly below Pitch Shift.
- Add five palettes: Coral Circuit, Blue Hour, Copper Leaf, Violet Static, and Graphite Gold.
- Add five more palettes: Neon Orchard, Tidal Ember, Obsidian Bloom, Polar Circuit, and Solar Iris.
- Place end-screen Deaths and Noclip statistics below Geometry Dash's Time row and match its live scale.
- Refresh Practice Music Sync on each retry so changes made in a level apply on the next attempt.
- Apply Cheat Indicator setting changes immediately during gameplay.
- Preserve the parent/child row order on first launch and when Auto Sort runs.

## Shadow Mode performance
- Avoid repeating a full object-child traversal when Geometry Dash adds an object's glow. Shadow Mode now applies its existing black tint directly to that glow sprite, preserving the current decoration visibility and gameplay-object appearance rules.

This update keeps the existing Reverb mod ID and v1 release line so Geode can offer it as an update.
