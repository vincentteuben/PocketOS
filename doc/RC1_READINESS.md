# PocketOS — RC1 readiness

Status: **feature freeze active**, maintainer direction of 2026-12-25.
The software baseline is `da9a0690f3ecf3fa28bd58178dd6328f3f0368b0`
([PR #114](https://github.com/vincentteuben/PocketOS/pull/114)). Freeze the
currently implemented behavior: no new apps, drivers, ports, runtime features,
ABI/contract operations, UI redesigns or dependency upgrades. Only documented
release-blocking defects/regressions and qualification work are eligible through
protected PRs. Any subsequent code/configuration fix invalidates the affected
qualification and requires fresh CI and relevant device tests.

**Maintainer exception — 2026-12-26:** one host-only fullscreen control in
the official browser runner, with an in-page fallback when the native
Fullscreen API is unavailable. The guest/Core, Contracts, VM and native
platform inputs remain frozen. This exception requires fresh protected CI,
browser regression checks and physical iPad acceptance of the published
runner; the remaining freeze is unchanged.

This is a release-readiness checkpoint, not a version bump or release tag.
Only the existing, CI-qualified scope is a candidate for physical acceptance.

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

Use the [hardware validation record](RC1_HARDWARE_ACCEPTANCE.md).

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

## Software evidence and freeze scope

The #114 release baseline passed 15/15 PR workflows. The exact post-merge
qualification ledger is below; complete workflow evidence, not the mere PR
merge, determines software acceptance. The prior #113 main passed 14/14
post-merge workflows. RC1 scope excludes unsupported hardware/capabilities and
unfinished feature proposals; use the [target matrix](TARGET_MATRIX.md),
[PVM1 capability matrix](VM_TARGET_CAPABILITIES.md) and each target guide.

All documented security corrections PVM-SEC-01 through PVM-SEC-05 and
BUILD-SEC-01 are integrated; the [defect log](PVM_SECURITY_AUDIT.md) preserves
regression evidence and trust limits. The release scope is existing supported
functionality evaluated by the automated regressions and reviewed integration
checks, not a general-purpose sandbox assurance claim. No new unreviewed
package install/distribution, unsupported native providers or destructive
privileged operations are approved. Independent specialist review was not
completed; it remains a separate assurance limitation, not a passed test.
This checkpoint does not waive an actual known release-blocking defect.

The GitHub open issue list was checked on 2026-12-25: no ordinary issues were
open; nine historical PRs remained open (#6, #11, #23, #34, #37, #53, #54,
#59, #60). They are not approved additions to this frozen target. Preserve them
as deferred work; no branch deletion, collaborator work modification or merge
is authorized by the freeze alone. Reassess after RC1 or if a concrete
release-blocking defect is demonstrated. SneakerNet was checked read-only:
M-0046 is the latest incoming report and V-0050 records the #112 response.
No newer incoming defect report was present in that exchange at the time checked.

## Qualified software baseline — 2026-12-25

Protected main `da9a0690f3ecf3fa28bd58178dd6328f3f0368b0`:
**15/15 PR workflows and 16/16 post-merge workflows successful**; no failed,
queued or cancelled runs at observation. The protected ruleset remains active
with 18 required status checks. Software inputs are frozen at this SHA. A
documentation-only freeze commit can reference this evidence where workflow
path filters skip an unchanged build; require all applicable new PR and push
workflows to pass. Any runtime/build-input change must receive its own
qualification evidence. The following run links are immutable observations,
not a claim that arbitrary future commits pass.

| Post-merge workflow | Run | Result |
| --- | --- | --- |
| Android native APK | [51776220266](https://github.com/vincentteuben/PocketOS/actions/runs/51776220266) | PASS |
| Android primitives | [51776220218](https://github.com/vincentteuben/PocketOS/actions/runs/51776220218) | PASS |
| Cardputer ADV Spectacle | [51776220222](https://github.com/vincentteuben/PocketOS/actions/runs/51776220222) | PASS |
| Foundation unit recovery | [51776220158](https://github.com/vincentteuben/PocketOS/actions/runs/51776220158) | PASS |
| Linux console | [51776220393](https://github.com/vincentteuben/PocketOS/actions/runs/51776220393) | PASS |
| RAITH Linux candidate | [51776220224](https://github.com/vincentteuben/PocketOS/actions/runs/51776220224) | PASS |
| RAITH Windows | [51776220219](https://github.com/vincentteuben/PocketOS/actions/runs/51776220219) | PASS |
| RIDDIM headless acceptance | [51776220156](https://github.com/vincentteuben/PocketOS/actions/runs/51776220156) | PASS |
| TAB5 SD qualification | [51776220210](https://github.com/vincentteuben/PocketOS/actions/runs/51776220210) | PASS |
| Tab5 first light | [51776220141](https://github.com/vincentteuben/PocketOS/actions/runs/51776220141) | PASS |
| Tab5 native IDF | [51776220226](https://github.com/vincentteuben/PocketOS/actions/runs/51776220226) | PASS |
| Waveshare AMOLED 1.8 V1 | [51776220202](https://github.com/vincentteuben/PocketOS/actions/runs/51776220202) | PASS |
| acceptance | [51776220227](https://github.com/vincentteuben/PocketOS/actions/runs/51776220227) | PASS |
| display and serial matrix | [51776220561](https://github.com/vincentteuben/PocketOS/actions/runs/51776220561) | PASS |
| interactive WASM candidate | [51776220204](https://github.com/vincentteuben/PocketOS/actions/runs/51776220204) | PASS |
| standalone contracts | [51776220570](https://github.com/vincentteuben/PocketOS/actions/runs/51776220570) | PASS |

- PR #114 remote strict Foundation sanitizer run: 236 foundation tests
  (6,084,568 assertions), 18 VM tests (2,807 assertions), all 87 generated
  examples (6,049 assertions), and 25,543,230 seeded regression cases passed.
  Local leak detection was disabled for the prior local run; CI uses its normal
  configuration. The subsequent main Foundation normal and sanitize workflow
  also passed: 236 foundation tests, 18 VM tests, 87 examples, 24,993,645
  seeded cases and no ASan/UBSan diagnostics in the reviewed job log.
  All FAST RGB565, Linux Console, static CI and contract checks
  passed. See the [security audit](PVM_SECURITY_AUDIT.md).
- The TAB5 workflow retained all seven native IDF builds and the default
  `tab5-platformio` firmware artifact. Target evidence is compile/host-test
  acceptance, not physical operation.
- Directly downloaded the public [boot.json](https://vincentteuben.github.io/PocketOS/boot.json)
  and [hidpi.json](https://vincentteuben.github.io/PocketOS/hidpi.json) and
  verified both served HTML byte hashes against the manifests on 2026-12-25.
  Both identified the baseline SHA and run 51776220204; hashes:
  `index.html` SHA-256 `1fe120a3ac0fed1dd7ae05c2e2e4f9ee8d802429978a5707d6249f24ef171359`;
  `hidpi.html` SHA-256 `0d340ca489a4c0625f28e3849386003a1c5bd612cf46361a12978468f694401b`.
  These are observations of the baseline deployment. Check current manifests
  again before physical browser acceptance; the live site can be redeployed.

### Baseline hardware build artifacts

GitHub indicated these artifact archives were present and unexpired. Archive
SHA-256 digests are recorded from the Actions API, not hashes of individual
firmware files. Download from the exact successful run or build from the
baseline using the target guide; record the actual image tested.

| Target artifact | Run | Archive SHA-256 |
| --- | --- | --- |
| `tab5-platformio` | [51776220226](https://github.com/vincentteuben/PocketOS/actions/runs/51776220226) | `200b281cca9ac7acfa3ae8bc0af0b80768da606ff3ace8a7c8539b27473aed48` |
| `pocketos-tab5-sd-candidate` | [51776220210](https://github.com/vincentteuben/PocketOS/actions/runs/51776220210) | `ad1164be7cdc063cdc0fa7b1957b05e4dc0e556e0479ca8a5dca71f69a7fa645` |
| `pocketos-cardputer-adv-spectacle` | [51776220222](https://github.com/vincentteuben/PocketOS/actions/runs/51776220222) | `cf94247190b22b15c9388984b28bfcf5e81fb9a9c51e51b75bb2982f9e8e21ec` |
| `pocketos-waveshare-amoled-18-v1` | [51776220202](https://github.com/vincentteuben/PocketOS/actions/runs/51776220202) | `6a6eb1a9c67efeea6579bf38be3d9623bf7dd7f01784f39eb988b70a9f72325f` |
| `PocketOS-Android-native` | [51776220266](https://github.com/vincentteuben/PocketOS/actions/runs/51776220266) | `1c1f2a8f8437605643b1e7bb1aeff69c0abcc69a76872f37cddae2715c96aeda` |

**Remaining release gate in the frozen, supported scope: physical device
acceptance** using the [hardware validation record](RC1_HARDWARE_ACCEPTANCE.md)
and any retests if a device reveals a defect. This does not certify external
security review or capabilities excluded above. No RC1 tag yet.
