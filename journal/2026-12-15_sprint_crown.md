# 2026-12-15 — Sprint crown: graphical stability and hosted parity

Eline and Jan celebrated the recovery of the profile L desktop and WASM
regressions. Frank requested permanent crown archiving in the repository.

## Evidence

- [80aa127](https://github.com/vincentteuben/PocketOS/commit/80aa1270d26073b7d2a0ed34b8468a56a6952c6a): all ten triggered workflows passed, including TAB5 SD.
- [d45d087](https://github.com/vincentteuben/PocketOS/commit/d45d087beca5224420f9add61a61a0396d21a5b4): independent font coverage reference; normal and sanitizer Foundation jobs passed.
- [73e95c4](https://github.com/vincentteuben/PocketOS/commit/73e95c4c84c4a1b37d9cb43cee31a6c64fcb13a5): host PNG geometry, CRC and stored-block unit coverage; nine triggered workflows passed.
- [f93b540](https://github.com/vincentteuben/PocketOS/commit/f93b540be47be6f38fea1d0997c46492326f2b21): nine triggered workflows passed. TAB5 SD was not triggered by these desktop-only changes.
- [Linux hosted acceptance](https://github.com/vincentteuben/PocketOS/actions/runs/49536839265): optimized, sanitize and sanitize-sdl jobs all passed and produced artifact bundles.
- [Windows hosted acceptance](https://github.com/vincentteuben/PocketOS/actions/runs/49536839125): passed.

Both hosted runners now publish the same nine named visual artifacts. This
does not assert that the Windows and Linux captures are byte-identical, or
that physical display/audio acceptance has been completed.

## Crown archive status

Expected repository path: `journal/2026-12-15_sprint_crown.png`.
Original local PNG: 2,499,806 bytes.
SHA-256: `fd43350b983a34fdee4bcdb3af697e0e29c2991e4c554206737abf074e3054bd`.

**Pending binary upload:** the original was rendered and saved in the chat's
working filesystem. The PNG has not yet been committed to GitHub. Verify the
above digest after uploading it; this Markdown entry is not the crown itself.

### Archive reconciliation — 2026-12-24

The repository now contains [an archived image](2026-12-15_sprint_crown.png) (720 × 480, 346,329 bytes) titled RIDDIM CROWN. Its SHA-256 is `f8cb5e309ae1afab6c008f3059465a071db0f1c7b38536f805e0713d8ae5e0e5` and Git blob is `09e5e1584fadcf1547f6beb618d01dcbfc2755e4`. It is **not** byte-identical to the pending original recorded above. The existing image is preserved; the earlier graphical-stability illustration has not been recovered or verified.

❤️💛💚 0x1337 — Hey ho, let's go!
