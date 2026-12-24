# Display

**Status:** Implemented, format/profile dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Display.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#display)

## Contract

`get_resolution_x/y()`, `get_pixel_format()`, `set_pixel/get_pixel`, `pixels()`, `fill_span/fill_rect/clear`. Contract formats BPP1/2/4/8, RGB565, RGB888, RGBA8888; packed MSB-first, multibyte big-endian.

## PocketOS support

Core renders native-endian RGB565; platform owns framebuffer and rectangular blit, converts to native panel format. PocketOS enum: None, Mono1, Gray2, RGB565, RGB888. BPP4/BPP8/RGBA8888 are contract formats, not verified OS scanout formats. Silk themes, adaptive tiles, text, orientation, optional brightness; F7 desktop lossless PNG and F10 host fullscreen. See tables below.

## UI profiles (short edge)

| Profile | Short edge (px) | Example | Titlebar | Fonts S/N/L | Tile | Icon | Gap | Radius |
| --- | ---: | --- | ---: | --- | ---: | ---: | ---: | ---: |
| XXS | ≤64 | 128×64 | 10 | 6/8/10 | 16 | 10 | 4 | 0 |
| XS | 65–159 | 240×135 | 18 | 8/10/14 | 40 | 26 | 6 | 6 |
| S | 160–319 | 320×240 | 24 | 10/12/18 | 56 | 36 | 8 | 8 |
| M | 320–599 | 800×480 | 32 | 12/16/24 | 96 | 62 | 12 | 16 |
| L | 600–899 | 1280×720 | 60 | 24/30/48 | 168 | 108 | 24 | 27 |
| XL | ≥900 | 1920×1080 | 48 | 20/24/40 | 144 | 92 | 20 | 24 |

Values are base tokens in logical pixels; Android launcher overrides tokens using a 720px short-edge baseline. XL tokens are currently smaller than L; this is the implementation, not a proposed redesign.

## Acceptance matrix

| Resolution | Native format | Buttons | Scope |
| --- | --- | ---: | --- |
| 128×64 | Mono1 | 2 | Reduced |
| 250×122 | Gray2 | 4 | Reduced |
| 160×128 | RGB565 | 2 | Full |
| 240×160 | RGB565 | 2 | Full |
| 320×240 | RGB565 | 2 | Full |
| 448×368 | RGB565 | 2 | Full |
| 800×480 | RGB565 | 8 | Full |
| 1280×800 | RGB888 | 32 | Full |

Scope means test configuration, not a passing result. Display matrix regression is open at the source baseline.

## Platform resolutions

| Target | Logical/native guest framebuffer |
| --- | --- |
| Legacy SDL2 | 368×448 (orientation-dependent) |
| Cardputer ADV | 240×135 RGB565 |
| ATUM / WASM | 800×480 RGB565 |
| Tab5 | 1280×720 RGB565; SPECTACLE can render 640×360 then 2× |
| RAITH Linux / Windows L | 1280×720 RGB565 |
| RAITH Linux / Windows XL | 1920×1080 RGB565, experimental |
| Android | Adaptive aspect, short edge ≤720; 16:9 = 1280×720, 20:9 = 1600×720 when clamped |

Width/height are supplied by the platform; arbitrary resolutions are not automatically qualified. Host resize/fullscreen does not necessarily resize the guest. Android scales the logical buffer to the actual surface and maps touch accordingly.

Core RGB565 framebuffer bytes = 2 × width × height (excluding scratch, rotation and double buffers): 240×135 = 64,800; 800×480 = 768,000; 1280×720 = 1,843,200; 1920×1080 = 4,147,200.

## Source

- [src/pocketos/display_profile.h](../src/pocketos/display_profile.h)
- [src/pocketos/platform.h](../src/pocketos/platform.h)
- [acceptance/display_acceptance.cpp](../acceptance/display_acceptance.cpp)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).
