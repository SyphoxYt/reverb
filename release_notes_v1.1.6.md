# Reverb v1.1.6

## Gradient colors, updater, StartPos camera and FPS fixes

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
