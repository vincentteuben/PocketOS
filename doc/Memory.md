# Memory

**Status:** Partial / telemetry · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Memory.h) · [Index](CONTRACTS.md)

## Contract

`get_total()`, `get_free()` return RAM in bytes.

## PocketOS support

Core memory and performance telemetry, RAM/PERF apps where compiled; desktop F6 shows process RSS/working set, not free system RAM. Tab5 reports PSRAM and internal heap over serial; optional reserve_memory hook; app private memory is a separate 256-byte facility. No universal pair of contract-level total/free RAM readings established across targets.

## Source

- [src/pocketos/app.h](../src/pocketos/app.h)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/tab5/README.md](../src/platform/tab5/README.md)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
