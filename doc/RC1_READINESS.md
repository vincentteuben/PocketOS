# PocketOS — RC1 readiness

Goal: approach the next release candidate from protected `main`, not a new
release tag or a version bump. Keep the Contracts pin, cross-target behavior,
performance and pixel identity intact. Report evidence by exact commit.

## Release gates

| Gate | Required evidence |
| --- | --- |
| VCS / CI | Reviewed merge through protection, all PR checks and post-merge workflows successful on the exact candidate SHA; no disabled or waived checks. |
| Contracts / VM | Frozen contract snapshot verification, all 87 operation examples, default denial and capability matrix, current PVM checker and native integration regressions. |
| Native stability | FAST, Foundation and standalone normal/sanitize, strict sanitizer status, RAITH NULL / Linux / Windows, Linux Console and the applicable target CI matrices. |
| Graphics and controls | Exact RGB565 regression fixtures, documented control map, current desktop / browser acceptances; native target and UI tests below. |
| Build provenance | Action and SDL pins, least-privilege workflow policy, target build commands and actual published artifact provenance from the candidate SHA. |
| Security and scope | Review the [security defect log](PVM_SECURITY_AUDIT.md), unresolved independent reviews, native provider trust assumptions and distribution/provenance restrictions. Do not mark untested scope as secured. |

## Maintainer acceptance (physical devices; not inferred from CI)

- TAB5: build and flash with `sh build.sh tab5 pio-flash` from the exact
  candidate; run `vmcheck verbose` in PocketOS Console. Verify the 22 opcode,
  87 contract ID and 6 guard results; record firmware/build identity, native
  profile, and any unexpected failures or resets.
- Exercise launcher/app transitions and registry/VM operation during ordinary
  use, including repeated app start/exit. Verify audio, input, rotation,
  video, SD and supported peripherals, and capture profiler and serial logs.
- Cardputer ADV / Waveshare AMOLED: boot, navigate, rotate if supported, and
  exercise audio and storage when available. Record exact device/profile.
- iPad/Safari and other maintained browser/desktop/Android targets: run the
  official current build and check UI, controls, animation and audio. For
  local/simulated passes use the [target matrix](TARGET_MATRIX.md); report
  physical acceptance separately.
- Record any measured hangs, unexpected resets, visible corruption, functional
  regressions or performance regression; log the target, build identity,
  observations and relevant ordinary-use logs. Do not publish private data.

## Current evidence (before the verification follow-up PR)

The preceding main commit `1b0ec09` (#113) passed 14/14 PR and 14/14
post-merge workflows. The verification follow-up passed local FAST and strict
Foundation ASan/UBSan (with local leak detection disabled); details and
remaining trust limits are in the [security audit](PVM_SECURITY_AUDIT.md).
The follow-up requires its own CI evidence before use as an RC1 candidate.
Physical acceptance and the open independent review scope are not established
by these results. No RC1 release has been created or published by this checklist.
