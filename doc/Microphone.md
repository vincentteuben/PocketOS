# Microphone

**Status:** Adapted level and native capture; no canonical 44.1 kHz read queue · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Microphone.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#microphone)

## Contract

PCM16 signed mono, 44,100 Hz; `available()`, `read(samples, capacity)`, sample counts not bytes; nonblocking.

## PocketOS support

`AUDIO/mic_level` exposes normalized level, not sample count or proof of active capture. On capable native/host targets `capture_pcm` can deliver callback samples; native Tab5 Peripheral API supports permissioned `PcmStart/Read/Stop` at 16 kHz in bounded blocks. Actual sample rate and channel layout need conversion to canonical mono 44.1 kHz. No universally available `available()` count, `read(samples,capacity)` app API or VM microphone opcode exists.

## Source

- [src/pocketos/peripheral.h](../src/pocketos/peripheral.h)
- [src/platform/tab5_native/main/extended.hpp](../src/platform/tab5_native/main/extended.hpp)
- [src/core/context.cpp](../src/core/context.cpp)
- [src/platform/linux_sdl/platform_sdl.cpp](../src/platform/linux_sdl/platform_sdl.cpp)
- [src/platform/raith_null/main.cpp](../src/platform/raith_null/main.cpp)
- [src/services/audio.cpp](../src/services/audio.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
