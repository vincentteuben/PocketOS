# Memory

**Status:** Partial / telemetry · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Memory.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#memory)

## Contract

`get_total()`, `get_free()` return RAM in bytes.

## PocketOS support

Core memory and performance telemetry, RAM/PERF apps where compiled; desktop F6 shows process RSS/working set, not free system RAM. Native Tab5 publishes `SYSINFO/heap_total_bytes` and `heap_free_bytes` for allocatable 8-bit heap; unknown/out-of-int32-range is -1. OS state capacity/usage and framebuffer memory are distinct from system RAM. No universal 64-bit total/free RAM domain is established across targets.

## Source

- [src/pocketos/app.h](../src/pocketos/app.h)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/tab5/README.md](../src/platform/tab5/README.md)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
