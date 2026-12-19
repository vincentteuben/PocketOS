# Clock

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Clock.h) · [Index](CONTRACTS.md)

## Contract

`get_time/set_time`, `get_date/set_date`, `get/set(DateTime)`, `now()` (UTC Unix seconds, -1 unavailable). Contract uses UTC Gregorian time.

## PocketOS support

DATETIME service publishes `hhmm`, `hhmmss`, `hour/minute/second` from RTC snapshot. TIME and Alarm/Clock/Stopwatch/Timer where compiled.

## Time app

The built-in **Time** launcher tile is a fullscreen 24-hour HH:MM clock. Pure black or white follows the active PocketOS theme; the clock uses a bold scalable outline centered in the complete framebuffer. Visible ink fits 90% of the width, constrained to 90% of the height for exceptionally wide displays. Seconds, titlebar, date and decorative controls are intentionally absent. Normal Silk HOME/quick settings still work. An unavailable or invalid RTC shows `--:--` rather than a fabricated time. TIME is enabled in the RTC-capable desktop, interactive web and Android profiles. Display-only profiles without a clock contract (including the current Tab5 and Cardputer profiles) do not advertise TIME. Hardware qualification remains separate from raster and CI tests.

## Clock source semantics
 Hosted Alarm uses local civil calendar snapshot; null uses UTC; Android uses local time while Activity resumed. RAITH title bar retains UTC. Legacy SDL2 supplies local time. No generic clock setter/atomic UTC date API verified. Alarm cannot wake sleeping/off hosts; no Android background alarms.

## Source

- [src/services/datetime.cpp](../src/services/datetime.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [CONTROLS.md](../CONTROLS.md)
- [src/platform/android/README.md](../src/platform/android/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
