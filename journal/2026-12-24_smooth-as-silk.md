# Smooth as Silk — engineering journal, 24 December

Input: Vincent measured Full motion 25.5 FPS at start, 26.9 after ~5 min;
App 3.803 → 3.658 ms, Present 9.978 → 10.184 ms, Rotate 7.429 → 7.704 ms,
zero skips; visible intermittent shocks. Earlier Overview reached 3.6 FPS.
Not evidence of cumulative slowdown or of a particular hardware cause.

- CP: absolute fractional pacing, no burst catch-up, preserved fenced scanout.
- Frank: account for post-loop work and remove duplicate outer pacing sleep.
- Jeroen: stagger RTC/power, report sensor and extended peaks; I2C/SD remain
  possible blockers pending trace.
- Charaf: best-effort nonblocking periodic diagnostics, heap/PSRAM largest
  and minimum measurements; no new framebuffer.
- Lotti: preserve renderer/pixel ownership; update System design and retain
  pixel regression suites.
- Bob: deterministic wrap, deadline and cadence histogram tests.
- Eline: Cadence view and live benchmark P99/max/over-50 display.

This is a candidate, not hardware acceptance or a new all-green crown.
Physical gate: continuous 15-minute Full motion at 30 FPS, P99 <=40 ms,
no interval >50 ms, zero failures and no pixel regressions.

CI follow-up: the serial-only profile exposed fixed-state capacity pressure.
Cadence histogram storage is now VIDEO-only; no-video targets retain their
original storage budget. The PlatformIO wrapper migrates old RTOS tick
configurations and the resolved profile checker enforces the 1 kHz tick.
