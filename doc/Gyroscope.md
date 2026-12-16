# Gyroscope

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Gyroscope.h) · [Index](CONTRACTS.md)

## Contract

`get(float& x, float& y, float& z) const`; right-hand angular velocity in degrees/s; same device axes as Accelerometer.

## PocketOS support

Platform `gyro_x/y/z` in degrees/s, `imu_ready`; SENSORS `gx/gy/gz`, ORIENT and GYROACCEL. Legacy SDL2 simulated motion; browser motion when available; RAITH desktop physical sensor unavailable. No native Tab5/Android gyro qualification established. Do not assume sensor readiness.

## Source

- [src/drivers/sensors.cpp](../src/drivers/sensors.cpp)
- [src/services/orientation.cpp](../src/services/orientation.cpp)
- [src/platform/linux_sdl/platform_sdl.cpp](../src/platform/linux_sdl/platform_sdl.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
