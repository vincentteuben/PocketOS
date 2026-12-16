# Camera

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Camera.h) · [Index](CONTRACTS.md)

## Contract

`get_resolution_x/y()`, `capture(uint8_t* pixels, uint32_t capacity)`; complete tightly packed RGB888 frame, nonblocking, capacity in bytes.

## PocketOS support

No camera callback or frame capture in PocketOSPlatform. No verified OS camera API; native camera hardware does not imply support.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
