# Timer

**Status:** Implemented, width adaptation · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Timer.h) · [Index](CONTRACTS.md)

## Contract

`uint64_t millis() const`, `uint64_t micros() const`; monotonic since startup, not calendar time.

## PocketOS support

Core uses platform millis/micros callbacks with uint32_t return values (host adapter narrows RAITH timer). Use wrap-safe unsigned elapsed arithmetic; 32-bit ms wraps ~49.7 days, µs ~71.6 min. Optional delay_ms; no wall-clock semantics. Alarm civil time is [Clock](Clock.md), not Timer.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/raith_null/main.cpp](../src/platform/raith_null/main.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
