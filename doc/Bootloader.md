# Bootloader

**Status:** Implemented on ATUM targets · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Bootloader.h) · [Index](CONTRACTS.md)

## Contract

`tx(byte)`, `rx(byte*)`, `capacity()`, `write(address,byte)`, `read(address,byte*)`, `boot(address,result*)`. Persistent byte storage; CRC32 validates image integrity, not authenticity; target-specific payload.

## PocketOS support

ATUM SPARK/FLAME/BURNER and WASM routes; hosted RAITH Linux/Windows use native ATUM v4 loader, validated host-linked trampoline and separate persistent boot image. Cardputer ADV ATUM route; Tab5 direct Arduino boot (no P4 ATUM loader). Android native PocketOS uses its Activity/native entry, not proof of ATUM boot. Boot storage is not the application filesystem. See [target matrix](TARGET_MATRIX.md).

## Source

- [src/platform/atum/README.md](../src/platform/atum/README.md)
- [src/platform/raith_linux/README.md](../src/platform/raith_linux/README.md)
- [src/platform/tab5/README.md](../src/platform/tab5/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
