# Render pipeline profiler

Open **System → Video** to inspect live display and frame metrics without a
serial monitor. Use the profiler detail view to see non-overlapping microsecond
timings (displayed as milliseconds) and the recent average and peak. The
profiler runs on the existing PocketOS application core: it introduces no
render thread, extra framebuffer or external engine dependency.

## Reproducing the TAB5 regression

The owner-provided 24 December 2026 log for main `f1f1365` measured approximately
42 FPS in Launcher portrait and 14.5 FPS in landscape; System's Video page
took 121.2 ms in portrait and 259.6 ms at 270 degrees. Its draw portions were
about 102 and 199 ms respectively, with present portions about 11 and 51 ms.
FENIX had both ~104 ms and ~225 ms frame periods in the captured run; specific
views were not identified, so do not equate every difference with rotation.

These are a baseline, not acceptance of a later image. The PPA boot rotation
bench measured around 31 ms, but full present also includes the display API
and refresh fence. The common FPS gauge alone is insufficient to identify
these costs.

## Meaning of the timings

A render interval is bounded by two completed render-cycle measurements using
the platform's microsecond clock. Samples count render attempts (including
no-damage and unsuccessful presents); the existing VIDEO FPS counts successful
presentations, not every attempt. Times are elapsed wall time, not CPU instruction
counts: scheduling, contention and waits may be included. A stage may report
zero when it is supported and did no measured work; unavailable stages report
unknown. Platforms without a microsecond timing callback report the profiler unavailable.

- The frame-level rows partition the measured interval: platform polling,
  console, drivers, services, pre-draw work, app, SILK, present, explicitly measured
  pacing delay (Idle), registry bridge publication (Bridge), and Other (remaining
  elapsed time including uninstrumented work and scheduler interruptions).
  Idle is wall time inside explicitly measured pacing delays, including the
  native TAB5 outer-loop yield, not inferred CPU sleep or a scheduler trace. Do not add child rows to the frame-level totals.
- The renderer breakdown covers explicit, disjoint engine calls that are
  instrumented in the vendored PocketOS engines or their callers. App other
  includes remaining app work and uninstrumented primitives. It is not a
  measure of CPU load or a fictitious split among engines.
- The present breakdown exposes only measurements available from the active
  adapter. On the TAB5, rotation (CPU/PPA) is timed around the actual transform,
  while panel submission includes IDF's cache maintenance. With the fallback
  provider it can also include a driver copy. Do not invent a separate cache
  or DMA transfer duration from this combined API. DMA completion wait is the
  elapsed wait for the refresh fence, not bus bandwidth or DMA active cycles.
  On other targets a provider may only expose the combined present time.
- Last, average and peak are the last sample and statistics in the recent
  measurement window for the selected app/orientation. A missing stage is not
  shown as zero, and windows are reset on app/orientation changes. Independent
  stage peaks need not sum to the peak frame duration.

Use the live source for the current System page, the last-app source after
exiting a test application, or Launcher for the captured launcher sample.
Compositor-only SILK transition samples do not overwrite the last app capture.
The app ID and capture orientation are part of the reading; System does not
relabel a previously captured sample with its own orientation. Run the desired
FENIX view steadily for at least several seconds, return Home, and open System
directly to inspect that last-app capture.

## Registry contract

The selected snapshot is published through the existing VIDEO service at up to
2 Hz (source changes publish on the next service tick). The only writable
control is `/VIDEO/profile_mode`: 0 = live, 1 = last app excluding System and
Launcher, 2 = Launcher. The read-only metadata keys are `profile_app`,
`profile_orientation`, `profile_samples`, `profile_snapshot_mode` (which source
was actually published) and `profile_rotate_path` (-1 unknown,
0 none, 1 CPU, 2 PPA).

For each stage below, `profile_<stage>_us`, `profile_<stage>_avg_us` and
`profile_<stage>_peak_us` carry the last/mean/peak integer microseconds;
`-1` means unavailable. The statistics reflect the most recent (up to one
second) measurement bucket, not lifetime averages.

| Scope | Stage names |
| --- | --- |
| Frame interval | total, platform, console, driver, service, pre_draw, app, silk, present, idle, bridge, other |
| App children | rasta, kehmra, fenix, clear_copy, app_other |
| Present children | rotate, copy, cache, submit, dma_wait, diff, shadow, present_other |

