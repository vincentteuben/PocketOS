# Socket

**Status:** Contract only / not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Socket.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#socket)

## Contract

`open(TCP|UDP)`, `connect(handle,numeric_address,port)`, `read/write(...,transferred)`, `close(handle)`. Nonblocking; results Ok/WouldBlock/Closed/Error; handle 0 invalid.

## PocketOS support

No socket hooks in PocketOSPlatform or universal app socket API verified. HTTP bridge and browser online status are not TCP/UDP socket access; Radio/NEITH is separate.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
