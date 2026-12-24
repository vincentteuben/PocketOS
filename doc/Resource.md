# Resource

**Status:** Implemented · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Resource.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#resource)

## Contract

`Resource { uint32_t id; Type type; uint32_t size; const void* data; }`. Type: Binary=0, Image=1, Texture=2, Vector=3, Font=4, Audio=5, Text=6.

## PocketOS support

Built-in immutable crown (1), small font (2), normal font (3), boot sound (4), semantic icons (0x1000 + icon index). Payloads can be process-local PocketOSImage/Font/AudioClip descriptors rather than serialized asset bytes. Hosted optional ExternalTexture 0x10000 (P565) and ExternalBinary 0x10001; other external types not established. Mask surfaces 1/2/4/8bpp and RGB565. See [ResourceManager](ResourceManager.md) and [storage guide](FILESYSTEM_RESOURCES.md).

## Source

- [src/pocketos/resource.h](../src/pocketos/resource.h)
- [src/pocketos/resource_ids.h](../src/pocketos/resource_ids.h)
- [Filesystem and resource reference](FILESYSTEM_RESOURCES.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
