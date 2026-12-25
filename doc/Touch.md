# Touch

**Status:** Semantic events plus optional contact provider · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Touch.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#touch)

## Contract

`get(Contact* contacts, uint32_t capacity) const`; stable contact IDs until release; active contacts in display pixels, returns count copied.

## PocketOS support

PVM1 ID 85 is the optional raw Touch.get contact provider (stable IDs);
EVENT_GET separately exposes routed native event type, coordinates, deltas and
duration, as 32-bit words. No raw contact provider is required for semantic
Event delivery. This is not a universal multitouch promise. See [VM instructions](VM_INSTRUCTIONS.md).

### Legacy/native context (historical audit)

Platform `touch_ready`, `touching`, `touch_x/y` represent one active contact; no universal multitouch IDs. Tab5 touch, Android logical mapping, SDL mouse and browser pointer. Silk tap/swipe threshold 35 logical pixels; current documented defaults swipe up from bottom 10% HOME, down from top 10% PULSE, interior vertical swipes forwarded to apps, horizontal HOME paging; in-app horizontal forwarded. App-specific drag and taps. See [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [CONTROLS.md](../CONTROLS.md)
- [src/platform/android/README.md](../src/platform/android/README.md)

Historical native source audit: `c729c6b`; current PVM1 updates above. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
