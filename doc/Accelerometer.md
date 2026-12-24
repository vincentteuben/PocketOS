# Accelerometer

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Accelerometer.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#accelerometer)

## Contract

`bool get(float& x, float& y, float& z) const` — acceleration including gravity, m/s², +X right, +Y up, +Z out.

## PocketOS support

PocketOS platform snapshot uses `imu_ready` and `accel_x/y/z` in **g**; the legacy driver and service `ax/ay/az` remain unchanged. `ORIENT/ax_mps2`, `ay_mps2`, `az_mps2` publish m/s² by converting g (×9.80665). Check `ORIENT/ready` and normalize provider axes; individual Registry values are not an atomic triple. Native Tab5 BMI270 populates motion data, legacy SDL2 simulates it and interactive WASM accepts browser motion when available. Physical sensor qualification remains target-specific.

## Source

- [src/platform/tab5_native/main/platform.cpp](../src/platform/tab5_native/main/platform.cpp)
- [src/drivers/sensors.cpp](../src/drivers/sensors.cpp)
- [src/services/orientation.cpp](../src/services/orientation.cpp)
- [src/platform/linux_sdl/platform_sdl.cpp](../src/platform/linux_sdl/platform_sdl.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
