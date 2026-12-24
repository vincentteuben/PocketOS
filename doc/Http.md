# Http

**Status:** Partial / target-dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Http.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#http)

## Contract

`get(url,data,capacity,size,status,timeout_ms)`; bounded blocking HTTP(S) GET, status includes non-2xx, false on transport/timeout/capacity error.

## PocketOS support

PocketOS app `http_request` / `http_get` expose bounded text REST callback, HTTP status or negative transport error, NUL-terminated output. Legacy SDL2 and interactive WASM host bridge; browser requests subject to host/origin policy (DOMOTICA, APPSTORE test fixtures). RAITH hosted deliberately offline except test fixtures; Native Tab5 implements a bounded ESP HTTP text bridge when Wi-Fi radio is ready and connected; other targets remain provider-dependent. Not a general binary GET or verified TLS/socket API. Never infer network readiness from app launch.

## Source

- [src/platform/tab5_native/main/extended.hpp](../src/platform/tab5_native/main/extended.hpp)
- [src/pocketos/app.h](../src/pocketos/app.h)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/atum/interactive/host.js](../src/platform/atum/interactive/host.js)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
