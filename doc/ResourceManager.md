# ResourceManager

**Status:** Implemented, bounded · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/ResourceManager.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#resourcemanager)

## Contract

`const Resource* retrieve(uint32_t resource_id)` — non-const member in pinned contract. Returns nullptr on failure; manager owns immutable descriptor/payload until destruction; retrieval may block, serialize unless documented otherwise.

## PocketOS support

App API `context.retrieve_resource(id) const`; built-ins resolved first on all targets, extension callback optional. Hosted fixed 16-slot cache, 64 KiB payload budget, allowlisted P565 texture/binary paths; successful assets immutable, no hot reload; malformed/missing assets retryable. Tab5 SD read-only extension candidate. No arbitrary path in resource lookup. Do not free returned data. See [storage guide](FILESYSTEM_RESOURCES.md).

## Source

- [src/pocketos/app.h](../src/pocketos/app.h)
- [src/pocketos/resource.h](../src/pocketos/resource.h)
- [Filesystem and resource reference](FILESYSTEM_RESOURCES.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
