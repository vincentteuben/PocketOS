# Smooth as Silk IV — TAB5 physical first

Vincent's 0d6917d test: native PlatformIO SUCCESS (96.22 s);
portrait Full Motion 28.9 FPS, 1,438 intervals / 49.813 s, P99 bound
35 ms, max 69.229 ms, one >50 ms at entry and no new missed slots in
the final segment. PSRAM free/min 22,295,636 bytes stable. 3,429 debug
lines; no serial drops reported. Active DMA PPA full 90/270
43.101/43.509 ms vs idle 31.395/31.439 ms; CPU active 70.359/69.905 ms.
120 rotated presents all full PPA; no evidence of landscape physical pass.

- CP / Lotti: coalesced tiles and cropped PPA with per-orientation
  complete-image boot verification and full-overwrite fallback; both
  fenced pages untouched outside repair. No extra framebuffer.
- Frank: quiet by default, existing console toggle enables native and Core
  diagnostics; no extra worker/core.
- Charaf: bounded static six-line queue, drop-newest on saturation,
  preserve short-write suffix, one nonblocking send attempt per eligible
  update. No dynamic allocations for runtime logging.
- Jeroen: active LCD DMA ROI cost and actual LOG_IO format/write counters;
  compare logging on/off on board; not a direct USB ISR profiler.
- Eline: attempt vs present labels, reset cadence on benchmark exit,
  nonidle_us and Core formatting cost separately logged.
- Bob: deterministic FAST queue and rotation band tests, real System
  landscape Full Motion and Overview host pixel oracle.

The physical acceptance gate remains >=25 FPS, P99 <=40 ms, zero >50 ms
for 15 minutes each orientation plus visual pixel correctness. No merge,
no auto-merge; other physical targets deferred at Vincent's request.
