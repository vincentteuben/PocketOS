# Random

**Status:** Native Core VM bridge · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Random.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#random)

## Contract

`get()` returns uint32_t pseudorandom; `seed(uint32_t)`; not cryptographic.

## PocketOS support

PVM1 IDs 72/73 implement an OS-scoped seeded deterministic 32-bit generator.
The get/seed route does not require a separate hardware callback. This is not a
cryptographic RNG; never use its output for secrets or authentication tokens.
See [wire layouts](VM_CONTRACT_OPERATIONS.md).

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Historical native source audit: `c729c6b`; current PVM1 updates above. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
