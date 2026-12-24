# M5Stack Tab5 — native PocketOS

The native target builds the same Core, SILK and launcher as the other
PocketOS targets. ESP-IDF 5.5.2 / FreeRTOS; no RAITH, Arduino, SDL or LVGL.
See [CONTROLS.md](../../../CONTROLS.md) for shared gestures and rotation.
The only public PlatformIO Tab5 target is `tab5`. The old Arduino targets are retired.

## Build and test

From the repository root, on Ubuntu with Python 3 and venv support
(`sudo apt install python3-venv` if missing):

```sh
sh build.sh tab5 pio-flash
```

This builds and uploads the native `tab5` environment, then opens the serial
monitor **only if upload succeeds**. Optionally add `--port /dev/ttyACM0`.
Use `pio-build`, `pio-upload`, `pio-monitor` or `pio-clean` in place of
`pio-flash` for the individual actions.

The wrapper uses the CI-qualified PlatformIO Core 6.1.18 in its own virtual
environment, package directory and build workspace under
`.pio/tab5-core-6.1.18/`. It leaves the global PlatformIO installation,
`~/.platformio`, other targets and old `.pio/build/tab5` intact. The first
run downloads the pinned Core and target dependencies; later runs reuse them.
A direct global `pio run -e tab5` is not isolated and may encounter the
SCons `ModuleNotFoundError: SCons.Tool.FortranCommon` observed with Core
6.2.0. If the private cache ever needs resetting, rename
`.pio/tab5-core-6.1.18` while no build is active, then rerun the wrapper.

The default camera-ppa-offline profile enables local hardware and avoids
starting the ESP32-C6 hosted radio. C6 radio remains an internal qualification
profile until compatible firmware is validated; the supported target does not
flash it. Other direct IDF configurations are internal qualification profiles,
not additional PlatformIO targets. The direct IDF project supports
`sh build.sh tab5 test` (host tests), `sh build.sh tab5 profiles` and
`sh build.sh tab5 matrix` (after exporting IDF 5.5.2).
USB host and RS485 are mutually exclusive. The Hardware app exercises
optional peripherals through the provider; System, Time, TODO, Alarm and
other enabled apps use the shared Core. RIDDIM stream/loop ABI is not yet
adapted to the native audio codec.

Use the documented 16 MB factory partition layout, back up existing flash
before changing layouts, and never format media on mount failure.
The latest RC4 device log demonstrates repeated frame presentation and
PPA rotation/fill/blit, plus LCD/touch/IMU/audio initialization; SD mount
timed out and camera ISP initialization reported an error. Radio was disabled.
This is not a full peripheral acceptance record.

## Acceptance

- Host tests verify all four rotation mappings and touch inverse, exact
  RGB565 damage, CPU fallback, and mock peripheral and app lifecycles.
- CI builds all seven direct IDF profiles and the PlatformIO default.
- On actual Tab5: confirm portrait up/down and both landscape directions,
  touch corners and SILK gestures, launcher and System, then exercise Hardware
  pages with applicable media and accessories. Only the owner performs
  physical verification.

## Native rendering performance

The Tab5 graphics, launcher and SILK sources are compiled with `-O3` (without
fast-math). The other shared PocketOS sources are compiled with `-O2` and
`-ffp-contract=off`, which keeps every frame identical to a `-Og` build;
`platform.cpp` retains the normal IDF optimization (`-Og`) except the native
GCC function-scoped `-O3` exact RGB565 transform/diff/shadow hot paths (no
fast-math). Twelve
launcher icon masks, filtered glyphs and one complete RGB565 launcher layer
are cached in external RAM. The exact scene key includes orientation,
page, catalogue labels and accents, theme, touch press and keyboard focus.
SILK is rendered separately each frame; applications are still updated normally.

