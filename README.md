<p align="center"><img src="docs/assets/pocketos-logo.svg" width="320" alt="PocketOS"></p>

# PocketOS

PocketOS 1.1.0 is a small, bounded C++ operating-system framework for desktop simulation and embedded devices. One portable Core owns graphics, PocketGUI, Silk, services, app composition and the REPL; targets provide concrete hardware through explicit subsystem ABIs.

## Architecture in 30 seconds

```text
compiled apps -> services -> drivers -> platform
       |             |
       +-> PocketGUI +-> Core graphics -> RGB565 framebuffer
       +-> Silk gestures, HOME, chrome, notifications and transitions
```

Apps request semantic capabilities such as video, touch or network through a public manifest. Permissions separately control operations such as HTTP, storage and IPC. Native apps are compiled into the firmware and share its address space; permissions are API checks, not process isolation.

## Supported targets

| Target | 1.1 status | Verification |
|---|---|---|
| Linux SDL | Supported | Built and acceptance-tested on Linux |
| M5Stack Tab5 (ESP32-P4) | RC4 source candidate, not qualified | Native app integration, host logic and fallback tested; IDF compile and physical acceptance pending |
| Waveshare ESP32-S3 1.8-inch AMOLED | Supported | PlatformIO compile plus mandatory physical checklist |
| NULL | Supported | Built and smoke-tested in the unit gate |
| PPM 800x480 | Supported | Deterministic golden SHA-256 |
| Freestanding | Reference target | CRT-free compile/link and runtime smoke test |
| A-Shell/iPad | Test target | Portable GTest-oriented composition |
| Windows SDL | Compatible, unverified for 1.1 | Backend and loader implemented; no release-host evidence |
| macOS SDL | Compatible, unverified for 1.1 | Backend and loader implemented; no release-host evidence |

## Build

Prerequisites are a C++17 compiler, Python 3, `git`, `sha256sum`, and SDL2 at runtime for the desktop simulator. PlatformIO is additionally required for Waveshare firmware.

```sh
sh build.sh test
sh build.sh desktop --no-run
sh build.sh release-host
```

`release-host` runs unit tests, coverage, acceptance, performance, PPM golden, freestanding, kiosk, examples, SDL and ASan/UBSan. `sh build.sh release` additionally requires a successful Waveshare compile and current physical-hardware attestation.

## RC4 — native Tab5

The native target is an independent ESP-IDF project under
`src/platform/tab5_native/`. It consumes the canonical PocketOS sources and
owns its own RGB565 framebuffer. RAITH, Arduino, SDL and LVGL are not required
by this target. It is **not yet bare metal**: ESP-IDF and its FreeRTOS runtime
are prerequisites. RC4 extends the optional versioned native C++ peripheral provider; existing platform, resource and pure-C application ABIs are unchanged. The public header checksum was intentionally updated. The native Hardware app exposes the implemented operations.

```sh
sh build.sh tab5 test                 # Linux host, no ESP-IDF
. /path/to/esp-idf/export.sh          # ESP-IDF 5.5.x, P4 toolchain
sh build.sh tab5 matrix              # six separate IDF 5.5.2 profile builds; no flash
```

See [RC4 release status and test evidence](docs/RC4_RELEASE.md) and
[Tab5 platform and physical acceptance](src/platform/tab5_native/README.md).
The source candidate must pass the native compiler and actual board acceptance
before it may be called firmware-qualified.

## Hello World

```cpp
#include "pocketos/app.h"

void hello_world(PocketOSAppContext& app) {
    app.clear(app.theme_color(PocketOSThemeColor::Background));
    app.center_text("Hello World!", 176, PocketOSTextSize::Normal,
                    app.theme_color(PocketOSThemeColor::Text));
}
```

See [PocketOS.md](PocketOS.md) for the complete architecture and operating contract. The checksum-named API and technical reports are generated against the current public header and source manifest. Use RC4 release notes for exact target qualification; [CHANGELOG.md](CHANGELOG.md) contains release notes.

## License

PocketOS is available under the [MIT License](LICENSE).
