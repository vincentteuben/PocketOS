# Keyboard

**Status:** Partial / semantic adapter · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Keyboard.h) · [Index](CONTRACTS.md)

## Contract

`is_down(uint16_t key) const`, `read(Event&)`; USB HID usage IDs, ordered press/release events.

## PocketOS support

PocketOS maps native keys to INPUT movement, action counters, shell navigation and console text. RAITH desktop arrows, Space, Enter, Escape, F1–F10; Cardputer ADV raw key IDs and focus/page navigation; browser WASD/IJKL and actions; legacy SDL2 keyboard; Android optional virtual text keyboard support must be qualified. Not a universal raw HID queue. See [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/services/input.cpp](../src/services/input.cpp)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
