# LightSensor

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/LightSensor.h) · [Index](CONTRACTS.md)

## Contract

`get(float& lux) const`; false when unavailable.

## PocketOS support

No ambient-light sensor field or callback in PocketOSPlatform. Display brightness control is not ambient light measurement.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
