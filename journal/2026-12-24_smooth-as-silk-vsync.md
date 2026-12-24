# Smooth as Silk — VSYNC follow-up

Input: Vincent's 7,545-line physical TAB5 log: 7,200 fenced full presents,
zero hardware skips, 61 constant PSRAM samples, median render/present FPS
29.9. Launcher 174 reports, 95 with rolling render P99 >50 ms. Recurring
34.6/51.9/69.2 ms intervals suggest multiples of ~17.3 ms; this is a
hypothesis, not a measured LCD refresh period. SD mount returned 0x107.

- CP: timestamp real DMA-refresh IRQ, estimate period, integer-divisor
  scheduling and start one refresh ahead; unchanged page ownership/fence.
- Frank: coalesce dirty render requests in refresh lock, re-anchor after
  late fence, fall back on absent/stale timing.
- Jeroen: single existing render task; ISR only timestamps/gives semaphore.
- Charaf: fixed scalar state, no extra framebuffer, bounded serial output.
- Lotti: unchanged rotation/copy/cache/fence paths and original pixel suites.
- Bob: deterministic 15-minute synthetic traces at 60 and ~57.8 Hz, wrap,
  missed deadline, skip, rate change and stale IRQ; native Core callback tests.
- Eline: log actual successful-present cadence and separate missed-refresh
  counters without overflowing the Core log mailbox.

Physical acceptance remains open. With 57.8 Hz measured, the stable divisor
2 yields ~28.9 FPS, not exactly 30; 30 FPS requires a qualified 60 Hz panel
or accepting uneven cadence. Do not alter panel clocks or claim hardware
acceptance without Vincent's subsequent test.
