# Graphical unit-test standard — Testnators style

Inspired by Vincent Teuben's original Testnators RGB565 framebuffer tests.
This standard applies to PocketOS graphical unit tests: core raster primitives,
images, fonts, app renderers, PocketGUI and presentation/scanout boundaries.

## Required for deterministic pixel behavior

1. **Arrange** a small local framebuffer using an explicit background. Use
   asymmetric geometry/colors when testing mapping, clipping or flips. Fix
   theme, time, data and animation state where applicable.
2. **Act** through the public operation under test.
3. **Assert** the complete expected framebuffer (not just painted pixels):
   unsigned RGB565 values, readable row-major literals, named colors.
   Include unchanged background and transparent/keyed pixels. Compare every
   pixel exactly where the contract is discrete, and preserve bounds/canaries
   plus separate damage/dirty-regions assertions where relevant.
4. The expected image must be authored from the intended behavior, not by
   calling the renderer or regenerating a baseline from that renderer.
   Keep the input fixture independent of the oracle when possible.

Example using the shared [fixture comparator](../tests/graphics_fixture.h):

```cpp
constexpr uint16_t BLACK=0x0000, WHITE=0xFFFF;
constexpr uint16_t expected[3*3]={
    BLACK, BLACK, BLACK,
    BLACK, WHITE, WHITE,
    BLACK, WHITE, WHITE
};
uint16_t pixels[3*3]={};
pocketos::Graphics g;
g.attach(pixels, 9, 3, 3);
g.clear(BLACK);
g.begin_frame();
g.fill_rect(1, 1, 2, 2, WHITE);
EXPECT_TRUE(graphics_test::matches_rgb565(pixels, 9, 3, 3, 3, expected));
```

The comparator checks the dimensions and capacities (in pixels, not bytes)
and reports the first offending coordinate with the expected and actual
unsigned RGB565 values. Expected data is tightly packed; actual row stride
may be larger. A full-size test array is preferred; a readable ASCII image
mapping to fixed RGB565 values or a simple independent mathematical reference
is also acceptable. Check guard words outside the visible surface and stride
padding separately if writing into them is forbidden.

Use one descriptively named scenario per primitive/contract when practical.
Cover normal rendering, edge clipping, transparencies, zero-sized/invalid
inputs and scaling/flipping when the feature supports them. For anti-aliasing,
include exact hand-computable coverage examples. Where a numerical tolerance
is genuinely needed, specify it in the test and justify why; do not hide
geometry or missing pixels behind a wide tolerance.

## Coverage layers — do not confuse them

- **Raster unit:** compare the complete logical RGB565 result of a small scene
  on the real graphics implementation. Canaries and sanitizers help detect
  memory errors.
- **Composition unit:** verify the complete deterministic drawing-recorder
  fixture for a small component, plus hitboxes, state and draw ordering.
  Recording doubles are not a substitute for the real font/circle/line
  rasterizer.
- **Properties and integration:** retain independent boundary, symmetry,
  metric, animation, timing, layout, transport and lifecycle checks for large
  scenes. Avoid enormous brittle literal images or hashes with no independent
  oracle. A forwarding check may compare a known renderer with its consumer
  (e.g. Time app → SILK), but is not a unit oracle for that renderer.
- **Physical acceptance:** exact host-side buffer and driver checks do not prove
  panel colors, physical scanout or refresh behavior on a device.

## Where to run

| Coverage | Source / runner |
| --- | --- |
| Core graphics, packed masks, glyphs, GUI, SILK, video forwarding | `tests/foundation/unit.cpp`, `sh build.sh fast` |
| Time and clock glyphs | `tests/time_display.cpp`, `tests/clock_outlines.cpp`, `sh build.sh fast` |
| PocketGUI composition and RIDDIM workspace | `tests/pocketgui_components.cpp`, `tests/pocketgui_riddim_workspace.cpp`, `sh build.sh fast` |
| Sanitized Foundation and PocketGUI | `sh tests/foundation/build.sh sanitize` |
| Target RGB565 wire ordering and rotation | `tests/cardputer_spectacle.cpp`, `tests/tab5_first_light.cpp`, respective target CI workflows |
| P565 resource conversion and hosted screenshot validation | `tests/test_ppm_to_p565.py`, `tests/test_host_screenshot.py`, respective target CI workflows |

The already exact resource conversion fixtures retain their complete-byte
assertions. Screenshot validation and animation/chapter distinction remain
integration/property tests, not hand-authored whole-screen golden images.

Fast is hardware-free and incremental; it is not the full launch/port suite.
The pinned ATUM, RAITH and contract revisions remain unchanged. This policy
governs their use inside PocketOS; separate upstream repositories require their
own reviewed changes.
