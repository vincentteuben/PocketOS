# Accelerometer

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Accelerometer.h) · [Index](CONTRACTS.md)

## Contract

`bool get(float& x, float& y, float& z) const` — acceleration including gravity, m/s², +X right, +Y up, +Z out.

## PocketOS support

PocketOS platform snapshot: `imu_ready`, `accel_x/y/z` in **g**, not m/s². SENSORS publishes `ax/ay/az`; ORIENT derives roll/pitch; LEVEL and GYROACCEL consume motion. Convert g to m/s² (×9.80665) and normalize axes when bridging the contract. Legacy SDL2 simulates IMU with IJKL; interactive WASM accepts browser motion when available. RAITH desktop physical sensors offline; native Tab5/Android sensor qualification not established.

## Source

- [src/drivers/sensors.cpp](../src/drivers/sensors.cpp)
- [src/services/orientation.cpp](../src/services/orientation.cpp)
- [src/platform/linux_sdl/platform_sdl.cpp](../src/platform/linux_sdl/platform_sdl.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
