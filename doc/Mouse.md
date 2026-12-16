# Mouse

**Status:** Partial / touch translation · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Mouse.h) · [Index](CONTRACTS.md)

## Contract

`get(State&)`; absolute display-pixel x/y and button bitmask Left=1 Right=2 Middle=4.

## PocketOS support

Desktop SDL2/SDL3 left pointer maps to logical touch; SDL2 right drag maps to relative look, right click secondary. Browser pointer maps to guest canvas. Shell consumes tap/swipe; no general raw three-button state API verified. See [Touch](Touch.md) and [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
