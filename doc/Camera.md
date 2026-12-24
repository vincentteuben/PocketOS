# Camera

**Status:** Adapted native Tab5 provider; canonical RGB888 bridge pending · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Camera.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#camera)

## Contract

`get_resolution_x/y()`, `capture(uint8_t* pixels, uint32_t capacity)`; complete tightly packed RGB888 frame, nonblocking, capacity in bytes.

## PocketOS support

The native Tab5 Peripheral API exposes profile-dependent `CameraStart/Stop`, `CameraRead`, `CameraCapture` and `CameraPhotoInfo`. `CameraRead` returns a sequence and fixed 128×96 RGB565 preview, while still capture completes via a bounded SD file path. Check `HARDWARE` provider masks and the native result (`Busy`, `NotReady`, `Unsupported`, etc.). No generic canonical RGB888 caller-buffer capture/resolution adapter or camera VM opcode exists.

## Source

- [src/pocketos/peripheral.h](../src/pocketos/peripheral.h)
- [src/platform/tab5_native/main/extended.hpp](../src/platform/tab5_native/main/extended.hpp)
- [src/apps/hardware/hardware.cpp](../src/apps/hardware/hardware.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
