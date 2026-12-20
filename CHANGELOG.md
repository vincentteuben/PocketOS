# Changelog

All notable PocketOS changes are documented here.

## 1.1.0 RC4 — ESP-IDF-first source candidate, 2026-12-20

- Six isolated IDF 5.5.2 profiles, Kconfig validation and CI artifacts.
- Native camera dequeue timeout and negotiated full-frame PPM capture;
  serialized SD access.
- Native M5-Bus GPIO/SPI/UART, daily RTC alarm, BLE pairing initiation and
  bounded notification access.
- Host regression/sanitizer tests, benchmark parser, physical checklist,
  additive public API and reproducible archive source manifest.
- Real IDF target compile and physical Tab5 acceptance remain outstanding.

## 1.1.0 RC3 — source candidate, 2026-12-20

- Added optional versioned permission-checked native peripheral provider,
  independent of RAITH and of board-specific headers.
- Added native Tab5 Hardware app and board adapters for bounded PCM, CSI
  thumbnails, Wi-Fi provisioning, BLE scan/basic GATT, USB HID and FAT storage,
  RS485, Grove I2C, RTC, power controls, and PPA diagnostics.
- Added end-to-end app/host tests, validation and sanitizer coverage.
- The existing platform, resource and C application ABI headers are unchanged;
  the aggregate public API checksum was intentionally updated.
- IDF compilation and physical qualification are still outstanding; see
  docs/RC3_RELEASE.md for supported operations and omissions.

## 1.1.0 RC2 — source candidate, 2026-12-20

- Added native ESP32-P4 Tab5 target consuming the canonical PocketOS manifest,
  separate from third-party application/graphics runtimes.
- Added portable RGB565 damage and rotation, touch mapping, sensor decoding,
  confined SD I/O, audio tone/peak logic, USB/RS485 mode exclusivity and
  optional PPA full-frame rotation with verified software fallback.
- Added Tab5 host regression tests, CI compile configurations, hardware
  acceptance instructions and serial presentation benchmarks.
- Public API checksum unchanged. Software reports unknown battery SOC/source
  rather than inventing a value. Reference freestanding runtime smoke test
  now compiles with freestanding semantics under GCC as well. Fixed a signed/unsigned comparison in SDL REPL input to pass GCC compilation.
- Firmware compile and physical acceptance are outstanding; no binary
  or claimed device benchmark accompanies this candidate.

## 1.1.0 - 2026-08-24

### Added

- Versioned pure-C Application ABI with opaque handles, POD values, capability
  discovery, explicit buffer lengths and permission-aware I/O.
- Generic bounded application-instance runtime contract for native and `.pos`
  backends.
- Deterministic bounded PocketVM with validated lifecycle entrypoints,
  fixed memory, instruction budgets and a VM-only Hello World example.
- Automated subsystem dependency-boundary checks and a canonical source
  manifest.

### Changed

- Core, drivers, services, resources and applications now own direct subsystem
  directories; every built-in app is ordinary `.cpp`, with no `.inc` sources.
- V1.0 rendered output hashes are frozen as refactor regression evidence.

## 1.0.0 - 2026-08-21

### Added

- Portable Core, target-selected drivers/services/apps and a narrow platform ABI.
- RGB565 graphics, PocketGUI objects, Silk navigation/chrome, gestures, quick actions and notifications.
- Public app manifests with app/display versions, minimum OS versions and semantic required/optional capabilities.
- Permission-gated network, FAT-style storage and fixed-ring IPC APIs with 256-byte app-private storage.
- Core REPL, runtime `.pos` graphics/GUI script packages, executable rendering documentation and performance tests.
- Linux SDL, Waveshare ESP32-S3 AMOLED, NULL, PPM, freestanding, A-Shell test and single-app kiosk compositions.
- Unit, acceptance, coverage, sanitizer, golden-image, SDK-example, packaging and hardware-attestation release gates.

### Known limitations

- Native apps are firmware components in one address space; there is no MMU-backed process sandbox or dynamic native loader.
- `.pos` is an unsigned, bounded runtime script package, not a compiled PocketOS app. It can execute only the graphics/GUI REPL subset.
- Linux SDL is verified. Windows and macOS SDL are implemented but not release-verified for 1.0.
- Waveshare release status requires a PlatformIO build and physical hardware checklist from the exact release commit.

### Planned for 1.1

- Cryptographically signed package manifests and payload verification.
- Online native-app build service, persistent Wi-Fi UI, OTA/update services and additional hardware ports.
