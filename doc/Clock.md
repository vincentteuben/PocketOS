# Clock

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Clock.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#clock)

## Contract

`get_time/set_time`, `get_date/set_date`, `get/set(DateTime)`, `now()` (UTC Unix seconds, -1 unavailable). Contract uses UTC Gregorian time.

## PocketOS support

DATETIME publishes time and calendar fields from the platform RTC snapshot. Check `ready` for valid time and `calendar_ready` for valid date; invalid calendar remains `calendar_day=-1`. Native Tab5 Peripheral API `ClockRead`/`ClockSet` returns/validates a full date/time and can set RTC. This is not proof of portable UTC semantics or atomic access to separate service keys. TIME and Alarm/Clock/Stopwatch/Timer are available where compiled.

## Time app

The built-in **Time** launcher tile is a fullscreen 24-hour HH:MM clock. Pure black or white follows the active PocketOS theme; the clock uses a bold scalable outline centered in the complete framebuffer. Visible ink fits 90% of the width, constrained to 90% of the height for exceptionally wide displays. Seconds, titlebar, date and decorative controls are intentionally absent. Normal Silk HOME/quick settings still work. An unavailable or invalid RTC shows `--:--` rather than a fabricated time. TIME is enabled in RTC-capable desktop, interactive web, Android and native Tab5 profiles. Legacy display-only Tab5/Cardputer profiles without a clock contract do not advertise TIME. Hardware qualification remains separate from raster and CI tests.

## Clock source semantics
 Hosted Alarm uses local civil calendar snapshot; null uses UTC; Android uses local time while Activity resumed. RAITH title bar retains UTC. Legacy SDL2 supplies local time. Native Tab5 ClockSet exists, but native UTC policy and a generic atomic UTC API are not established. Alarm cannot wake sleeping/off hosts; no Android background alarms.

## Source

- [src/pocketos/peripheral.h](../src/pocketos/peripheral.h)
- [src/platform/tab5_native/main/extended.hpp](../src/platform/tab5_native/main/extended.hpp)
- [src/services/datetime.cpp](../src/services/datetime.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [CONTROLS.md](../CONTROLS.md)
- [src/platform/android/README.md](../src/platform/android/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
