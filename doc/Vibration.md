# Vibration

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Vibration.h) · [Index](CONTRACTS.md)

## Contract

`start(strength,duration_ms)`, `stop()`; strength 0–100, replaces effect, zero stops, nonblocking.

## PocketOS support

No vibration hook or haptic app API in PocketOSPlatform. Android haptic capability not inferred from device hardware.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