## Pixel-work sprint

The TAB5 hardware trace at main `e2b7fe9` recorded 3,240 full presentations,
zero partial ones, 955 direct and 2,285 PPA. Differencing the cumulative
960/3240 records gives about 42.76 ms preparation and 48.18 ms total
per subsequent rotated frame. The PPA call is synchronous; the existing
CPU0 refresh fence is retained. The ~17.3 ms periodicity in the trace is
consistent with refresh synchronization, not separately measured DMA cycles.

On panel-owned pages, rotated layouts now compare actual RGB565 samples
against the last **fenced** logical image. The former staging buffer serves
as this shadow, so there is no new framebuffer. 32x32 tiles group changes;
the writable page receives the union of current changes and repair tiles
that only reached the previous front page. No writes are made to the active
page. Identical pixels skip submission. Unknown history/orientation changes
force a full rebase. The earlier fixed quarter-screen cutoff was replaced by the adaptive cost
policy described below. Dense updates still suspend comparison for eight
fenced presentations before probing again. Small updates rotate by the
existing exact tiled CPU path. The whole panel pointer is still
submitted and fenced; partial here describes rotation work, not an
unverified partial MIPI DMA scanout. The fallback staging provider is
unchanged. There is no new render thread or core. No speculative custom
PPA/DMA register programming or unsafe early reuse is introduced.

Direct rendering in the physical orientation was evaluated: the common
RASTA/KEHMRA/FENIX and application RGB565 API exposes contiguous logical
rows (including raw pixels). A rotated alias would violate that contract.
Keep this contract, write sparse transforms directly to the inactive physical
page, and keep direct scanout in native portrait. Native PPA timing and
PSRAM throughput must be remeasured on device.

**Workload** in System Video shows exact nearest-rank P95/P99 of up to
128 render attempts for the selected app/orientation, and last changed and
rotated fractions (per mille displayed as percent, rounded). A dense
comparison stopped early or a full unmeasured transform has unknown changed
fraction, not 100%. Rotated fraction includes the back-page repair work.
Diff and Shadow show measured comparison and shadow-commit elapsed times
and are subtracted from Present other. A zero-damage attempt performs
neither rotation nor transfer; FPS continues counting successful physical
presents, not render attempts. This can lower displayed FPS on static
content by design; compare P95/P99 and pixel work to assess responsiveness.
The timing window resets on route/measurement-mask changes; the percentile
history only resets on app/orientation/source-bucket changes.

Read-only keys: `profile_p95_us`, `profile_p99_us`,
`profile_history_samples`, `profile_changed_permille`,
`profile_rotated_permille`, `profile_skipped`; unavailable fractions are -1.
The profiler UI publishes at 2 Hz and retains stable chrome while updating
only changed rows/caption. On a persistent fully retained logical page,
no-op retention itself declares no damage. Pixel parity is independently
checked on both pages for all three non-native rotations, including
unchanged, sparse disjoint edits, erase, dense fallback and rebase.

## Frame pacing and workload acceptance (follow-up sprint)

A physical trace on `638da9b` showed approximately 42 FPS on the portrait
Launcher and 40–42 FPS on the portrait profiler, but 7–25 FPS in the Video
overview. Actual overview draw calls reached roughly 80–130 ms. Landscape
reported about 3.8–4 successful presentations/s with 250 ms graph sampling;
this is not equivalent to the maximum drawing or LCD refresh rate. Its no-damage
profiler samples showed roughly 0.3 ms app work and zero rotation time. The
128-attempt history also showed long tails during the overview. At 8,160
presentations the firmware counters recorded 7,967 direct, 147 partial and
46 PPA, with a cumulative mean of 57.482 ms for partial presentations. That
mean is end-to-end including comparison, transform, submit, fence and shadow,
not an isolated CPU rotation duration. Do not compare it as such to a PPA
transform-only time. The prior full-PPA result motivates a conservative,
measured route policy rather than a fixed 25% crossover assumption.

