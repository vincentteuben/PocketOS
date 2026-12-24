# Timer

**Status:** Optional exact 64-bit provider; legacy 32-bit API preserved · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Timer.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#timer)

## Contract

`uint64_t millis() const`, `uint64_t micros() const`; monotonic since startup, not calendar time.

## PocketOS support

`PocketOSAppContext::millis64(uint64_t&)` and `micros64(uint64_t&)` return false if no exact provider exists. The append-only, size-gated System ABI uses status plus uint64_t out pointer. The optional `PocketOSPlatform::monotonic_micros` is implemented on native Tab5, SDL2, RAITH desktop/null and Android; millis64 divides that reading by 1000. PVM1 `SYS_TIME64` (0x12) returns uint64_t little-endian on success; missing provider is capability-missing, not a fabricated extended clock. Legacy uint32_t methods remain unchanged and use wrap-safe modular arithmetic (~49.7 days ms / ~71.6 min µs). `SYSINFO/uptime_ms` remains signed 32-bit telemetry. Alarm civil time is [Clock](Clock.md), not Timer.

## Source

- [src/abi/application.h](../src/abi/application.h)
- [src/runtime/application_abi.cpp](../src/runtime/application_abi.cpp)
- [src/vm/vm.cpp](../src/vm/vm.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/raith_null/main.cpp](../src/platform/raith_null/main.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
