# Http

**Status:** Partial / target-dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Http.h) · [Index](CONTRACTS.md)

## Contract

`get(url,data,capacity,size,status,timeout_ms)`; bounded blocking HTTP(S) GET, status includes non-2xx, false on transport/timeout/capacity error.

## PocketOS support

PocketOS app `http_request` / `http_get` expose bounded text REST callback, HTTP status or negative transport error, NUL-terminated output. Legacy SDL2 and interactive WASM host bridge; browser requests subject to host/origin policy (DOMOTICA, APPSTORE test fixtures). RAITH hosted deliberately offline except test fixtures; Android/Tab5/Cardputer callback absent in inspected adapters. Not a general binary GET or verified TLS/socket API. Never infer network readiness from app launch.

## Source

- [src/pocketos/app.h](../src/pocketos/app.h)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/atum/interactive/host.js](../src/platform/atum/interactive/host.js)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
