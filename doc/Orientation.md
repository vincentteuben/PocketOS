# Orientation

**Status:** Implemented, sensor support partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Orientation.h) · [Index](CONTRACTS.md)

## Contract

`get(Rotation&) const`; clockwise 0/90/180/270 relative to native position; false if sensor unavailable.

## PocketOS support

ORIENT service: `rotation`, `locked`, `landscape`, `portrait`, `roll`, `pitch`, `mode`, `detail`; automatic classification from accelerometer with hysteresis; VIDEO orientation callback. RAITH desktop F8 locks auto rotation and advances 90°; Tab5 remaps touch to logical rotation; Android surface/aspect adaptation. Display profile is short-edge based and invariant under width/height swap. Sensor-driven rotation depends on valid IMU.

## Source

- [src/services/orientation.cpp](../src/services/orientation.cpp)
- [src/pocketos/display_profile.h](../src/pocketos/display_profile.h)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
