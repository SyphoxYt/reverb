# Reverb v1.0.3

## Auto Deafen
- Send the configured deafen chord immediately from the fatal collision hook, on the same attempt that touches a spike or other fatal object.
- Keep this immediate reset independent of Noclip and the per-attempt counter, so neither can delay it until the retry.
- After a death clears an active Auto Deafen, suppress further triggers until the next attempt reset. Earlier contacts do not block activation before the configured threshold.

## Theme picker
- Type a letter while the Theme dropdown is open to jump to a matching theme. Repeating that letter cycles through the next matches; short multi-letter prefixes are supported.
- Added Neon Harbor, Frosted Berry, Canyon Flare, Deep Forest, Starship Blue, Ruby Circuit, Lavender Static, and Citrus Wave. Signal Tide remains the default and first theme.

## Compatibility
- Updated Reverb's menu and Life version labels to v1.0.3.
