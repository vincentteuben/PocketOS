> Archived Arduino port: historical evidence only. This adapter is no longer a
> PlatformIO target on current main. Use the single native ESP-IDF
> [tab5](../tab5_native/README.md) target instead. Commands below apply only to historical revisions.

# PocketOS Tab5 native first-light candidate

M5Stack Tab5 (ESP32-P4), 1280x720 landscape RGB565, real PocketOS Core and
Silk, touch, USB CONSOLE, 13 built-in apps (including SPECTACLE). The existing pinned RAITH
Tab5Framebuffer handles DSI scanout and PPA rotation. Core framebuffer,
rotation scratch and Core object are allocated in PSRAM. No P4 ATUM loader
exists in the pinned ATUM project: this is direct Arduino firmware boot,
not an ATUM BURNER acceptance claim. The Cardputer ADV ATUM target is unchanged.

## Build and flash

From the repository root, with PlatformIO and Git:
```sh
pio run -e tab5_legacy
pio run -e tab5_legacy -t upload
pio device monitor -b 115200
```
Only flash after CI/build passes. Flashing replaces existing device firmware;
back up required data first. Use the vendor Tab5 download-mode procedure
if upload fails. No remote flashing or erase-all operation is performed.

## Physical first-light acceptance

- Serial: core init PASS, first RAITH RGB565 frame PASS, no reset loop.
- Silk startup, launcher, page swipes, open CORE/HELLO, swipe up to HOME.
- PULSE via swipe down; change theme; inspect VIDEO telemetry.
- Serial `app list`, `app launch FOUNTAIN`, `app launch LAUNCHER`.
- Check touch alignment and no display corruption; record actual FPS/heap.
- Report failure logs rather than assuming success from cross-compilation.

Audio, RIDDIM, persistent storage, Wi-Fi/radio, IMU and P4 ATUM
are separate future capability gates. Physical first-light smoke test passed; expanded catalogue acceptance remains pending.

## Frozen automated evidence — 2026-12-14

