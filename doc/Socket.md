# Socket

**Status:** Optional exact backend; RAITH NULL loopback · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Socket.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#socket)

## Contract

`open(TCP|UDP)`, `connect(handle,numeric_address,port)`, `read/write(...,transferred)`, `close(handle)`. Nonblocking; results Ok/WouldBlock/Closed/Error; handle 0 invalid.

## PocketOS support

PVM1 IDs 75–79 provide the frozen Socket wire operations through an optional
exact provider with Network permission. A token is scoped to one VM; no raw
native handle is exposed. RAITH NULL tests real guest loopback in its simulated
provider, not physical networking. Other targets may report CAPABILITY_MISSING.
See [wire layouts](VM_CONTRACT_OPERATIONS.md) and [target evidence](VM_TARGET_CAPABILITIES.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Historical native source audit: `c729c6b`; current PVM1 updates above. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