Portrait renders directly into one of two panel-owned RGB565 pages. ESP-IDF
5.5.2 submits that address with cache writeback, without copying to another
framebuffer. A whole-frame DMA refresh fence protects the scanout page
before reuse. Partial drawing lazily restores the previous frame only when
needed; complete overwrites skip that copy. Rotation compares exact RGB565 damage with the last fenced logical shadow,
reusing the existing staging allocation. Small updates (including stale tiles
from the other scanout page) rotate directly to the inactive page, identical
frames skip submission, and dense frames retain the full PPA or CPU transform.
The earlier TAB5 log showed partial presentation averaging about 57.5 ms,
versus about 48 ms for full PPA presentation; fewer rotated pixels alone do
not guarantee less work. The native policy now chooses between verified full
CPU and PPA transforms per orientation from the existing boot timings, then
updates estimates from actual elapsed work. Partial eligibility budgets
comparison + CPU repair (including the other page's stale tiles) + shadow
copies against 7/8 of estimated full rotation cost; the common panel submit
and refresh fence are not charged twice. Partial area is capped at 25%, or
12.5% before full-path calibration. Rates use a 3:1 moving average of prior
and measured full-frame-equivalent work; the initial comparison/shadow
rates are estimates, not measurements. A comparison can terminate on the
first tile that exceeds the budget. A predicted uneconomical comparison is
bypassed entirely, and dense animation pauses shadow maintenance for eight
fenced frames before rechecking the budget. No hash or approximate equality
is used; only a complete exact comparison can skip a frame or report exact
changed pixels. Full and partial routes use the same fence as before, and
only a successful fence advances shadow history. No extra framebuffer,
render core or unsafe fence change.

The direct-damage route avoids a second read of PSRAM for small conservative
Core damage rectangles. It marks the rectangle in tile coordinates and
repairs the union with changes missed by the inactive page. It does not
compare pixels or maintain a logical shadow, so exact changed coverage is
unavailable (-1) and a same-pixels repaint may still present. The measured
direct budget pays only for CPU repair; a too-large repair falls back to one
full verified transform. Broad damage can still use the exact comparison
route after rebuilding its shadow, or go straight to full rotation. Page
history survives dense cooldown and is updated only after the same fence.
The ROTATE_COST log reports direct_budget_pixels and the cumulative
direct_damage route count separately from native portrait direct presents. See Workload for measured cost and
P95/P99. If the driver
cannot expose both pages or a refresh callback, the existing copy path is
retained. A runtime fence failure quarantines the pages until restart.
The PlatformIO wrapper migrates an existing single-page generated config.

The in-OS [render pipeline profiler](../../../doc/RENDER_PROFILER.md) exposes the
actual frame interval and the adapter’s available presentation stages, including
CPU/PPA and DMA refresh-fence wait. The serial monitor is no longer required
to inspect these measurements.

On-device `VIDEO` logs separately report `draw_us` and `blit_us`; `PRESENT`
reports mean preparation, panel submission and fence wait (`avg_fence_us`),
plus the number of page flips. `ROTATE_COST` reports the latest native route
estimates for the physical panel angle (`r`, with 90/270 swapped from the
logical UI orientation) and selected budget in pixels (the `*_equiv_us` fields are
full-frame-equivalent model rates, not actual per-frame durations; zero means
unmeasured). The actual phase durations are still in System's profiler.
Verify stable VIDEO history over several
minutes, all four orientations, absence of display artefacts, and a steady
frame rate on the actual device. The host pixel and page-ownership tests
are not hardware acceptance or a guaranteed frame rate.


### Single-core retained rendering

PocketOS continues to run the application, SILK, platform polling and
presentation in the CPU0 app_main task. No additional rendering task is
used. The existing ESP-IDF and peripheral worker tasks are unchanged.

The two writable pages each retain metadata for one opaque region. Standalone
VIDEO uses the exact quantized graph heights and colors as its key; the launcher
uses the generation of its exact scene. After a match the surrounding
background is cleared, without touching or copying the retained region.
Overlapping writes (including SILK overlays), explicit framebuffer
attachment and raw mutable access invalidate the affected cached region.
When the graph style, geometry and point count still match but its heights
change, the inactive page is patched in 32-column tiles. Compare the old
and new RGB565 color intervals; only differing pixels are written, without
reading the framebuffer or allocating a second image. A miss in the style
or validity of the retained page uses the complete raster path. Rotated frames still need
their verified physical transform. The extra unconditional RTOS delay
after a successful fenced flip is skipped (periodic yielding remains);
the normal SleepyCore budget is unchanged. Expander input reads use one
masked I2C transaction per chip.

`PERF retained_hits` is a cumulative count of real region reuse, not a
frame-rate claim. `graph_deltas` counts changed histories patched in place;
`graph_pixels` counts their actual changed RGB565 pixels.

Touch is polled on every loop until the BSP interrupt has actually fired.
After that, an idle touch controller is read on a pending IRQ, asserted
interrupt line or at least every 120 ms. Active touches, release detection
and recovery from failed reads retain the original per-loop cadence. The
ISR only signals CPU0; it does not read I2C or render. On IRQ-capable
ST7123 panels the adapter probes the device firmware descriptor at 400 kHz
against the original BSP IO (ST7123 protocol V01.11, section 5.3.4). Only
a matching 720x1280 descriptor enables the faster per-device IO. A read
error returns to the unchanged BSP IO and retries on CPU0; other I2C devices
retain their configured speeds. The one-second
`POLL` record reports `touch_reads`, `irq_events`, `irq_verified`, `touch_fast`,
`touch_avg_us`, `touch_max_us`, `sensor_avg_us`, `radio_serial_avg_us` and
`extended_avg_us`; averages include loops where no read was needed. Test
taps, swipes, holds and releases with normal and rotated displays.

`PERF active_app` identifies the app that was rendered. Compare `app_us`, `draw_us`, `platform_us` and
`avg_fence_us` during steady VIDEO and launcher operation. Open and close
quick settings and toast overlays, swipe launcher pages and test themes
and rotation; check for stale pixels. Native hardware acceptance is separate
from host parity tests.

### Smooth as Silk — scheduling and long-run diagnostics

Native TAB5 defaults to 30 FPS with fractional absolute microsecond frame
deadlines (other targets keep their existing default). User-selected FPS is
honored. A late whole period is rebased rather than issuing catch-up bursts.
Core waits only for remaining deadline slack after bridge/profiler work.
The outer loop yields when neither Core sleep nor successful scanout supplied
a yield (plus periodic fairness). A 1 kHz FreeRTOS tick limits scheduler
quantization; existing PlatformIO configurations should use the existing sh build.sh tab5 pio-build wrapper
to migrate the generated sdkconfig once (or reconfigure in VS Code). The
resolved profile checker rejects a stale tick rate.

The scanout fence, PPA and page ownership remain unchanged. Output diagnostics
(POLL, PRESENT, ROTATE_COST, HEAP, core serial log mailbox) use best-effort
zero-timeout USB-JTAG writes; saturation is counted, not allowed to stall the
render loop. Explicit interactive console output remains synchronous.
POLL adds sensor/extended peak durations. HEAP reports free and largest
internal/PSRAM blocks and minimum PSRAM free. RTC and power reads are
staggered; heap sampling is reduced to 5 s. Touch IRQ/polling is unchanged.

Audit limits: BMI270 and BSP expander reads remain synchronous I2C; SD
free-space query can be slow even when the lock is available. Audio workers,
interrupts, service batch ordering and DMA fence waits can still cause
latency. Do not remove fence safety to meet timing. Use the actual serial
trace and the System Video Cadence benchmark to establish remaining causes.
No physical FPS improvement is claimed until acceptance.

### Refresh-locked frame pacing

See [Render profiler](../../../doc/RENDER_PROFILER.md) for VSYNC and CADENCE
serial fields. SleepyCore uses measured whole-frame DMA completion events;
the existing scanout fence remains mandatory. Physical gate: 15 minutes
of Full motion at >=25 FPS (target 30), P99 <=40 ms, zero >50 ms intervals and pixel correctness.
The effective FPS follows the measured refresh divisor, not an assumed
60 Hz panel. Board timing is not modified.

For the adaptive candidate, record VSYNC work_us and lead_us, CADENCE,
ROTATE_ACTIVE and MOVE. MOVE is an estimate of logical pixel traffic,
not a hardware bus counter. Compare the same orientation and scene.

### Smooth as Silk IV physical test

The default firmware boots quiet (boot status/ROI self-test lines remain).
The graphical Video profiler still runs. For a diagnostic A/B test use
the console logging toggle in [CONTROLS.md](../../../CONTROLS.md).
After entering Full Motion, run landscape and portrait separately for
15 minutes without interacting; capture benchmark FPS, P99 bound,
maximum and >50 counter before leaving. Target >=25 FPS (~28.9 FPS at
57.77 Hz), P99 <=40 ms, zero intervals >50 ms, no tearing/corruption.
A separately enabled serial session should include ROTATE_ROI,
ROTATE_ROI_ACTIVE, ROTATE_COST, MOVE, CADENCE and LOG_IO. A disabled
ROI self-check uses safe existing paths; do not treat host tests as
physical PPA verification. The physical-first PR remains unmerged.
