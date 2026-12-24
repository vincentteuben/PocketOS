# Smooth as Silk III — TAB5 first

Vincent tested b7d8878 on physical TAB5. PlatformIO succeeded in 26.63 s.
Measured refresh 17.311 ms (~57.77 Hz), 159/161 reports locked, 947 late
frames and 5,672 missed refreshes; 960 fenced flips with zero hardware
skips. Full motion screenshots 17.3–19.6 FPS; static Overview intentionally
skips no-damage frames. PPA full rotation ~42 ms, CPU ~55 ms; earlier
65f0d7b serial trace predominantly direct portrait, not a valid rotated
A/B baseline. No measured PSRAM leak.

- CP: measured adaptive preparation lead, no added refresh idle under overload.
- Frank/Lotti: native 32x32 damage coverage, per-page stale repair, no extra
  framebuffer and no logical shadow compare/copy on the tile path.
- Jeroen: active-scanout CPU/PPA timing on the existing inactive page.
- Charaf: logical traffic and runtime rotation counts/times, no dynamic allocations.
- Bob: FAST adaptive timing, tail percentile, tile geometry; native disjoint
  pixel oracle across both pages and all rotations, guard and active-page checks.
- Eline: conservative percentile tail buckets and explicit bound labels;
  distinguish intentional idle presents from motion qualification.

User's physical gate: sustained >=25 FPS on TAB5, target 30, P99 <=40 ms,
zero intervals >50 ms over 15 minutes, RGB565 parity. No claim that full
frame transforms can reach 25 FPS; physically verify the candidate.
PR #103 stays open, no auto-merge; other target acceptance later.