The legacy `VIDEO/fps` is still successful presentations/s. Separate live
`render_fps` (attempts/s) and `present_fps` (same meaning as `fps`) are published;
`render_frame_ms` measures the attempt interval, while `frame_ms` remains the
interval between actual successful presents. One completed one-second bucket
contains `render_attempts`, `present_frames`, `skipped_no_damage`,
`skipped_same_pixels` and `present_failed`. A provider without an outcome
callback can report only the existing assumed-success submission semantics;
this is not a panel refresh measurement. Skips are not failures. The selected
profiler snapshot has the analogous `profile_`-prefixed rates and outcome
counts over its last 128 attempts; these use the same capture identity as the
percentile history. `profile_idle_*` records explicit pacing delay and
`profile_bridge_*` measures registry bridge publication; remaining Other time
is not automatically attributed to CPU load or RTOS scheduling.

Full CPU and PPA rotation are now selected per orientation from the existing
boot measurements and subsequent measured transform times. The exact partial
route budgets comparison, CPU repair and shadow copies against 7/8 of the
estimated full transform cost. A 25% maximum coverage (12.5% before calibration)
is a ceiling, not a crossover claim. A comparison can stop before scanning the
whole screen if the repair budget is exceeded, or be bypassed when predicted
comparison alone is uneconomical. Only exact completed comparisons can skip
identical content. The existing fence and single-core model are unchanged.

For exact full-scene retention, a matching complete key on the fenced
read-only front page also means no submission is required in native portrait.
A stale alternate page is untouched until a genuine edit; its logical restore
still reads from the front and never writes to the front. An exact whole-scene
match (not merely a prefix match) is required, and overlay damage invalidates
the retained scene. Small independent RGB565 fixtures verify the unchanged
back page, untouched visible front, subsequent real edit and buffer guards.

## Direct sparse rotation: follow-up physical trace

The log from 24 December after the measured-policy update records 960 fenced
presents (409 full, 551 partial, 406 PPA, 3 native direct). Cumulative full
presentation averaged 56.174 ms, partial 35.451 ms, prepare 31.752 ms and
fence 9.639 ms. The final 90-degree cost model estimated full PPA 43.408 ms,
CPU 55.157 ms (boot measurement), partial CPU 66.337 ms, comparison
54.434 ms and shadow 34.200 ms per full-frame-equivalent work. Comparison
alone could exhaust the partial budget. These are measurements of the
previous firmware, not a prediction of the new route's FPS.

The new direct-damage route trusts the conservative Core write bounds, marks
the corresponding tiles without reading RGB565, then repairs those tiles and
the tiles missed by the inactive page. The direct budget excludes comparison
and shadow costs because neither is performed. When the conservative union
is too large, the normal verified full transform remains available. Broad
damage can resume exact comparison after a full shadow rebase. Only successful
fences advance either history. No pixel count is invented: changed_permille
is -1 on direct damage, rotated_permille remains actual tile coverage, and
same-pixels skipping is not claimed on that route. No additional framebuffer
or rendering core is used. Physical acceptance must verify the new
direct_damage counter and guard against stale pixels in alternating pages.

## Performance improvements and verification

The shared RASTA-style axis-aligned AA stroke path emits full interior spans
and the exact original 8x8-sampled caps (58/64 coverage; 52/64 for a single
point). Diagonal and long fallback paths retain their existing policy.
Clipped, reversed and zero-length strokes have independent RGB565 fixtures.

Large UI text previously exceeded the small filtered-glyph cache's 48-pixel
edge on TAB5. High-memory targets can opt into a separate 16-slot, 128-pixel
coverage tier (256 KiB masks, external RAM on TAB5). Small text does not lose
its cache slots; larger glyphs beyond the tier use the original path. It
caches coverage, not colour, so existing pixels and theme blending are
preserved. FAST exercises the large tier using independent bilinear RGB565
oracles at 84, 121, 128 and 129 pixels, including clipped rendering.

To repeat the non-gating host-only glyph timing diagnostic, from repository
root:

```sh
for slots in 0 16; do
  c++ -std=c++17 -O3 -Isrc -Isrc/platform/raith_null \
    -DPOCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS=128 \
    -DPOCKETOS_GRAPHICS_GLYPH_CACHE_EDGE=48 \
    -DPOCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS=$slots \
    src/core/graphics.cpp src/resources/resources.cpp \
    src/graphics/rasta/src/rasta.cpp src/graphics/kehmra/src/kehmra.cpp \
    tests/large_glyph_benchmark.cpp -o /tmp/pocketos-glyph-bench-$slots
  /tmp/pocketos-glyph-bench-$slots
done
```

