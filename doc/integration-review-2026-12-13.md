# PocketOS — integration reconnaissance, 2026-12-13

Original source archive: pocketos-master (1).zip (historical full source).
Current main before review: 348f64174d22c3d6c9436c4a17ebc24c221b49e5; restored Linux/SDL2-only baseline.
The original archive has additional targets, tests and tooling that main intentionally omits.
The following local measurements are from the ORIGINAL archive, not a CI claim for main.

## Bob / Jan — evidence
- Original unit executable: 71 tests, 2557 assertions, 0 failures.
- Original optimized performance target: PASS, 31 benchmarks, clang++ -O2.
- Original 800x480 PPM target: PASS, exact golden SHA-256:
  52223a10b571d166357a29513dc833dd0cbf476f6881238ccd7a0f578036fe0b.
- Original throughput (calls/s, existing small benchmark workloads): pixel 147856080; line 6306661.5; rect 24332062; fill_rect 5711566; circle 5121639; fill_circle 2496255.5; triangle 3521126.75; fill_triangle 2579737.5. Diagnostic only; not full-screen throughput.
- No current-main SDL execution, cross-engine comparative benchmark or hardware verification performed.

## ATUM — candidate, not qualified for PocketOS
ATUM main 4892f7fa0c927e933148eaf86b6be623a5d367bf has a six-operation Bootloader ABI, persistent storage, target-specific validated executable payloads; POSIX loader maps payload bytes and calls the entry point. The current SDL PocketOS executable is not thereby an ATUM payload. First qualify a native target-specific bootstrap with explicit lifecycle/entry ABI, platform services, sufficient memory and display acceptance. CRC32 is corruption detection, not authenticity.

## RASTA — candidate, no speed winner
RASTA main 86daf3bb560a140d28d7d717f4df7736856badf9. Existing PocketOS has direct RGB565 stores, bulk fills, damage tracking and bitmap resources. RASTA uses virtual Display operations and optional accelerated spans. RASTA supports RGB565 but requires big-endian byte layout for pixels(); original PocketOS uses native uint16_t storage. A zero-copy pointer cast violates that contract on little-endian hosts. Do not silently change the contract. Measure identical RGB565 geometry, clipping, bulk operations and framebuffer work, then separately measure damage/present. No replacement until golden acceptance.

## KEHMRA — additive candidate
KEHMRA main 97ccf260d8f4c56342f324e3c6e1ab9e9d892f79 supports SVG/path/AA and vector text, requires RGBA8888. Original Core graphics is a raster primitive and bitmap renderer; no like-for-like SVG engine was identified in core/graphics.cpp. Full 800x480 RGBA buffer is 1,536,000 bytes vs 768,000 RGB565; conversion and blending costs matter. Use a bounded offscreen path/asset experiment before any core changes. Preserve existing Silk visuals.

## Frank — LocalLink
NETWORK service and driver are compact; scan state is isolated. HTTP is a separate path from AppContext through PocketOS::app_http_request (permission check), platform network_http and the C app ABI. APPSTORE and DOMOTICA call HTTP. Wi-Fi scan state is represented in platform ABI. Existing HTTP users must not be silently mapped to raw MAC.
Radio main 8d4fac1f257ed5b7a0769eaa17363024eaf88799 offers local MAC/LocalLink. LocalLink uses blocking stdin RX; do not run it inside the OS update loop or share the kernel console/stdout. First use a dedicated local transport worker or nonblocking bounded queue; separate service and explicit frame API, mock/null and two local processes; no live ether, no public TX. No integration implemented yet.

## Eline / Lotti — protect the pixels
FreeSans bitmap atlas, 2BPP, 16px small; 32px normal; 32px scaled 2x for big. Per-glyph advance table, alpha mask blend into RGB565; not RGB subpixel font rendering. Core RGB565 framebuffer uses native uint16_t and stride in pixels. Display formats are converted at platform boundary; original CYD driver preserves RGB/BGR in MADCTL, Waveshare code mentions byte swapping. These are separate issues from subpixel geometry. Test red 0xf800, green 0x07e0, blue 0x001f with exact bytes and orientation, preserving the original font metrics and golden image. No visual or font changes.

## CP / Nightshift
Only format and document the existing NETWORK service and driver; no semantic edits or dependencies. Keep the current desktop-only build and original art intact. No generated state, caches, binaries or release artifacts committed. This is reconnaissance, not a release qualification. Security: native apps share the address space; permissions are API checks rather than process isolation. Keep local-only transport until reviewed.
