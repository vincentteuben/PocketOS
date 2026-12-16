# Touch

**Status:** Implemented, single contact at OS boundary · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Touch.h) · [Index](CONTRACTS.md)

## Contract

`get(Contact* contacts, uint32_t capacity) const`; stable contact IDs until release; active contacts in display pixels, returns count copied.

## PocketOS support

Platform `touch_ready`, `touching`, `touch_x/y` represent one active contact; no universal multitouch IDs. Tab5 touch, Android logical mapping, SDL mouse and browser pointer. Silk tap/swipe threshold 35 logical pixels; current documented defaults swipe up HOME, down PULSE, horizontal HOME paging; in-app horizontal forwarded. App-specific drag and taps. See [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [CONTROLS.md](../CONTROLS.md)
- [src/platform/android/README.md](../src/platform/android/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
