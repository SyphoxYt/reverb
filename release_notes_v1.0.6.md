# Reverb v1.0.6

## Added
- Optional Smart StartPos quick switching with number keys 1 through 9.
- Settings-only Custom Theme and Manage Themes rows.

## Fixed
- Custom theme listing and translated editor fields.
- Noclip end-screen label overlap and scaling; labels now use live bounds without shifting Geometry Dash's rows.
- Version labels in the Reverb menu and Reverb Life.

## Performance review
The supplied configuration has 320 FPS bypass enabled; Shadow Mode and frame extrapolation are disabled, and Custom Wave Trail is configured. A settings export cannot establish the cause of a measured frame-rate drop, so no speculative timing-hook changes were made.
