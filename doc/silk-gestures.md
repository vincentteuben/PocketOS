# SILK gesture configuration / PULSE

The authoritative gesture map, defaults, runtime registry values, target-specific
controls and acceptance rules now live in [CONTROLS.md](../CONTROLS.md).
The former horizontal previous/next-app gesture defaults are retired.

## Titlebar visual refresh (2026-12-14)
Silk uses a 52-pixel bar filled with exactly the active theme's ThemeBackgroundLow, the same background slot used by the launcher. Text and status indicators use the active theme's foreground/muted/accent slots; the launcher crown retains its gold tint. No fixed dark override or separator. The centered application icon/name fits between the clock and unchanged status indicators. Titlebar toggle, fullscreen exclusion and gestures are unchanged. RIDDIM retains its dark workstation body independently of the global titlebar. Foundation regression covers light, dark, custom background colors, footprint and disabled behavior; visual/hardware qualification is separate.
