# Fullscreen — acceptance card (26 December 2026)

This is the engineering record accompanying the fictional Whole Screen Crown journal. It is not a full RC1 release qualification.

## Accepted milestone

Vincent explicitly permitted one exception to the RC1 feature freeze: a host-side FULLSCREEN control for the browser runner, preserving the PocketOS Core and contracts. He subsequently confirmed **“Werkt op mijn ipad!”** in the project conversation. This is physical iPad acceptance of fullscreen only; the precise browser mode (native Fullscreen API or viewport fallback) and individual device scenarios were not separately reported by the maintainer.

- [PR #116](https://github.com/vincentteuben/PocketOS/pull/116), approved head [`ce755fa`](https://github.com/vincentteuben/PocketOS/commit/ce755fa50a1a4cfe6896baad0170afb1f45d0546).
- Merged code revision [`c6fdbf5`](https://github.com/vincentteuben/PocketOS/commit/c6fdbf5e34010d971c997e8382b6b60b4a271d0a).
- Only browser host HTML, browser regression test, CONTROLS.md and RC1 readiness documentation changed. No Core, contract, VM, app or firmware change.
- FAST passed on the fullscreen implementation. Browser regression verification covered Chromium and mobile-emulated WebKit, including native fullscreen and fallback; emulation is not a physical iPad.
- GitHub Actions: **14/14 returned PR workflows succeeded**, including [acceptance](https://github.com/vincentteuben/PocketOS/actions/runs/51880275274) and [interactive WASM](https://github.com/vincentteuben/PocketOS/actions/runs/51880275255).
- **13/13 returned main push workflows succeeded**, including [acceptance](https://github.com/vincentteuben/PocketOS/actions/runs/51881137550) and [interactive WASM](https://github.com/vincentteuben/PocketOS/actions/runs/51881137547). Both published browser variants were verified against the merged build identity.
- [Browser HiDPI runner](https://vincentteuben.github.io/PocketOS/hidpi.html?v=c6fdbf5e3401).

## Archive and remaining scope

- Original AI-generated commemorative PNG, 1254 × 1254; Eline × Lisa (fictional personas). SHA-256 `d80747eec47115c55f2033f28b995c8c6b71f7bcdc4a8ba4612d2bdeb6034c01`; Git blob `4750b4d0025efe0047450653cf16bb1014b9da73`. Compared visually and by Git blob against earlier main-branch crown artworks.
- Fullscreen has its own date-qualified companion crown to avoid a filename collision with the separate post-RC1 Text sprint's 26 December Stiltekroon. Neither that branch nor older journal artworks is changed.
- This journal-only addition changes no release code. Firmware rebuilds are not required for journal-only main pushes; skipped workflows on the journal commit are not additional PASS results.
- The RC1 freeze remains active. All other physical acceptance criteria remain as recorded in [RC1 readiness](../doc/RC1_READINESS.md); no release tag or general hardware sign-off is claimed.
