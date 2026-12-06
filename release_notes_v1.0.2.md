# Reverb v1.0.2

## Interface polish
- Theme changes play a short accent sweep across open menu headers.
- Checkbox hover colors are unchanged; the settings triangle has a wider hit area and a visible gap.

## Auto Deafen and interface fixes
- Auto Deafen now honors its master toggle and restores audio state when disabled mid-level.
- Death Limit gates both normal and custom percentage triggers; attempts beyond the configured cap no longer activate Auto Deafen.
- Noclip requires Death Limit and uses its per-level failed-attempt count for the eligibility check.
- StartPos rules are required for both trigger paths while a StartPos is active, and the custom death-limited percentage cannot bypass a StartPos threshold.
- Font size now starts from the active theme, applies after editing by safely rebuilding the font atlas, and persists in the selected theme.
- The Cheat Indicator is orange when Noclip is active with zero failed attempts and red after a failed attempt.
- Translation validation now accepts punctuation such as semicolons in localized strings.

## Themes
- Added Amber Current, Arctic Signal, Rosewood Pulse, Verdant Circuit, and Solar Neon.
