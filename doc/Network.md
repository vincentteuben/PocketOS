# Network

**Status:** Partial / target-dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Network.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#network)

## Contract

`is_connected()`, `get_ip_address(buffer, capacity)`, `connect(ssid,password)`, `disconnect()`. Connect true = request accepted, not connected.

## PocketOS support

NETWORK driver/service exposes readiness, scan request, scanning, count, RSSI and SSID; WASM `browser_online` is a hint, not association. The native Tab5 Peripheral API exposes `WifiJoin/Leave` and `Snapshot.wifi_online`/`ip`. The Core Bridge publishes `NETWORK/connection_known`, `connected` and `ip_address` only from a valid bounded native snapshot; unknown remains false/empty and `NETWORK/ready` only mirrors driver readiness. Check `connection_known` before reading the other values. Join accepted does not mean connected. No universal ABI join/leave exists and credentials must never be written to Registry or logs.

## Source

- [src/pocketos/peripheral.h](../src/pocketos/peripheral.h)
- [src/platform/tab5_native/main/extended.hpp](../src/platform/tab5_native/main/extended.hpp)
- [src/core/bridge.cpp](../src/core/bridge.cpp)
- [src/services/network.cpp](../src/services/network.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/raith_linux/README.md](../src/platform/raith_linux/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
