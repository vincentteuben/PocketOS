# Filesystem

**Status:** Scoped stream and optional exact backend · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Filesystem.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#filesystem)

## Contract

`open(path, mode, File*&)`, `create/read/update/remove/get_size/rename/list`; UTF-8 root-relative slash paths. Read reports required capacity on BufferTooSmall; list callback names borrowed; open may return NotSupported.

## PocketOS support

PVM1 IDs 41–48 enforce app scope, native storage permissions and File::Result.
Filesystem.update requires an explicitly safe atomic replacement provider; Linux
RAM and RAITH's pinned image/RAM backends preserve old data on reported failure.
A stream-only backend returns CAPABILITY_MISSING without truncation. No
universal power-loss guarantee is implied. See [wire layouts](VM_CONTRACT_OPERATIONS.md).

### Legacy/native context (historical audit)

RAITH hosted guest filesystem is bounded, persistent whole-image storage, separate from ATUM. PocketOS app API `read_file(path, output, capacity, size)`, `write_file(path, data, size)` plus scoped stream helper; full CRUD/list/rename are not exposed as universal application APIs. Android app-private atomic whole-file replacement; WASM guest storage; Native Tab5 provides whole-file reads/writes within dedicated mounted SD/USB folders; legacy Tab5 SD read-only candidate, no universal formatting/list/rename/remove app API. Legacy whole-file paths are not the scoped-stream security boundary. See [File](File.md), [storage guide](FILESYSTEM_RESOURCES.md).

## Source

- [src/platform/tab5_native/main/platform.cpp](../src/platform/tab5_native/main/platform.cpp)
- [src/pocketos/app.h](../src/pocketos/app.h)
- [src/pocketos/app_file.h](../src/pocketos/app_file.h)
- [Filesystem and resource reference](FILESYSTEM_RESOURCES.md)

Historical native source audit: `c729c6b`; current PVM1 updates above. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
