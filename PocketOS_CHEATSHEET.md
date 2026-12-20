# PocketOS 1.1.0 cheatsheet

## App contract

`PocketOSAppManifest` separates display name, app version, minimum OS,
required capabilities and optional capabilities. Capabilities describe needed
hardware semantics; `PocketOSPermission` controls guarded operations.

## Theme

Use `PocketOSThemeColor::Background`, `Surface`, `TextMuted`, `Text`, `Accent`
and `AccentBright` with `app.theme_color(...)`.

## Silk

Silk owns gestures, HOME, quick actions, notifications, transitions, press
feedback, smooth scrolling and rubber-band behavior. Disable it with
`POCKETOS_SILK_ENABLED=0` for a direct-render kiosk image.

## Core modes

- `OneTick`: render once, then stop.
- `SleepyCore`: bounded frame rate with idle delay.
- `NoBrakes`: render continuously for games and benchmarks.

## I/O and isolation

- `http_get` / `http_request`: requires network permission.
- `read_file` / `write_file`: requires matching storage permission.
- `publish` / `read_message`: requires shared-memory permission.
- `private_memory`: exactly 256 bytes per compiled app.
- `.pos`: unsigned graphics/GUI script package, maximum 768 bytes.

## Game API

Use `pocketos::game::World` for fixed-capacity entities, update it with delta
seconds, then call `world.render(app)`. Sprites use RGB565 color-key rendering.

## Build

```sh
sh build.sh test
sh build.sh desktop --no-run
sh build.sh release-host
```

Public API checksum: `381af168d95a`.
