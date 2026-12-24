# Gamepad

**Status:** Partial · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Gamepad.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#gamepad)

## Contract

`get(State&)`; 14 button bits A/B/X/Y, directions, shoulders, Start/Select, stick clicks; axes -32767..32767, triggers 0..65535.

## PocketOS support

RAITH desktop SDL3 gamepad left stick movement when keyboard axis zero, right stick look; semantic INPUT axes/actions consumed by games. NULL test injection, browser keyboard equivalents, legacy SDL2 keyboard/mouse. Not a complete raw Gamepad::State interface; full buttons/triggers not verified. See [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/services/input.cpp](../src/services/input.cpp)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
