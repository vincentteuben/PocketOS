# Network

**Status:** Partial / target-dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Network.h) · [Index](CONTRACTS.md)

## Contract

`is_connected()`, `get_ip_address(buffer, capacity)`, `connect(ssid,password)`, `disconnect()`. Connect true = request accepted, not connected.

## PocketOS support

NETWORK driver/service exposes readiness, scan request, scanning, count, RSSI, SSID; WASM browser online flag and HTTP bridge. Legacy SDL2 and test fixtures are not proof of Wi-Fi association. RAITH hosted network deliberately offline; Android/Tab5/Cardputer current inspected adapters lack connection/scan hooks. No universal Wi-Fi connect/disconnect/IP address API; Radio/NEITH independent projects not included.

## Source

- [src/services/network.cpp](../src/services/network.cpp)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [src/platform/raith_linux/README.md](../src/platform/raith_linux/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
