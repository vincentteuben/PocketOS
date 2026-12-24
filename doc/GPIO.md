# GPIO

**Status:** Restricted native Tab5 expansion-pin adapter; generic contract pending · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/GPIO.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#gpio)

## Contract

`set_mode(pin, Mode)`, `digital_read(pin, bool&)`, `digital_write(pin,bool)`, `analog_read(pin,mV&)`. Input, Output, InputPullUp, InputPullDown.

## PocketOS support

The native Tab5 provider exposes `ExpansionPinRead/Write` for permitted connector pins only, with validated pin/level and denials for reserved pins. This is not a generic GPIO set-mode or ADC API. No generic arbitrary SoC pin access or analog millivolts route exists; no VM GPIO opcode. Check `HARDWARE` masks and provider result.

## Source

- [src/pocketos/peripheral.h](../src/pocketos/peripheral.h)
- [src/platform/tab5_native/main/extended.hpp](../src/platform/tab5_native/main/extended.hpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/raith_linux/README.md](../src/platform/raith_linux/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
