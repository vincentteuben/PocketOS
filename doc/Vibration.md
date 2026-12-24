# Vibration

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Vibration.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#vibration)

## Contract

`start(strength,duration_ms)`, `stop()`; strength 0–100, replaces effect, zero stops, nonblocking.

## PocketOS support

No vibration hook or haptic app API in PocketOSPlatform. Android haptic capability not inferred from device hardware.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
