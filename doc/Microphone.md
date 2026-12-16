# Microphone

**Status:** Partial / level only · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Microphone.h) · [Index](CONTRACTS.md)

## Contract

PCM16 signed mono, 44,100 Hz; `available()`, `read(samples, capacity)`, sample counts not bytes; nonblocking.

## PocketOS support

PocketOS platform snapshot has `microphone_level`, AUDIO service `mic_level`. Legacy SDL2 dequeues capture samples to compute a level; hosted RAITH adapter reads a sample block for telemetry but physical RAITH desktop microphone is documented unavailable. No general app PCM capture stream or Android microphone permission/capture path verified.

## Source

- [src/platform/linux_sdl/platform_sdl.cpp](../src/platform/linux_sdl/platform_sdl.cpp)
- [src/platform/raith_null/main.cpp](../src/platform/raith_null/main.cpp)
- [src/services/audio.cpp](../src/services/audio.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
