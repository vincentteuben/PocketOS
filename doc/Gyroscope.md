# Gyroscope

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Gyroscope.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#gyroscope)

## Contract

`get(float& x, float& y, float& z) const`; right-hand angular velocity in degrees/s; same device axes as Accelerometer.

## PocketOS support

Platform `gyro_x/y/z` in degrees/s, `imu_ready`; SENSORS `gx/gy/gz`, ORIENT and GYROACCEL. Legacy SDL2 simulated motion; browser motion when available; RAITH desktop physical sensor unavailable. Native Tab5 BMI270 source supplies gyro samples. Check `ORIENT/ready`; no hardware acceptance is inferred from this source path.

## Source

- [src/platform/tab5_native/main/platform.cpp](../src/platform/tab5_native/main/platform.cpp)
- [src/drivers/sensors.cpp](../src/drivers/sensors.cpp)
- [src/services/orientation.cpp](../src/services/orientation.cpp)
- [src/platform/linux_sdl/platform_sdl.cpp](../src/platform/linux_sdl/platform_sdl.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
