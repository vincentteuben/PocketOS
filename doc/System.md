# System

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/System.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#system)

## Contract

`get_version()`, `reset()`, `shutdown()`; true means request accepted, may not return.

## PocketOS support

Core version and system info, platform init/update/shutdown/restart lifecycle; RAITH desktop F1 guest reboot, Escape on HOME exits host; Tab5/Cardputer restart uses ESP.restart; browser REBOOT host control; Android Activity lifecycle. Not a universal hardware shutdown/power-off guarantee. See [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/cardputer_adv/platform.cpp](../src/platform/cardputer_adv/platform.cpp)
- [src/platform/tab5/platform.cpp](../src/platform/tab5/platform.cpp)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
