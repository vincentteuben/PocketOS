# PocketOS V1 refactor baseline

This file freezes the observable V1 reference used by the architecture
refactor. Behaviour and rendered output must remain identical until the
mechanical migration and ABI adapters are complete.

Baseline captured on 2026-08-24 with `sh build.sh release-host`:

- public API checksum: `26708fc2cf7e`;
- unit tests: 55 tests, 2143 assertions, 0 failures;
- core line coverage: 82.96%;
- ASan and UBSan: PASS;
- acceptance: five display profiles and serial-only profile PASS;
- performance, freestanding, kiosk, SDK examples and Desktop SDL: PASS.

## Golden rendered artifacts

| Artifact | SHA-256 |
| --- | --- |
| `src/platform/ppm_800x480/build/screenshot.ppm` | `b6e577f9ee82ebc06b1a018e1587795dc46cb2a8aa1f5099f482f01abe60ad42` |
| `acceptance/build/validation.ppm` | `16a2c9b24ef9abe8b80cc01da18152e5372698853c03518d105473ad4fcbe311` |
| `acceptance/build/mono_128x64_2btn.pgm` | `0d365fd4c7324f426d3ad15fd280fa6d21f044346d065ae8b7ea00f083d48e60` |
| `acceptance/build/epaper_250x122_4btn.pgm` | `270ec2cb6c7f3797e3d2943dfa0852784c7a93449c646deebd3c7a5a9f81b70a` |
| `acceptance/build/rgb565_448x368_2btn.ppm` | `9c750609628f9a34de9da80992317d2f64687ee0a9ec3ebfac9ee4625c97621f` |
| `acceptance/build/rgb565_800x480_8btn.ppm` | `c5122bc8bb9a19b7c4ecee15a56ed09db83b84d1208daf67bdd48f402d0ee1a6` |
| `acceptance/build/rgb888_1280x800_32btn.ppm` | `5618ddf465c61dd9bbe3cefc99aba74e16032b558dfb07c801940d8815ba8267` |

Embedded physical acceptance is intentionally not recaptured during a dirty
refactor. Existing evidence remains authoritative until a clean-tree release.
