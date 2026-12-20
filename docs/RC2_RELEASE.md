# PocketOS V1.1 RC2 — source candidate

2026-12-20. Based on the supplied RC1 archive, SHA-256
`34dd87daac107ba950442b1ad41ddcc9da6b2f3d5df4a19e7791ca31db1911b2`.
RC1 was not overwritten. The OS semver/public ABI remains 1.1.0;
RC2 is an archive release label.

## What was validated

| Gate | Result |
|---|---|
| Original core suite (58 tests), NULL and settings matrix incl. Tab5 | PASS |
| Core coverage | PASS — 82.98%, gate 65% |
| Public API freeze | PASS — c40da259547c… |
| Tab5 portable logic | PASS — 18,435,414 assertions including all pixels/rotations, partial damage, touch, decoding, audio, path validation and mock PPA failure/corruption fallback |
| Tab5 portable ASan/UBSan | PASS, LeakSanitizer disabled because this execution host cannot run LSan under tracing |
| Display acceptance (5 profiles) and serial-only | PASS |
| Host performance (31 benchmarks) | PASS |
| Reference freestanding: compile, CRT-free link, no undefined symbols, runtime smoke | PASS (host architecture, not ESP32-P4) |
| Deterministic PPM golden SHA-256 | PASS |
| Kiosk, seven SDK examples | PASS |
| Desktop SDL compile and link | PASS, no interactive run |
| Core + acceptance ASan/UBSan | PASS, LeakSanitizer disabled |
| Subsystem dependency boundaries | PASS |
| Full release-host invocation / generated report reproduction | Not run as a combined gate; individual executable gates above passed |
| IDF default and optional-configuration firmware compile | BLOCKED — IDF/toolchain not installed |
| Physical Tab5 acceptance and ESP32-P4 benchmark | NOT RUN |

Host compiler was Debian GCC 14.2.0. Original scripts prefer clang,
unavailable in this environment. The included GCC compatibility wrapper
reproduces the flags used for the RC1 and RC2 core runs; it does not skip
tests. The existing SDL REPL loop signed/unsigned comparison was made explicitly size_t for GCC. The Tab5 logic test uses GCC directly. To repeat:

```sh
python3 tools/check_public_api.py
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh test
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh acceptance
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh performance
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh freestanding
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh ppm
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh kiosk
CXX="$PWD/tools/rc2_gcc_compat.sh" sh tools/check_examples.sh
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh desktop --no-run
CXX="$PWD/tools/rc2_gcc_compat.sh" sh build.sh sanitizer
sh tools/check_dependencies.sh
sh build.sh tab5 test
```

The existing RC1 generated reference documents and dependency evidence are
preserved as historical RC1 evidence. This document and the Tab5 README are
authoritative for RC2. The new GitHub workflow gates a real ESP-IDF build on
the configured CI runner; it has been added to the archive, not executed or
pushed to any remote.

## Scope of native separation

Inspection of RC1 confirmed the supplied archive already had a standalone
platform ABI and software Core, not a mandatory RAITH build dependency.
RC2 therefore does not remove a working RAITH dependency from RC1: it adds
a separate Tab5 platform that builds directly against PocketOS, reuses the
canonical source manifest, and has no RAITH/Arduino/LVGL dependency. The
existing public API checksum stays fixed. No other repository was modified.

The target is a **native ESP-IDF source implementation**, not yet fully
functional or firmware-qualified. See the [peripheral acceptance
matrix](../src/platform/tab5_native/README.md), which explicitly lists
what was implemented, unverified, or remains missing.

## Next phase: freestanding ESP32-P4

The existing portable reference now passes its CRT-free build and runtime
smoke test on this host. It is not a P4 firmware image. Keep the newly added
ESP-IDF target as a reference and develop a second target (suggested name
`tab5_freestanding`), so regressions cannot erase first light.

1. Cross-compile the reference runtime for RV32 and validate the linker map,
   ELF entry, ELF architecture, absence of dynamic symbols and undefined
   imports. Establish bootloader/image format without altering eFuses.
2. Implement reset/vector/trap entry, stack/BSS/data initialization, P4
   GPIO and timer/CSR bootstrap, watchdog and UART. Gate first light with
   explicit measured serial evidence.
3. Add PSRAM initialization, timing/cache/DMA ownership, then DSI PHY/DPI
   and panel I2C sequence. Use Core's CPU-only RGB565 present first; compare
   against native IDF reference frame/touch results before adding PPA.
4. Add IRQ/DMA ownership, I2C devices, SDMMC, I2S and codec, RTC, sensors,
   power, then CSI/USB/RS485. Use independent tests and hardware fixtures
   for each, and a cooperative scheduler or bounded event loop.
5. Bring up the C6 separately as a radio coprocessor. It will still run
   its own firmware unless replaced deliberately; freestanding P4 does
   not imply a freestanding C6. No claim of RF firmware independence.
6. Require deterministic hardware benchmarks, reboot/battery soak and all
   peripheral acceptance before declaring it complete.

No freestanding P4 startup, cache/clock initialization, DSI or hardware
drivers have been verified or supplied in this release. They are the next
implementation stage, not a relabeling of ESP-IDF/FreeRTOS.
