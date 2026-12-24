# Bootloader

**Status:** Implemented on ATUM targets · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Bootloader.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#bootloader)

## Contract

`tx(byte)`, `rx(byte*)`, `capacity()`, `write(address,byte)`, `read(address,byte*)`, `boot(address,result*)`. Persistent byte storage; CRC32 validates image integrity, not authenticity; target-specific payload.

## PocketOS support

ATUM SPARK/FLAME/BURNER and WASM routes; hosted RAITH Linux/Windows use native ATUM v4 loader, validated host-linked trampoline and separate persistent boot image. Cardputer ADV ATUM route; Tab5 native ESP-IDF or legacy Arduino direct boot (not a P4 ATUM loader). Android native PocketOS uses its Activity/native entry, not proof of ATUM boot. Boot storage is not the application filesystem. See [target matrix](TARGET_MATRIX.md).

## Source

- [src/platform/atum/README.md](../src/platform/atum/README.md)
- [src/platform/raith_linux/README.md](../src/platform/raith_linux/README.md)
- [src/platform/tab5/README.md](../src/platform/tab5/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
