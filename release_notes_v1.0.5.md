# Reverb v1.0.5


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