Compare equal framebuffer hashes and the warmed host frame times. Do not
interpret host wall-clock measurements as device FPS; run `sh build.sh fast`
and native target CI separately, then repeat the physical acceptance on TAB5.

## Reproducible motion benchmark

In Video, cycle the middle footer button (or Enter) through Workload, Rates
and Benchmark. Rates distinguishes selected capture attempt and successful
present rates and outcome counts. Benchmark selects Live and starts a fixed
64-cell motion pattern in an orientation-independent square, 40% of the
short screen edge (288×288 on TAB5). Tap Pause/Resume (or Up) to stop/start
its motion; tap Full motion/Sparse motion (or Down) to change the pattern.
Full motion changes the square on every attempt; sparse mode moves a marker
across two cells. The same geometry is used in each orientation. The displayed
live phase timings refresh once per second to avoid constantly redrawing
the instrumentation. The selected Live history is still a rolling System
window: after changing views it includes subsequent non-benchmark attempts.
Use the on-benchmark rates and serial trace for isolated motion comparison.
This is a controlled workload, not a measurement of full-screen video
decoding or the panel refresh rate.

## Physical acceptance checklist

- Flash the tested branch using the documented [native TAB5 target](../src/platform/tab5_native/README.md).
- Open System Video, capture live portrait and both landscape orientations; also capture Workload after a steady run.
- Compare P95/P99, changed/rotated fractions, full/partial/skipped counters and visually check both alternating pages. Scrolling, FENIX and full-screen motion must remain pixel-correct.
  Check the total/child partition and that PPA or CPU is labeled correctly.
- Run Benchmark in Full and Sparse motion for 15–30 seconds each in portrait
  and landscape; compare on-benchmark render/present rates and skips, plus
  timing breakdowns and the serial trace. P95/P99 is a rolling attempt
  history, not a frozen benchmark sample. Pause to check that redundant presentations disappear after
  the telemetry settles.
- Run Launcher and each FENIX view for several seconds; check the corresponding
  captured app and orientation in the profiler after returning to System.
- Swipe pages, rotate, change light/dark theme and show/dismiss SILK overlays.
  Verify no stale pixels; compare FPS against the original baseline.
- Treat absent/unsupported timings as unavailable, not zero. Separate
  hardware measurements from synthetic clock, software raster and CI tests.

## Present cadence (Smooth as Silk)

The Cadence view and the benchmark summary measure the interval between
successive successful present API completions, not the render-attempt
interval. On TAB5 panel-owned pages this follows a successful DMA refresh
fence; the synchronous fallback measures API completion only. No-damage,
same-pixels and failure outcomes do not advance the successful-present
baseline. Thus static screen gaps are intentional and are not FPS failures.

The session resets on app/orientation/source-bucket changes or benchmark
start, pause/resume and pattern changes. P95/P99 are conservative nearest-rank
upper bounds in 1 ms buckets up to 50 ms and explicit wider buckets
through 2 seconds; only the final overflow uses the exact session maximum. Jitter is mean absolute difference of successive intervals, in
integer microseconds; max and count over 50 ms are exact. No allocation,
extra framebuffer or per-frame sorting. The elapsed time is accumulated
between successful presents, not the time since boot. Registry keys:
`profile_interval_p95_us`, `profile_interval_p99_us`,
`profile_interval_max_us`, `profile_interval_jitter_us`,
`profile_interval_count`, `profile_interval_over50`,
`profile_interval_elapsed_ms`. Unknown values are -1. The previous
128-attempt statistics remain independently available on Workload/Rates.

Use Full motion for qualification, not idle Overview. Set target 30,
let benchmark run uninterrupted for 15 minutes; capture FPS/P99/max/>50
before leaving (navigation is excluded only by resetting on benchmark
entry, so leaving the benchmark contaminates the session). Accept
at least 25 FPS sustained on TAB5 (target 30), P99 <=40 ms, max <=50 ms, zero failures, no stale pixels,
portrait and both landscape orientations. CI cannot certify these values.

### Native TAB5 refresh-locked pacing

