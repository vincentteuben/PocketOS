# PocketOS 1.1 RC3 — native Tab5 source candidate

Date: 2026-12-20. Input: V1.1 RC2 archive SHA-256
`514c07f08ba1436987c46553a9b06c5e256aaa765e3e51e1d61a5653e305a14f`.
RC2 is unmodified. RC3 changes neither the board-independent resource headers
nor the existing PocketOSPlatform and pure-C application ABI headers.

**Release boundary:** this is source, not a qualified firmware image.
ESP-IDF 5.5.x and a physical Tab5 were unavailable. The IDF command exited
with its toolchain prerequisite error; there is no evidence of a successful
target compile, hardware run, physical benchmark, or full feature coverage.
Even the default firmware configuration requires target validation.

## Architecture

Native C++ app -> PocketOSAppContext::peripheral -> permission/shape/version
validation -> optional Provider -> native board adapter -> ESP-IDF services.

The semantic C++ extension lives in src/pocketos/peripheral.h. Use
PocketOSPermissionPeripherals in the app manifest. Provider Version=1,
explicit bounded input/output lengths, operation-specific POD structures,
status, byte count and release callback. Unknown/absent providers return
Unsupported; callers without permission return Denied; malformed request or
provider response is rejected. Failed outputs are cleared. The provider
release callback ends exclusive activities on app exit. Native applications
share address space; permissions are not process isolation. No new C ABI
operations are introduced. The aggregate public API checksum is deliberately
updated to match the additive C++ API and new public header.

See the platform README for configuration and physical acceptance. The native
Hardware application is included in the Tab5 app catalogue, and its pages use
this provider, not ESP-IDF headers. Other targets need not install a provider.

## Source capability and boundaries

| Hardware | Source functionality | Remaining work |
|---|---|---|
| P4/PSRAM, MIPI DSI, touch and backlight | RC2 native boot, RGB565 framebuffer/present, touch mapping, brightness | physical boot/panel revision, performance, power-loss and soak |
| BMI270 | RC2 accelerometer and gyro through existing sensors | physical orientation/calibration |
| ES7210/ES8388 | mic level, PCM record/play (16 kHz stereo blocks), bounded 8192-frame WAV demo and file save, speaker tone/volume | physical codec routing, clipping, headphone switch, sample rates/channel options, longer recordings |
| CSI camera | opt-in native capture, RGB565 128x96 thumbnail preview and PPM save | format negotiation and physical sensor validation; full-resolution still/video not implemented |
| Wi-Fi ESP32-C6 | scan, select SSID, RAM-only credentials, join/leave, bounded network request | physical hosted link, credentials persistence/enterprise provisioning not implemented |
| BLE ESP32-C6 | optional scan, peer selection, connect/disconnect and bounded characteristic discovery, basic GATT read/write | matching C6 firmware, physical link; pairing/bonding, notifications, long values not implemented |
| SDMMC | scoped FAT I/O, explicit remount, file readback | card removal/power-loss and full-card validation; non-atomic writes |
| USB host | optional boot keyboard/mouse reports and FAT mass storage file access | physical enumeration, detach/recovery; other device classes not implemented |
| USB serial/JTAG | RC2 serial REPL/console | actual reconnect/unplug and battery operation |
| RS485 | optional explicit send/receive, bounded bytes | external loopback and direction validation |
| Grove | dedicated I2C transaction, probe/read/write | external bus validation; M5Bus general GPIO/SPI/UART not implemented |
| RTC | BCD calendar read/set, explicit invalid voltage recovery | physical oscillator, battery backup, RTC alarms/wake not implemented |
| Power | bus/shunt raw readings, expansion supply, charge enable, antenna selection, expander charge and headset state | physical polarity/calibration; SOC, source, fast-charge/hard power-off/wake not implemented |
| PPA | optional exact full-frame rotate with CPU fallback; fill and opaque blit diagnostics with comparison | actual measurements and compile; no general accelerated renderer fill/alpha-blend |

USB host and RS485 share a board control pin and are configured exclusively at
boot. No C6 reflash or card formatting is performed. No vendor application
runtime (RAITH, Arduino, LVGL, SDL) is required on Tab5. ESP-IDF/FreeRTOS is
still required: freestanding P4 remains a separate follow-up.

## Actual verification

- Core gate: 58 tests, 2,155 assertions, 0 failures; Core line coverage 82.85%.
- Rotation/damage and fallback host logic: 18,435,414 assertions per run,
  normal and ASan/UBSan.
- New peripheral contract/date/image/HID host logic: 109,642 assertions per
  run, normal and ASan/UBSan.
- New native Hardware app integration: 205 assertions per run, normal and
  ASan/UBSan, real Core + simulated touch + mock provider/filesystem. Exercises
  app operations, WAV/PPM, readback and app release. This is not a hardware test.
- Acceptance display configurations and serial-only: PASS.
- Golden PPM, dependency boundaries, seven SDK examples and existing
  freestanding reference build/runtime smoke: PASS.
- Public API checksum: PASS (intentional RC3 baseline).
- ESP-IDF target compile: BLOCKED, toolchain not installed.
- Physical peripherals/PPA FPS: NOT RUN.
- Full release-host/embedded release and physical attestation: NOT claimed.

Logs in docs/rc3-evidence. Compiler GCC 14.2.0. The portable integration
sanitizer build uses -O0 to avoid GCC optimization-specific warnings in
pre-existing logging/theme code. Existing checksum-named release reports
are historical; do not treat them as RC3 test evidence.

## Next release gate

Run all three IDF configurations in CI or on a machine with ESP-IDF 5.5.2,
resolve/lock dependencies, then run each row of the actual board acceptance
matrix. Retest both board/panel revisions, shared port modes, storage removal,
sleep/power, codec and network coexistence. Record firmware SHA and actual
device timings. Implement the outstanding features before declaring complete
Tab5 support. Do not distribute RC3 as a binary or validated production image.
