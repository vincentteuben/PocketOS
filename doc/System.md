# System

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/System.h) · [Index](CONTRACTS.md)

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
