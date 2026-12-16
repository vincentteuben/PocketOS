# GPIO

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/GPIO.h) · [Index](CONTRACTS.md)

## Contract

`set_mode(pin, Mode)`, `digital_read(pin, bool&)`, `digital_write(pin,bool)`, `analog_read(pin,mV&)`. Input, Output, InputPullUp, InputPullDown.

## PocketOS support

No generic GPIO or ADC callback in PocketOSPlatform; RAITH desktop explicitly unavailable. Hardware drivers may use pins internally, not an app GPIO capability. Pin numbering is platform-defined.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/raith_linux/README.md](../src/platform/raith_linux/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
