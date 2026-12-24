# Smooth as Silk VI — idle-only serial output

Vincent flashed commit `88153b0` using pinned PlatformIO (successful,
34.776 s). The physical TAB5 boot log confirmed `ROTATE_ROI_SCANOUT`
verified=1 at 90°, 180° and 270° with native encoding (mode=0);
active ROI costs 12.202 ms / 258,048 pixels, 7.722 ms / 143,360 pixels,
and 13.262 ms / 258,048 pixels respectively. Vincent reports the
benchmark visually stable, but the serial logging toggle produces no
runtime log. The 15-minute physical cadence gate remains unmeasured.

- CP / Frank: The old drain gate ran in platform update, after the
  scheduler's render lead deadline had arrived. Move USB transmit to
  the existing SleepyCore idle window. Snapshot its original RTOS wake
  tick and use absolute xTaskDelayUntil; never add a relative delay
  after the write. Reserve one tick of phase uncertainty plus 2 ms;
  one zero-timeout write attempt at most per idle window. Defer on
  insufficient slack, never service the 1-tick fallback yield.
- Charaf: retain existing fixed queue, suffix for short writes, and
  drop-newest policy. No new allocations or tasks. USB serial/JTAG
  driver readiness now logged once at boot; native toggle reflects
  actual transport readiness.
- Lotti: no change to rendering, retained damage, PPA encodings,
  scanout or DMA fences; no extra framebuffer or render core.
- Bob: deterministic idle/short-write/backpressure test and a
  simulated 15-minute sequence crossing RTOS tick wrap
  without moving the planned wake tick. FAST 219 tests / 6,083,626
  assertions / zero failures; VM 11 / 234. Host tests establish
  scheduling invariants, not physical USB timing or FPS.

Vincent now requests protected merge to main after required checks and
maintainer review. Next physical test: compare benchmark with serial
logging OFF and ON, collect VSYNC, PRESENT, ROTATE_COST and LOG_IO.
Target >=25 FPS, P99 <=40 ms, no >50 ms over 15 minutes; no visual
regression. Serial backpressure is lower priority than pacing.

## Closeout — 24 December 2026

Approved head `c215abe` merged via #103 as `5455d21`. All 13 main push workflows succeeded. Vincent reports stable TAB5 operation after 15 minutes and asked to resume general development from this baseline. The final per-orientation numerical cadence gate and logging ON/OFF comparison remain unrecorded; do not infer them from visual stability. See [the sprint crown and verified engineering closeout](2026-12-24_smooth-as-silk_sprint_crown.md).
