# Random

**Status:** Contract only / OS bridge not verified · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Random.h) · [Index](CONTRACTS.md)

## Contract

`get()` returns uint32_t pseudorandom; `seed(uint32_t)`; not cryptographic.

## PocketOS support

No Random callback in PocketOSPlatform. Individual games may implement deterministic PRNGs; that is not a portable Random contract adapter. Do not use for secrets, tokens or cryptographic randomness.

## Source

- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
