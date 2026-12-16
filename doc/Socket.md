# Socket

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Socket.h) · [Index](CONTRACTS.md)

## Contract

`open(TCP|UDP)`, `connect(handle,numeric_address,port)`, `read/write(...,transferred)`, `close(handle)`. Nonblocking; results Ok/WouldBlock/Closed/Error; handle 0 invalid.

## PocketOS support

No socket hooks in PocketOSPlatform or universal app socket API verified. HTTP bridge and browser online status are not TCP/UDP socket access; Radio/NEITH is separate.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
