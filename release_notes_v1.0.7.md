# Reverb v1.0.7

## Added
- Custom Glow with separate Player 1 and Player 2 solid, fade, and rainbow controls, optional sync, and width/layer/spread/opacity settings.
- Orb-size adjustment inside No Pulse settings, defaulting to the original size.

## Changed
- Creating a custom theme applies and saves it immediately; the row is labeled Custom Themes.
- Mega Hack v9 import reads the selected profile and a broader set of supported typed settings, including toggles, decimals, integers, and text.
- Removed the separate No Wave Pulse option from Cosmetic.

## Fixed
- Corrected imported Mega Hack speed scaling and made import reject values whose types do not match Reverb settings.
- Bounded Custom Glow's rendering work and skipped unrelated polygon shapes.

Discord's supported public interface does not allow Reverb to toggle Streamer Mode at a game percentage. Discord's own automatic behavior is tied to OBS/XSplit detection.