SleepyCore uses a measured whole-frame DMA refresh timestamp when the Tab5
panel-owned page path is healthy. The ISR publishes a monotonic timestamp
and sequence only; the existing fence still guards page ownership and
pixel restoration. Core coalesces dirty requests to the next render slot
and starts roughly one refresh ahead of the desired fence. The native
adapter will not submit before the preceding refresh. If a render or
submit misses its slot, the next deadline is anchored to the actual
successful fence, without burst catch-up. Absent or stale refresh timing
falls back to the existing software deadline. NoBrakes and OneTick remain
unpaced.

Integer refresh division is intentional: 60 Hz yields about 30 FPS with
stride 2; 57.8 Hz yields about 28.9 FPS rather than alternating refresh
intervals. Do not change panel timings without board qualification.

Native serial diagnostics once per second:

- `VSYNC`: lock, refresh sequence, measured period, stride, requested Hz,
  effective millihertz, cumulative late starts, late fenced frames and
  missed refresh slots. Counters are boot lifetime, not a benchmark reset.
- `CADENCE`: app, successful-present interval sample count/elapsed time,
  P95, P99, maximum, jitter and >50 ms count, matching the successful-present
  session in System. This is separate from the existing DBG PERF history.

### TAB5 adaptive refresh deadlines and tile damage

Physical input from b7d8878: 17.311 ms LCD refresh (~57.77 Hz); 947
late fenced frames and 5,672 missed refreshes, full rotation ~42 ms PPA
and ~55 ms CPU. The measured preparation cost, excluding deliberate
refresh wait, now increases lead immediately and limits it to the whole
target interval. Over-budget work starts without an added refresh-idle;
it cannot magically fit in a two-refresh slot. The existing fence still
guards page ownership. No new render core or framebuffer.

The optional native tile hint records conservative 32x32 coverage from
Graphics damage (full clears mark the whole surface). On rotated TAB5
pages the union of current and one-generation-old damage is repaired
directly from the logical image, without a PSRAM comparison/shadow copy.
Unknown pages, orientation changes and over-budget repairs still receive
a full transform. Bounding rectangle fallback remains available.
Counters in MOVE estimate logical RGB565 bytes read/written (not actual
PSRAM bus traffic); ROTATE_ACTIVE measures both transform paths against
the inactive panel page while LCD DMA scans the other page. VSYNC
work_us/lead_us report the adaptation. Static screens may intentionally
have no presents; use Full motion rather than Overview to qualify FPS.

### TAB5 smooth-as-silk IV (physical candidate)

The 0d6917d trace measured 1,438 successful-present intervals in 49.813 s
in portrait: P99 bound 35 ms, maximum 69.229 ms, one interval above 50 ms
at the beginning, then unchanged miss counters. This is not a 15-minute
qualification. Under active LCD DMA, full PPA 90/270 rotation cost
43.101/43.509 ms; CPU 70.359/69.905 ms. All 120 rotated presents in the
trace used full PPA transforms, not partial repair. The Overview graph
updates intentionally; low present FPS with no-damage skips is not a
motion failure.

TAB5 groups identical damage-tile row runs into rectangles. A repair
between 32,768 pixels and half a frame with at most eight rectangles may
use cropped PPA SRM after per-orientation boot pixel/untouched-area
verification. Failure disables ROI for that orientation and fully
overwrites the inactive scanout page before submitting. Small sparse
CPU repairs and existing full-frame paths remain. The active-DMA boot
benchmark emits ROTATE_ROI and ROTATE_ROI_ACTIVE; ROTATE_COST reports
actual declared/repair coverage and cumulative crop count. These are
logical pixels/bytes, not PSRAM bus counters. The half-frame limit is a
conservative starting policy, not a measured FPS guarantee.

The default TAB5 firmware is quiet after boot. See CONTROLS.md for the
existing log serial toggle, now controlling native diagnostics as well.
Runtime logs use a fixed six-record queue; one nonblocking write attempt
outside the planned render lead, short-write continuation, drop-newest
on saturation. LOG_IO measures actual format/write elapsed totals, maxima
and blocked/drop counters. PERF nonidle_us = total interval minus
explicit pacing idle (includes DMA waits and other scheduler overhead;
not CPU utilization). PERF log_format_us measures the periodic Core
diagnostic burst including formatting, not USB interrupt execution.
Compare silent and opt-in traces under identical Full Motion workloads;
keep the display profiler on in both. The attempt labels distinguish
render attempts from actual present rates, and exiting the benchmark
resets cadence so subsequent static screen intervals cannot be confused
with its previous motion session.
