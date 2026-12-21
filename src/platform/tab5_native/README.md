# M5Stack Tab5 — native PocketOS

The native target builds the same Core, SILK and launcher as the other
PocketOS targets. ESP-IDF 5.5.2 / FreeRTOS; no RAITH, Arduino, SDL or LVGL.
See [CONTROLS.md](../../../CONTROLS.md) for shared gestures and rotation.
The only public PlatformIO Tab5 target is `tab5`. The old Arduino targets are retired.

## Build and test

From the repository root, on Ubuntu with Python 3 and venv support
(`sudo apt install python3-venv` if missing):

```sh
sh build.sh tab5 pio-flash
```

This builds and uploads the native `tab5` environment, then opens the serial
monitor **only if upload succeeds**. Optionally add `--port /dev/ttyACM0`.
Use `pio-build`, `pio-upload`, `pio-monitor` or `pio-clean` in place of
`pio-flash` for the individual actions.

The wrapper uses the CI-qualified PlatformIO Core 6.1.18 in its own virtual
environment, package directory and build workspace under
`.pio/tab5-core-6.1.18/`. It leaves the global PlatformIO installation,
`~/.platformio`, other targets and old `.pio/build/tab5` intact. The first
run downloads the pinned Core and target dependencies; later runs reuse them.
A direct global `pio run -e tab5` is not isolated and may encounter the
SCons `ModuleNotFoundError: SCons.Tool.FortranCommon` observed with Core
6.2.0. If the private cache ever needs resetting, rename
`.pio/tab5-core-6.1.18` while no build is active, then rerun the wrapper.

The default camera-ppa-offline profile enables local hardware and avoids
starting the ESP32-C6 hosted radio. C6 radio remains an internal qualification
profile until compatible firmware is validated; the supported target does not
flash it. Other direct IDF configurations are internal qualification profiles,
not additional PlatformIO targets. The direct IDF project supports
`sh build.sh tab5 test` (host tests), `sh build.sh tab5 profiles` and
`sh build.sh tab5 matrix` (after exporting IDF 5.5.2).
USB host and RS485 are mutually exclusive. The Hardware app exercises
optional peripherals through the provider; System, Time, TODO, Alarm and
other enabled apps use the shared Core. RIDDIM stream/loop ABI is not yet
adapted to the native audio codec.

Use the documented 16 MB factory partition layout, back up existing flash
before changing layouts, and never format media on mount failure.
The latest RC4 device log demonstrates repeated frame presentation and
PPA rotation/fill/blit, plus LCD/touch/IMU/audio initialization; SD mount
timed out and camera ISP initialization reported an error. Radio was disabled.
This is not a full peripheral acceptance record.

## Acceptance

- Host tests verify all four rotation mappings and touch inverse, exact
  RGB565 damage, CPU fallback, and mock peripheral and app lifecycles.
- CI builds all seven direct IDF profiles and the PlatformIO default.
- On actual Tab5: confirm portrait up/down and both landscape directions,
  touch corners and SILK gestures, launcher and System, then exercise Hardware
  pages with applicable media and accessories. Only the owner performs
  physical verification.

## Native rendering performance

The Tab5 graphics, launcher and SILK sources are compiled with `-O3` (without
fast-math); all other sources retain their normal IDF optimization. Twelve
launcher icon masks, filtered glyphs and one complete RGB565 launcher layer
are cached in external RAM. The exact scene key includes orientation,
page, catalogue labels and accents, theme, touch press and keyboard focus.
SILK is rendered separately each frame; applications are still updated normally.

Portrait presents read the complete damaged row band directly from the
logical framebuffer, avoiding a staging copy. Rotated frames retain verified
PPA rotation and the CPU fallback. On-device `VIDEO` logs provide
`draw_us` and `blit_us`; `PRESENT` adds direct submissions and mean
preparation and panel submission times. These are measurements, not a
guaranteed frame rate.
