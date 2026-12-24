# File

**Status:** Implemented on hosted; limited SD · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/File.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#file)

## Contract

`read/write(data, size, transferred)`, `seek(offset)`, `tell/size(out)`, `flush()`, `close()`. Modes Read, ReadWrite, CreateNew, Truncate. Shared `Result` enum: Ok, NotFound, AlreadyExists, NoSpace, BufferTooSmall, InvalidArgument, AccessDenied, NotSupported, IoError.

## PocketOS support

C++ apps include `pocketos/app_file.h`; `pocket_os_open_file(context, relative_path, mode, file)` enforces permissions and `appdata/<APP-ID>/` scope. Hosted RAITH NULL/Linux/Windows guest disk streams; Native Tab5 SD/USB whole-file read/write does not implement storage_open; legacy Tab5 SD read-only candidate and other adapters may return NotSupported (Android/WASM whole-file hooks do not establish streaming). Caller owns handle: check close then delete before app exit/reset. Short reads/writes, EOF, seek ≤ EOF; no concurrent same-path handle/mutation on hosted backend. See [storage guide](FILESYSTEM_RESOURCES.md).

## Source

- [src/pocketos/app_file.h](../src/pocketos/app_file.h)
- [Filesystem and resource reference](FILESYSTEM_RESOURCES.md)
- [src/pocketos/platform.h](../src/pocketos/platform.h)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
