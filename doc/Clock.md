# Clock

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Clock.h) · [Index](CONTRACTS.md)

## Contract

`get_time/set_time`, `get_date/set_date`, `get/set(DateTime)`, `now()` (UTC Unix seconds, -1 unavailable). Contract uses UTC Gregorian time.

## PocketOS support

DATETIME service publishes `hhmm`, `hhmmss`, `hour/minute/second` from RTC snapshot. TIME and Alarm/Clock/Stopwatch/Timer where compiled. Hosted Alarm uses local civil calendar snapshot; null uses UTC; Android uses local time while Activity resumed. RAITH title bar retains UTC. Legacy SDL2 supplies local time. No generic clock setter/atomic UTC date API verified. Alarm cannot wake sleeping/off hosts; no Android background alarms.

## Source

- [src/services/datetime.cpp](../src/services/datetime.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [CONTROLS.md](../CONTROLS.md)
- [src/platform/android/README.md](../src/platform/android/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
