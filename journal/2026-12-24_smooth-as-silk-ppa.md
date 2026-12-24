# Smooth as Silk V — serial control and PPA ROI requalification

Physical input: Vincent's TAB5 firmware `gbe5416aa` (24 Dec). Portrait
Full Motion 28.9 FPS, P99 upper bound 35 ms, maximum 69.222 ms, one interval
over 50 ms; overview 11–25 FPS portrait, 7–21 landscape, no progressive
collapse. ROM log: native PPA full-frame rotations succeeded at all three
angles; cropped ROI verified 90° but rejected 180° and 270°. Active
90° ROI cost 11.655 ms / 258,048 pixels; active full PPA 43.302,
43.721, 42.395 ms for 90/180/270. Serial command was inaccessible
from Vincent's monitor; don't require host TX.

- Eline: System > Video > Benchmark has an explicit Serial log ON/OFF
  touch control (light/dark designs updated). Uses existing console
  command and real core state; no extra worker or duplicated state.
  Native TAB5 boots diagnostics OFF; switching doesn't reset cadence.
- CP: Prevent dirty sentinel cache lines from being discarded by PPA DMA
  during qualification. Explicit C2M/M2C sync around boot oracle only.
  Qualify native angle first, then row-rebased and/or equivalent
  half-turn + double-mirror encodings. Row offsets retain 128-byte
  alignment. Full-frame PPA encoding unchanged. Qualify per orientation
  with five interior/edge/graph shapes, then repeat against the actual
  inactive scanout page with LCD DMA active. Report exact mismatches,
  selected mode and active success. Unknown hardware cause: cache and
  encoding are hypotheses; real TAB5 run decides qualification.
- Lotti: compare every RGB565 word, including untouched surroundings,
  for each boot attempt; retain original fences and full overwrite
  fallback on runtime PPA error. No additional framebuffer, no Core1
  rendering task, no change to physical display orientation mapping.
- Bob: FAST checks independent geometry for every pixel of each encoding;
  actual System benchmark touch toggle and console state agree, paused
  pattern and all pixels outside the button unchanged in both orientations.
  Local FAST: 217 tests, 5,924,770 assertions, zero failures; VM 11/234,
  graphics and supplemental suites passed. Host tests do not emulate
  physical DMA/cache or establish FPS.

Next hardware test: collect ROTATE_ROI / ROTATE_ROI_SCANOUT / ROTATE_ROI_FAIL
boot lines; require scanout verified=1 at 90/180/270; use the benchmark
with serial OFF for 15 minutes each orientation, then enable briefly
for diagnostics. Target >=25 FPS, P99 <=40 ms, zero >50 ms and no pixel
artifacts. Static Overview intentionally skips unchanged frames; its
present FPS is not the benchmark gate. Compare log ON/OFF without
resetting the benchmark. No merge or auto-merge before Vincent's
physical acceptance and explicit approval.
