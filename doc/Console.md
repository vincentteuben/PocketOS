# Console

**Status:** Implemented, adapted · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Console.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#console)

## Contract

`available()`, `read(void*, capacity)`, `write(const void*, size)`; nonblocking byte counts, UTF-8 convention.

## PocketOS support

CONSOLE command shell, serial output, app/service/driver controls, history and text submission. Native [Linux console](../src/platform/linux_console/README.md) runs without SDL or a framebuffer; its operator stream is separate from the VM-owned raw Console contract. RAITH desktop terminal stdin/stdout, F5 toggles CONSOLE; legacy SDL2 separate window; Tab5/Cardputer USB serial 115200 baud (printable ASCII, LF submit, Backspace/DEL); WASM console form; Android log output hooks, not a verified interactive byte stream. Platform transient text/events differ from raw contract. See [controls](../CONTROLS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/drivers/serial.cpp](../src/drivers/serial.cpp)
- [CONTROLS.md](../CONTROLS.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
