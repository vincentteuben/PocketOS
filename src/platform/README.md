# PocketOS build targets

Every directory below `src/platform/` is a self-contained **target**.

A target owns:

- its platform implementation (`pocket_os_platform_*.cpp`),
- `pocket_os_settings.h` (compile-time feature selection),
- its build entrypoint (`build.sh`, `platformio.ini`, or both),
- target-only dependencies.

With no arguments, the repository-root `build.sh` runs `a-shell_gtest`, runs
the optimized `performance` target, then builds and launches desktop SDL. Each
stage gates the next. Explicit target arguments still dispatch directly to one
target; `desktop`, `linux`, `windows`, `macos`, `osx`, and `sdl32` select the
same portable SDL backend.

## Current targets

### `linux_sdl`

Ubuntu desktop target. Builds and launches a 368x448 RGB565 device window and
a 720x560 Core-rendered REPL window in one SDL2 process. It supports
mouse/finger touch, Left/Right buttons, audio output/capture, RTC, host storage,
stdout serial, simulated IMU and simulated asynchronous network discovery.
SDL keyboard events feed the REPL directly; logs stay in the invoking shell.
SDL2 is loaded dynamically, so SDL development headers are not required.

The SDL, GTest and Waveshare profiles enable the same 28-app catalogue with
`LAUNCHER` first. Left/Right buttons or horizontal swipes navigate apps; a
top-edge downward swipe opens the round quick-action controls.

### `acceptance` (repository root)

The repository-level acceptance target compiles a serial-only image plus five
native display profiles from 1BPP through RGB888. It executes scripts through
the kernel REPL and validates generated video bytes and image artifacts.

### `a-shell_gtest`

Portable clang/WASI target. Builds the three relocatable libraries, executes
all unit tests, cross-checks the NULL target, validates every platform settings
header and reports Core coverage with LLVM tools or a GCC/gcov fallback.

### `performance`

Optimized dependency-free host benchmark target. It executes the same fixed
31-case memory/Core/graphics suite as the on-device `PERF` app, prints the
categorized calls-per-second report and writes `build/performance.txt`.

### `null`

Minimal deterministic host target. It has no hardware dependencies. VIDEO,
its telemetry service, THEME and SERIAL are enabled so the Core can boot and
render, while the default app set is reduced to `HELLO`. This target is expected
to remain buildable everywhere a C++17
compiler exists.

### `ppm_800x480`

Dependency-free screenshot target. It boots a minimal VIDEO/THEME/HELLO image,
writes `build/screenshot.ppm` in P6 format and compares its SHA-256 against the
checked-in golden signature.

### `freestanding`

CRT-free compiler/linker target. It supplies the C, formatting, math and C++ ABI
helpers used by PocketOS, links a static executable ELF through a custom linker
script and rejects any unresolved symbols.

### `waveshare_esp32s3_1_8_superamoled`

Arduino/PlatformIO hardware target. It boots the complete catalogue into the
`LAUNCHER` app and remains explicitly selectable from the root dispatcher.
Enter the directory and run:

```sh
pio run -t upload
pio device monitor -e esp32s3
```

or from the repository root:

```sh
sh build.sh waveshare upload-monitor
```

The hardware build filters every other platform directory, so exactly one
`pocket_os_platform_default()` implementation enters the firmware image.
