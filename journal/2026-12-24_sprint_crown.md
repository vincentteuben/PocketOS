# 2026-12-24 — Sprint crown: The Single-Core Crown

![The Single-Core Crown](2026-12-24_sprint_crown.png)

**Commemorative design: Eline × CP** (PocketOS fictional team personas).

The crown surrounds a single core, with a rotation arc, pixel matrices and a PVM1/Registry medallion. It celebrates the Tab5 frame-pacing and pixel-exact performance work, System registry coverage and the contract/VM bridge. This is an award for merged engineering milestones, not a release qualification or replacement for the canonical crown.

## Merged milestones

Grouped by Dutch calendar date of the GitHub merge (Europe/Amsterdam). Archival and engineering evidence checked on 2026-12-24.

- [#92 — Approved iPad typography and System design/runtime alignment](https://github.com/vincentteuben/PocketOS/pull/92)
- [#94 — System registry sprint: typed keys, diagnostics and safe editor](https://github.com/vincentteuben/PocketOS/pull/94)
- [#93 — WASM: show exact build identity in standard and native HiDPI runners](https://github.com/vincentteuben/PocketOS/pull/93)
- [#95 — DUSHI-RENDER-001: covered PULSE and native button feedback (build round 1)](https://github.com/vincentteuben/PocketOS/pull/95)
- [#96 — FAST performance sprint: native render profiler and pixel-safe render improvements](https://github.com/vincentteuben/PocketOS/pull/96)
- [#97 — TAB5: pixel-exact sparse rotation and workload profiler](https://github.com/vincentteuben/PocketOS/pull/97)
- [#98 — TAB5: single-core frame pacing, measured rotation policy and exact motion benchmark](https://github.com/vincentteuben/PocketOS/pull/98)
- [#99 — TAB5: eliminate sparse-rotation comparison and shadow overhead](https://github.com/vincentteuben/PocketOS/pull/99)
- [#100 — Contracts coverage + PVM1 runtime and Registry bridge](https://github.com/vincentteuben/PocketOS/pull/100)

## CI evidence

The following final pull-request head revisions and associated GitHub Actions runs were checked on 2026-12-24. Counts describe returned runs, not every possible workflow or a release gate.

- [#92 head `f722a8c`](https://github.com/vincentteuben/PocketOS/commit/f722a8c834ae0e2d401cd9a3e94b148e8c28e02b): 14/14 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51462381087)). Merge commit: [`ec7e270`](https://github.com/vincentteuben/PocketOS/commit/ec7e270e8efdf3a5887207030c8508c173c84db5).
- [#94 head `1fd91bb`](https://github.com/vincentteuben/PocketOS/commit/1fd91bbdb8c096b5b29a2fa24f68b037c7bc5a97): 13/13 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51467387004)). Merge commit: [`0b45294`](https://github.com/vincentteuben/PocketOS/commit/0b452942e976a56cecbaa44940cd3c6c4df7025d).
- [#93 head `78d327b`](https://github.com/vincentteuben/PocketOS/commit/78d327bf16b79286094a253d68820074cdf77f76): 13/13 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51469689277)). Merge commit: [`573c121`](https://github.com/vincentteuben/PocketOS/commit/573c1213d0d35f35d14f28b1e1d6677647283591).
- [#95 head `5d2f462`](https://github.com/vincentteuben/PocketOS/commit/5d2f4629bd815ac4d3de3e3df35e0a5e0b8d7246): 13/13 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51564732747)). Merge commit: [`f1f1365`](https://github.com/vincentteuben/PocketOS/commit/f1f1365a326edc3d01c44b864ad36dcb4131a69c).
- [#96 head `ed78942`](https://github.com/vincentteuben/PocketOS/commit/ed7894238d95e35cf7a731e2b4694fe69f9b0b05): 13/13 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51607910248)). Merge commit: [`e2b7fe9`](https://github.com/vincentteuben/PocketOS/commit/e2b7fe96d7c476275ef907f22c9208ee9a710cc5).
- [#97 head `8727bb9`](https://github.com/vincentteuben/PocketOS/commit/8727bb9fee6ee4374592c08a32ed0ff049c7f3ff): 13/13 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51614021330)). Merge commit: [`638da9b`](https://github.com/vincentteuben/PocketOS/commit/638da9b600049a33f347105a5b93cf3de99df6ea).
- [#98 head `b1118bc`](https://github.com/vincentteuben/PocketOS/commit/b1118bce0b2303cd1fb121c93ece1d747d485f85): 13/13 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51623721339)). Merge commit: [`4c8cf46`](https://github.com/vincentteuben/PocketOS/commit/4c8cf465868a1177d8b99cac74fde7a0ea6943f8).
- [#99 head `85cb464`](https://github.com/vincentteuben/PocketOS/commit/85cb464dc2d19739528632381ef91297c393289a): 13/13 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51625639422)). Merge commit: [`7bd09cf`](https://github.com/vincentteuben/PocketOS/commit/7bd09cf87070c35a97ba21dfe84b6711b6fb2939).
- [#100 head `da045ea`](https://github.com/vincentteuben/PocketOS/commit/da045ea0b4b9f26dfc87f115fb6d8173295fde15): 14/14 recorded PR workflow runs succeeded ([acceptance run](https://github.com/vincentteuben/PocketOS/actions/runs/51634413771)). Merge commit: [`3b4b13e`](https://github.com/vincentteuben/PocketOS/commit/3b4b13ed4c2dbb1aea3ca485547f4d18c3fab2bd).

Local device-free FAST on code revision [`3b4b13e`](https://github.com/vincentteuben/PocketOS/commit/3b4b13ed4c2dbb1aea3ca485547f4d18c3fab2bd) on 2026-12-24: 205 Foundation tests / 44,541 assertions and 11 VM tests / 234 assertions, zero failures; Time, clock outlines, PocketGUI, RIDDIM and native graphics suites passed. Offline contract coverage verified 29 contracts, 87 callable operations and five Store files. One optional app-design rendering test was skipped by the default FAST configuration. Physical Tab5 FPS and acceptance remain separate.

No new physical hardware, performance, or LLM-provider acceptance is claimed. A merged PR or successful CI workflow alone does not establish hardware acceptance.

## Journal — fictional office vignette

CP sets a single chip in the middle of Eline’s design. “One core. Every pixel counts.” Lotti wijst naar de drie kleuren: “Protect di pixels, mi friend!” Frank legt het contractboek ernaast. Bob houdt de groene stift nog even vast. De volgende stop is de echte TAB5.

## Archive

- Artwork: `journal/2026-12-24_sprint_crown.png`
- Original vector illustration rendered to PNG: 1200 × 1200
- SHA-256: `07467baac6aec85ab65cf3b9ef77a2cc57006d0980e3733e4440188d5e889da1`
- Git blob: `73970146c7e4737a8f683dbb9c49ff7d1b52aadf`

❤️💛💚 0x1337 — Hey ho, let's go!

## Later milestone — Smooth as Silk

The second milestone on 24 December earned a separate [Smooth as Silk companion crown](2026-12-24_smooth-as-silk_sprint_crown.md), following the protected merges of #102 and #103, 13/13 successful main push workflows and Vincent's reported 15-minute TAB5 stability. The original Single-Core Crown above is unchanged; the companion journal records exact CI, FAST and remaining physical measurement limits.