- Source: `ef494bf1c687a880f62831061dff6ad097288f7e`.
- [CI run](https://github.com/vincentteuben/PocketOS/actions/runs/49386663614): PASS.
- 12 apps, 454 host frames, lifecycle/touch/RGB565 region checks passed.
- Link report: static RAM 55,020 / 512,000 bytes (10.7%); app flash
  802,348 / 1,310,720 bytes (61.2%). Not a runtime PSRAM/stack measurement.
- [Firmware artifact](https://github.com/vincentteuben/PocketOS/actions/runs/49386663614/artifacts/16806248059), unexpired when recorded.
- Physical first-light photo confirms visible DSI output and launcher. Touch alignment, runtime heap and power remain untested.

## Physical first-light handoff — 2026-12-14
Vincent reported a passing smoke test and provided a photo of the 1280x720
launcher on the real Tab5. This is first-light evidence, not full touch,
performance, or app acceptance.

## SPECTACLE candidate
The original ten-chapter 720p Demo is integrated as a normal app. The show
staging surfaces and polar table live in PSRAM, are allocated on first frame,
and are released on app exit. Landscape output renders directly to Core's
framebuffer; the rotated case uses a separate PSRAM scaling buffer. AA3 is
selected; real FPS and runtime memory remain physical acceptance gates.

### Physical SPECTACLE acceptance

1. Record a 5-second serial telemetry interval on HOME before launching.
2. Launch SPECTACLE and observe all 10 chapters (120 seconds total). Capture
   several complete 5-second intervals, including vector-heavy chapters.
3. Swipe up to HOME, wait for a fresh interval, then launch the app again.
   Compare free PSRAM and largest blocks before/after; do not infer a leak
   from one sample while the app is running.
4. Check for display corruption, touch response, allocation failures and resets.

The serial monitor reports completed presentations per second, average/peak
platform blit+RAITH scanout time, average transferred bytes per frame, and
current free/largest PSRAM and internal 8-bit heap. These are measurements
of the actual running device, not CI estimates. The first interval spanning
an app transition is not a steady-state benchmark.

## Physical SPECTACLE acceptance — 2026-12-14

Operator Vincent reported all six requested checks PASS for the Tab5 candidate
at the handoff of source revision `e59a9ebf0e636e1afc12f1a2dca7b785ecae8a9e`.
The [automated build](https://github.com/vincentteuben/PocketOS/actions/runs/49392033681)
was green, with 13 apps, 451 host frames and ten distinct show chapters.

| Physical check | Result |
| --- | --- |
| PocketOS boot | PASS |
| Launch SPECTACLE from launcher | PASS |
| Animation checked | PASS |
| Swipe up returns to launcher | PASS |
| Relaunch SPECTACLE | PASS |
| FPS and PSRAM checked via serial | PASS |

Scope: operator-reported functional acceptance. Exact FPS, heap values,
full 120-second physical chapter coverage, long-duration stability and power
measurements were not supplied. Audio, RIDDIM, storage, network and ATUM P4
remain separate gates. No firmware changes are part of this acceptance record.

## Performance correction — physical baseline 2026-12-14

The operator serial trace showed Genesis ~1.99 FPS, Rasta Rampage ~0.79 FPS,
Type Gallery ~4.31 FPS, Prism ~1.78 FPS, Pocket GUI ~4.11 FPS, Hyperspace
~1.43 FPS and Neon Circuit ~2.78 FPS. Scanout was ~79 ms/frame throughout.
Free PSRAM returned from 18,649,904 to 26,085,740 bytes after app exit.

This Tab5-only candidate renders SPECTACLE at 640x360 with exact 2x scaling
onto the unchanged 1280x720 framebuffer. AA3 remains enabled; gradient
position caching and RGB565 fast spans are enabled. Rasta Rampage caches
its static vector bezel, and chapter changes use hard cuts instead of
rendering two chapters per frame. Full-screen scanout uses the existing
RAITH contiguous native present/DMA path with fallback. Serial telemetry
includes actual DMA count and PPA rotation availability. The host regression
checks all ten distinct chapters and exact 2x pixels; physical speed and
visual quality must be measured again. Desktop and Cardputer renderer
settings are unchanged.

## Second performance pass — 2026-12-14
Physical result after the first optimization: Genesis 4.76 FPS (was 1.99),
Rasta Rampage 1.23 FPS (was 0.79), full ten-chapter wrap observed. Full
scanout was 86 ms despite successful DMA. The prior 79 ms used tiled CPU
copy, so this is not an isolated CPU-versus-DMA comparison.

This revision pins RASTA's integer AA and triangle-span implementation for
Tab5 only; no reduction in 8x8 RASTA AA sample count or further resolution
reduction. Existing PNG regressions and new sample-equivalence tests are
in RASTA CI. On boot, alternate full native CPU and DMA transfers, discard
the first two samples per method, compare eight measured samples per
method and select the faster; DMA fallback selects CPU immediately.
The serial report separates staging/rotation from the final copy and
prints the benchmark selection. Partial presents are excluded. No hardware
speedup is claimed until the next physical measurement.

## Third performance pass — 2026-12-14
Physical revision d137e42: Genesis 5.07 FPS, Rasta Rampage 6.61 FPS,
Type Gallery 4.62 FPS, Prism 4.60 FPS, Pocket GUI 7.02 FPS. Native transfer
benchmark: CPU 28.43 ms vs DMA 40.98 ms; CPU selected. Steady scanout ~74 ms,
including ~45.6 ms staging. Rasta Rampage is 8.4x the initial physical result.

New candidate: RAITH's direct CPU tiled rotation writes the full logical
frame directly into the DSI buffer and flushes it, bypassing PPA staging
and the extra full frame copy. It does not change SPECTACLE resolution or
Core/overlay semantics. Compare eight full staged and eight direct presents
(after two warmups each) following the original CPU/DMA benchmark. Select
only the faster working route. Direct is limited to complete landscape
frames; partial/rotated frames use the staged path, with lazy staging
resynchronization in RAITH. The host test checks exact portrait mapping
and guarded bounds. Serial reports ROTATE BENCH, direct sample count and
separate timing. Like the previous scanout, this is not VSYNC page flipping;
physical display artifacts and actual speed remain acceptance gates.

## Experimental SD resource candidate

Legacy `tab5_legacy` firmware is unchanged. The separate `tab5_sd` environment
adds read-only FAT32 media access and the STORAGE preview. Build it with
`pio run -e tab5_sd`; the separate [TAB5 SD qualification workflow](../../../.github/workflows/tab5-sd.yml)
builds this candidate when relevant sources change or on manual request.
No physical acceptance yet. The pin mapping and SPI setup follow the
[M5Stack Tab5 microSD example](https://docs.m5stack.com/en/arduino/m5tab5/microsd).
No formatting, auto-repair, write support or hot removal support is enabled.

With power off, insert a FAT32 card containing /resources/texture.p565
and optionally /resources/data.bin, then boot the candidate. Verify the
SD mount log, open STORAGE in landscape and inspect the texture preview.
Reboot without a card to confirm normal fallback. Leave the card inserted
while powered. Existing embedded assets remain available on mount failure.

## RAITH-Ports dependency migration

TAB5 DSI and rotation headers are sourced from RAITH-Ports `d73862f0a63bd5ac64a924190bd5676aa2806eff`
(qualification run 49434642984, all six jobs PASS). The common RAITH runtime
remains pinned at 0fb6083. The dependency script verifies exact imported Git
blob hashes and puts the port header directory before the upstream include
directory. Both standard and experimental SD firmware share this migration.
The current PocketOS cross-compilation and physical acceptance remain separate gates.

## SD physical qualification handoff

[Compile qualification run 49435319312](https://github.com/vincentteuben/PocketOS/actions/runs/49435319312)
passed for source a3cca923e4370198149a202b377db88606de7745, including the TAB5 port header migration. Physical qualification remains pending. Subsequent capacity telemetry changes require a fresh compile.

Create deterministic offline fixtures using:

    python3 tools/make_tab5_sd_fixture.py tab5-sd-fixtures

Use a spare, backed-up FAT32 card. Copy the resources folder from one case
at a time to the card root while the device is powered off. The tool only
creates a new local directory and refuses to overwrite an existing one.
Do not format or erase a card for this test. Never remove the card while powered.
See [SD acceptance checklist](../../../doc/TAB5_SD_ACCEPTANCE.md).
