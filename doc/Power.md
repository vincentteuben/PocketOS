# Power

**Status:** Partial / target-dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Power.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#power)

## Contract

`get_battery_percent(uint8_t&)`, `is_charging()`, `is_external_power()`; unavailable battery must not be reported as a real zero.

## PocketOS support

POWER service exposes percent, mV, charging, USB/source and managed mode on applicable targets. Browser power path publishes readiness and percent/charging when supplied by host; no battery means unavailable. Physical battery telemetry not verified for all platforms; hosted desktop not a real battery sensor. Current foundation/WASM regressions remain separate.

## Source

- [src/services/power.cpp](../src/services/power.cpp)
- [src/drivers/sensors.cpp](../src/drivers/sensors.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
