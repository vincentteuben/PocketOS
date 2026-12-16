# PocketOS qualification ledger — 2026-12-13

## Reproducible evidence, not release sign-off

Frozen tested revision: [889b0e030f9fd896d62e9a8071a7e818d37d686e](https://github.com/vincentteuben/PocketOS/commit/889b0e030f9fd896d62e9a8071a7e818d37d686e).

All three GitHub Actions workflows were verified completed/success on that revision:
- [Interactive WASM #19](https://github.com/vincentteuben/PocketOS/actions/runs/49171759443): 31 original app launches, original framebuffer/pixel transport, APPSTORE background pixel oracle, Chromium and WebKit tablet emulation, browser audio PCM queue, storage, IndexedDB cache install/reload/corruption recovery, local package HTTP.
- [PocketOS acceptance #35](https://github.com/vincentteuben/PocketOS/actions/runs/49171759494): native baseline/ATUM regression and FOUNTAIN.
- [RAITH Linux #33](https://github.com/vincentteuben/PocketOS/actions/runs/49171759394): optimized, sanitize and sanitize-sdl jobs all succeeded, including PCM and full hosted acceptance.

The qualified browser artifact is PocketOS-interactive-candidate, artifact ID 16700482208, on interactive run #19. Download from the run's Artifacts section while available. The archive contains the standalone HTML and read-only loopback APPSTORE server. Do not equate this evidence with later commits or a physical device pass.

## Keyboard qualification update

The subsequent source revision [ee2a4c2030ed3f3b72050b85d29c899d416bbf62](https://github.com/vincentteuben/PocketOS/commit/ee2a4c2030ed3f3b72050b85d29c899d416bbf62) and documentation revision [54ae78da76b653c50b35b139ab6818a89222d448](https://github.com/vincentteuben/PocketOS/commit/54ae78da76b653c50b35b139ab6818a89222d448) both have three completed/success workflows. Latest tested revision evidence:
- [Interactive WASM #22](https://github.com/vincentteuben/PocketOS/actions/runs/49172221626): includes original INPUT service keyboard axes, action counts, actual browser key events, key release and console focus isolation.
- [PocketOS acceptance #38](https://github.com/vincentteuben/PocketOS/actions/runs/49172221536).
- [RAITH Linux #36](https://github.com/vincentteuben/PocketOS/actions/runs/49172221526).

Use the artifact PocketOS-interactive-candidate (ID 16700132972, SHA-256 digest `2aea34416e66d141dee31a71e39ad56e34c3a665729b17debf535f8c74431300`) from run #22 for physical qualification. Record that artifact's source revision, not this later ledger update. Automated evidence does not establish physical speaker output, Safari on an actual iPad, or G8.

The automated baseline is frozen for physical testing; avoid adding unrelated features to the acceptance candidate. Further architecture work may continue separately without invalidating the frozen evidence.

## Release gates still open

| Gate | Evidence needed |
|---|---|
| Physical iPad | Cold Safari start, touch/rotation/focus, audible audio, storage/reload, actual motion permissions and axes. |
| Physical Ubuntu | Actual display and audio, input, persistence and prolonged session per RAITH Linux target ledger. |
| Native ChatGPT | Cold host launch of actual compiled package; standalone browser fallback is not native host success. |
| Web RAITH computer | Replace direct guest device adapters with qualified full RAITH computer contracts for input/audio/storage; preserve pixel oracle and capability boundaries. |
| ATUM installer | Independently trusted package installation; current cache requires byte-for-byte match against embedded images. CRC is not authenticity. |
| APPSTORE and DOMOTICA | Full package screenshot oracle and configured, explicitly authorized real DOMOTICA backend; no real control endpoint ships. |
| Hardware capabilities | Qualify gamepad, orientation, available sensors and timing on real targets; unsupported functions must remain marked unavailable. |

Physical tests must record the exact revision, device, OS/browser, outcome and observed limitations. Use the existing [iPad protocol](../src/platform/atum/interactive/README.md#physical-ipad-acceptance-manual) and [RAITH Linux ledger](../src/platform/raith_linux/README.md#g8-acceptance-ledger).

Do not tag a final G8 release from automated results alone. Protect the pixels.

## Physical iPad failure report — 2026-12-13 23:54 CET

Owner reported no keyboard response and no audible sound while testing the local a-Shell/Safari preview. Exact loaded revision and diagnostic state were not provided. Physical keyboard and audio acceptance: FAIL (owner report); root cause undetermined. The next candidate broadens keyboard delivery and exposes event/guest-axis diagnostics, separates host sound from guest PCM, and allows explicit replay. CI and a new device test are required. No G8 release sign-off.

## Diagnostic candidate — CI evidence after physical failure

Revision [b7980cf62fb120b2b648af9c774ecf90ad7be6c8](https://github.com/vincentteuben/PocketOS/commit/b7980cf62fb120b2b648af9c774ecf90ad7be6c8) passed all three workflows:
- [Interactive WASM #25](https://github.com/vincentteuben/PocketOS/actions/runs/49175543167): actual Chromium and WebKit checks for host oscillator scheduling, guest PCM replay, keyboard delivery and fallback, in addition to the prior regression suite.
- [PocketOS acceptance #41](https://github.com/vincentteuben/PocketOS/actions/runs/49175543185).
- [RAITH Linux #39](https://github.com/vincentteuben/PocketOS/actions/runs/49175543250).

Physical retest artifact: [16701463011](https://github.com/vincentteuben/PocketOS/actions/runs/49175543167/artifacts/16701463011), digest SHA-256 `e93bcb106e721da36af07953ce88c509325a087763682793fec41026bf4214ca`. Replace the previous local HTML and reload, check that TEST SOUND, REPLAY GUEST PCM and ENABLE KEYBOARD are visible. Start, test an audible host tone and original guest clip separately, then enable keyboard and press W or ArrowUp. Record audio context, guest peak, queued frames, keyboard event count and axes, plus audible and visible outcomes. The prior physical failure remains open; CI cannot establish actual iPad hardware behavior. The opt-in Pages workflow now stages this exact artifact; publication remains disabled without explicit owner approval.

## Physical retest — 2026-12-14 00:14 CET

Owner reports keyboard works on physical iPad. Keyboard: PASS (owner report). Both independent Web Audio test tone and guest PCM replay remain inaudible: audio FAIL. Exact context state, volume and output routing not supplied. WebKit silent-mode/session behavior is a hypothesis, not a confirmed root cause. Next candidate adds explicit HTML media WAV playback (independent of Web Audio), exact guest PCM WAV and optional playback session selection. No automatic change to the device's silent-mode policy. Retest required.
