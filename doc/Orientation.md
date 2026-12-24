# Orientation

**Status:** Implemented, sensor support partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Orientation.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#orientation)

## Contract

`get(Rotation&) const`; clockwise 0/90/180/270 relative to native position; false if sensor unavailable.

## PocketOS support

ORIENT service: `rotation`, `locked`, `landscape`, `portrait`, `roll`, `pitch`, `mode`, `detail`; automatic classification from accelerometer with hysteresis; VIDEO orientation callback. RAITH desktop F8 locks auto rotation and advances 90°; Tab5 remaps touch to logical rotation; Android surface/aspect adaptation. Display profile is short-edge based and invariant under width/height swap. Sensor-driven rotation depends on valid IMU.

## Source

- [src/services/orientation.cpp](../src/services/orientation.cpp)
- [src/pocketos/display_profile.h](../src/pocketos/display_profile.h)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
