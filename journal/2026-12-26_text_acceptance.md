# Text — separate acceptance card

This card records real evidence, not the fictional office journal. The award is for Text's accepted browser/iPad milestone, **not** release-wide qualification. See [De Stiltekroon](2026-12-26_sprint_crown.md) for the narrative.

- Code revision: [`902a881`](https://github.com/vincentteuben/PocketOS/commit/902a88148cb4073bf0a770c40ac493af32cb7b0e), on `feature/text-post-rc1` only.
- Local FAST: 257 C++ tests, zero failures; 29 pinned contracts and 87 operations covered, Linux console smoke and graphical regression fixtures passed.
- [Interactive WASM candidate](https://github.com/vincentteuben/PocketOS/actions/runs/51879389300): success. Native Clang/LLD guest, both 800×480 and 1600×960; actual Text multiline keyboard and PULSE persistence test passed. Chromium and mobile WebKit accepted. Production Pages deployment skipped on the feature branch.
- BOOT image consumed 1,027,534 bytes (standard) / 1,027,535 bytes (HiDPI), under the fixed 1,044,480-byte guest budget. The rendering hot paths retain their existing optimization; orchestration and ancillary services were size-optimized on this branch.
- Vincent reported physical iPad success: “Helemaal top! Werkt prima op mijn ipad!” (26 December). No new physical results for other devices are implied; no exhaustive real-iPad test coverage is claimed.
- RC1 `main` was at `c6fdbf5` when the closeout started; that revision is the separately approved host-only fullscreen exception. This closeout does not merge Text, rebase it onto main, change RC1 or Contracts, or deploy the RC1 Pages site. Text is still a post-RC1 feature.
- Original artwork: `2026-12-26_sprint_crown.png` and its editable vector source. Kevin was selected as Eline's co-designer for this crown. The creative episode is fictional, not evidence of real staff or events.
- Archived PNG (1200 × 1200): SHA-256 `481288090e9d209705df3ef90d47401ad73d80aff07636715b05419ca8d78d0a`, Git blob `84dffb03a100f21bea2a9771700e37003a8d52d9`. Compared against all existing crown blob IDs and visually checked against prior artwork. No existing crown overwritten.
