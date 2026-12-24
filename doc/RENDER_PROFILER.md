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
  console, drivers, services, pre-draw work, app, SILK, present and other
  (unattributed work, time between renders and idle). Do not add child rows to
  the frame-level totals.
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
| Frame interval | total, platform, console, driver, service, pre_draw, app, silk, present, other |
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
force a full rebase. Above one quarter of screen tile area, full PPA remains
the preferred transform, with existing CPU fallback; dense updates suspend
comparison for eight frames before probing again. Small updates rotate by
the existing exact tiled CPU path. The whole panel pointer is still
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

## Physical acceptance checklist

- Flash the tested branch using the documented [native TAB5 target](../src/platform/tab5_native/README.md).
- Open System Video, capture live portrait and both landscape orientations; also capture Workload after a steady run.
- Compare P95/P99, changed/rotated fractions, full/partial/skipped counters and visually check both alternating pages. Scrolling, FENIX and full-screen motion must remain pixel-correct.
  Check the total/child partition and that PPA or CPU is labeled correctly.
- Run Launcher and each FENIX view for several seconds; check the corresponding
  captured app and orientation in the profiler after returning to System.
- Swipe pages, rotate, change light/dark theme and show/dismiss SILK overlays.
  Verify no stale pixels; compare FPS against the original baseline.
- Treat absent/unsupported timings as unavailable, not zero. Separate
  hardware measurements from synthetic clock, software raster and CI tests.
