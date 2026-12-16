# Console

**Status:** Implemented, adapted · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Console.h) · [Index](CONTRACTS.md)

## Contract

`available()`, `read(void*, capacity)`, `write(const void*, size)`; nonblocking byte counts, UTF-8 convention.

## PocketOS support

CONSOLE command shell, serial output, app/service/driver controls, history and text submission. RAITH desktop terminal stdin/stdout, F5 toggles CONSOLE; legacy SDL2 separate window; Tab5/Cardputer USB serial 115200 baud (printable ASCII, LF submit, Backspace/DEL); WASM console form; Android log output hooks, not a verified interactive byte stream. Platform transient text/events differ from raw contract. See [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/drivers/serial.cpp](../src/drivers/serial.cpp)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
