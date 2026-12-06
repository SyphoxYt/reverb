# Reverb v1.0.0

## Gameplay and end-screen polish
- Keep Deaths and Noclip accuracy below the Geometry Dash Time row, scaled to the game's UI.
- Add a gentle pulse to the Noclip accuracy row.
- Add optional Noclip activation at a chosen progress percentage, reset for each attempt.
- Add standalone Shadow Mode: hide level decoration, render objects and glow fully black, and set the background/ground to gray.

## Reliability and controls
- Preserve the native vertical design scale while applying stretched aspect presets across the full display.
- Restore the latest native design size and resolution policy when switching back to Default.
- Label Safe Mode popups as Reverb and use Reverb branding in label file dialogs while retaining the `.ecl` format.
- Make Reverb Life close through X, Escape, and Ctrl+N, including while minimized.
- Refresh extracted Qt runtime files whenever the mod version or bundled runtime archive changes.
- Automatically apply the standard tab layout once for this layout revision while retaining later manual panel placement.
- Apply particle category controls consistently, including uncategorized particle effects when every category is disabled.

## Reverb interface
- Add a native Reverb component style to the dropdown and panel layouts, with rounded switches, clearer settings controls, and a cyan-blue panel accent.
- Remove the unused alternate renderer and map older saved component-style values to the current Reverb appearance.
- Crop the Reverb icon artwork to fill Geode's square icon area more completely.
- Place Interface with Bypass and Screenshot with Creator in the default panel layout; apply the layout revision automatically on launch.
- Increase the bottom-right version mark and strengthen its text weight while retaining a low-opacity treatment.
- Populate the font selector from bundled fonts and user-installed TTF files.
- Make Rubik the default font and include Lato and Fira Sans with their OFL notices.
- Refresh blur targets at the display's drawable-pixel size when enabling blur or resizing the window.
- Restyle label settings and rebuild the legacy wave-trail stroke path with safer point filtering and bounded joins.
- Rename the project folder, icon, theme asset, and Life runtime archive for Reverb. Preserve the Geode ID and migrate existing Life preferences and career records.
