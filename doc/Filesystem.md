# Filesystem

**Status:** Partial / hosted backend · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Filesystem.h) · [Index](CONTRACTS.md)

## Contract

`open(path, mode, File*&)`, `create/read/update/remove/get_size/rename/list`; UTF-8 root-relative slash paths. Read reports required capacity on BufferTooSmall; list callback names borrowed; open may return NotSupported.

## PocketOS support

RAITH hosted guest filesystem is bounded, persistent whole-image storage, separate from ATUM. PocketOS app API `read_file(path, output, capacity, size)`, `write_file(path, data, size)` plus scoped stream helper; full CRUD/list/rename are not exposed as universal application APIs. Android app-private atomic whole-file replacement; WASM guest storage; Tab5 SD mounted read-only candidate, no formatting/write/list. Legacy whole-file paths are not the scoped-stream security boundary. See [File](File.md), [storage guide](FILESYSTEM_RESOURCES.md).

## Source

- [src/pocketos/app.h](../src/pocketos/app.h)
- [src/pocketos/app_file.h](../src/pocketos/app_file.h)
- [Filesystem and resource reference](FILESYSTEM_RESOURCES.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
