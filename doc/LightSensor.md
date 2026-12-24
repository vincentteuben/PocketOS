# LightSensor

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/LightSensor.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#lightsensor)

## Contract

`get(float& lux) const`; false when unavailable.

## PocketOS support

No ambient-light sensor field or callback in PocketOSPlatform. Display brightness control is not ambient light measurement.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
