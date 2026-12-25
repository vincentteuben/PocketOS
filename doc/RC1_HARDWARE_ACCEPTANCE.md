# RC1 hardware validation — owner checklist

Use the source SHA recorded in [RC1 readiness](RC1_READINESS.md) and the
matching green firmware artifact/boot manifest. The test notes below are
**pending** until Vincent records actual observations. No device is flashed by
CI; do not erase flash, format media, overwrite existing user files or force
unsupported peripherals as part of acceptance. Back up before any flash.

## Record for every device

- Date, model/revision, firmware source SHA, CI run/artifact or local build
  hash, actual profile, power source, display orientation and app settings.
- PASS / FAIL / N/A (unsupported capability with reason) for each relevant
  row; serial logs, short observations and optional photos. Compare like-for-like
  performance measurements and record FPS and P95/P99 where available.
- Repeated cold boot, normal app start/exit and responsiveness. Run a suggested
  15-minute ordinary-use soak per device and note any reset, hang, sound crackle,
  unexplained allocation growth or visual regression. The duration is a
  proposed repeatable smoke/soak target, not a measurement already performed.
- Unexpected failure of a supported capability is a release-blocking defect:
  record and send it for a minimal fix, affected CI rerun and device retest.

## TAB5 — native PlatformIO `tab5`

From the selected revision, use `sh build.sh tab5 pio-build` to compile, and
`sh build.sh tab5 pio-flash` to upload only when the owner is ready. The default
profile is `camera-ppa-offline`. For internal IDF profiles and accessories see
[the native guide](../src/platform/tab5_native/README.md). The optional C6 radio
is excluded by default; do not treat internal compile profiles as ready to ship.

| Test | Expected observation | Result |
| --- | --- | --- |
| Boot and reset | Normal Silk boot/launcher; no unexpected reset; record serial startup and heap information | Pending |
| `vmcheck verbose` | 22/22 opcodes, 87/87 contract IDs, 6/6 guards; record actual timings | Pending |
| Input / launcher / System / Pulse | Current documented controls, all four orientations, touch corners and input selection; repeated home/relaunch works | Pending |
| Graphics / profiler | RGB565 colors and text intact, no stale/tearing or distorted pixels; compare Launcher, Video, Fountain and FENIX portrait/landscape, record profiler timings | Pending |
| Audio / sensors | Exercise supported speaker, microphone, IMU, power and orientation pages; report provider availability and audible results | Pending |
| Storage | Follow [the SD acceptance fixture and fallback cases](TAB5_SD_ACCEPTANCE.md); check normal app-owned save/reopen on spare backed-up media where supported | Pending |
| Optional hardware | Camera preview and other enabled Hardware pages only where supported and accessories present; log readiness/error state, not assumed success | Pending |
| Sustained operation | Suggested 15-minute ordinary-use soak, return to Launcher and repeat vmcheck | Pending |

## Other maintained physical targets

| Target | Tests on real hardware | Result |
| --- | --- | --- |
| Cardputer ADV | [Target guide](../src/platform/cardputer_adv/README.md); boot, keyboard focus/page navigation, rotation, SPECTACLE/FENIX, speaker and IMU where supported, repeated app exits and soak | Pending |
| Waveshare AMOLED 1.8 V1 | [Target guide](../src/platform/waveshare_amoled_18/README.md); first-light, touch edges/rotation, brightness, themes, Hello/Fountain/Animation, USB reconnect, RTC rollover/retention, optional read-only SD, soak; disabled peripherals excluded | Pending |
| Android native APK | [Target guide](../src/platform/android/README.md); normal install/build, launcher/touch scale, rotation/pause/resume, audio/RIDDIM, app-private storage and alarm behavior while resumed, soak | Pending |
| iPad/Safari | Official browser runner with matching `boot.json`, manual touch and Magic Keyboard, Home/Pulse/page gestures, resolution, RIDDIM audio, animation and soak | Pending |
| Ubuntu and Windows physical desktops | Current tested native builds, screen/window/fullscreen, keyboard and input, theme/animations, audio, available storage, app restart and ordinary-use soak | Pending |

Emulated Chromium/WebKit, native hosted tests and compile-only firmware jobs
are software evidence, not observations of these devices. Experimental
ports and unsupported feature combinations are outside the frozen RC1 scope.

## Sign-off

Record each device's result with its exact build. Hold RC1 for any failed
required case; repeat after affected fixes. No blank or pending required row
is a pass. Physical acceptance must be attributed to the actual tester.
