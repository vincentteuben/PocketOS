# PocketOS 1.1.0 - the PocketOS bible

PocketOS is a deliberately small, freestanding-oriented C++ operating-system showcase for embedded devices. The project is designed so that the **same Core, drivers, services, graphics engine, GUI and applications can be compiled against completely different targets** without leaking target SDKs into the OS.

The source tree now has two independent structures:

1. the **OS architecture** (`core`, `drivers`, `services`, `apps`), and
2. the **build target architecture** (`src/platform/<target>`).

A target owns the compiler/toolchain integration and a `pocket_os_settings.h` file that composes the OS image for that target.

---

## The one dependency rule

Dependencies point downward only:

```text
                              PocketOSAppContext
                               /              \
                    service API                rendering API
                         |                          |
                         v                          v
                     services                  PocketGUI
                         |                          |
                 driver registry                   v
                         |                    Core graphics
                         v                          |
              platform-neutral drivers             v
                         |                 Core RGB565 framebuffer
                         +------------+-------------+
                                      |
                                      v
                            PocketOSPlatform ABI
                                      |
                                      v
                     hardware / SDL / file / tests / NULL

Core owns lifecycle, scheduling, registries, shell state and presentation.
```

Important consequences:

- applications never include Arduino, ESP-IDF, display-controller headers or platform headers;
- services never call a concrete platform;
- PocketGUI never draws through a hardware SDK;
- the platform never owns circles, fonts, buttons or list views;
- the VIDEO driver blits Core-rendered pixels to the selected target;
- target build scripts and SDK files live inside the target directory.

---

# Repository layout

```text
PocketOS/
├── build.sh                         test-gated root build pipeline/dispatcher
├── Makefile                         optional convenience wrapper
├── PocketOS.md                      this document
├── todo.md
├── scripts/                         executable REPL/PocketOS scripts
├── acceptance/                      six end-to-end platform profiles
├── tests/
│   └── ...
└── src/
    ├── main.cpp                     intentionally tiny
    ├── apps/
    │   ├── pocket_os_apps.cpp       small target-selectable catalogue
    │   ├── 0_necessities/           launcher, fullscreen frame, catalogue
    │   ├── 1_core/                  Core and RAM
    │   ├── 2_drivers/               one application per driver
    │   ├── 3_services/              one application per service
    │   ├── 4_os/                    OS tools, REPL and app store
    │   └── 5_default/               demos, Flappy, domotica and IPC examples
    ├── pocketos/
    │   ├── pocket_os.h
    │   ├── app.h
    │   ├── gui.h                    object-oriented PocketGUI API
    │   ├── platform.h
    │   ├── performance.h            shared benchmark API and result contract
    │   ├── repl.h                   public kernel REPL/introspection API
    │   ├── resource.h               typography/icon/image descriptors
    │   ├── settings.h               target-settings bridge/defaults
    │   ├── internal.h
    │   ├── core/
    │   │   ├── core.h                 documented internal Core contract
    │   │   ├── pocket_os.cpp
    │   │   ├── animation.cpp
    │   │   ├── boot.cpp
    │   │   ├── registry.cpp
    │   │   ├── graphics.cpp
    │   │   ├── performance.cpp      fixed on-target benchmark manifest
    │   │   ├── gui.cpp
    │   │   ├── gui_objects.cpp
    │   │   ├── shell.cpp
    │   │   ├── repl.cpp             parser, commands and dual-display renderer
    │   │   ├── bridge.cpp
    │   │   ├── logging.cpp
    │   │   ├── context.cpp
    │   │   └── contexts.cpp
    │   ├── resources/
    │   │   ├── resources.cpp          selected system resources
    │   │   ├── fonts/                 16/32px 2BPP system font atlases
    │   │   ├── icons/                 readable 32x32 1BPP icon sources
    │   │   └── images/                generated RGB565 images
    │   ├── drivers/
    │   │   ├── drivers.h              documented internal driver contract
    │   │   ├── video.cpp
    │   │   ├── audio.cpp
    │   │   ├── input.cpp
    │   │   ├── sensors.cpp
    │   │   ├── storage.cpp
    │   │   ├── network.cpp
    │   │   ├── serial.cpp
    │   │   └── register.cpp
    │   └── services/
    │       ├── services.h             documented internal service contract
    │       ├── video.cpp
    │       ├── datetime.cpp
    │       ├── orientation.cpp
    │       ├── power.cpp
    │       ├── storage.cpp
    │       ├── network.cpp
    │       ├── audio.cpp
    │       ├── theme.cpp
    │       ├── logging.cpp
    │       ├── input.cpp
    │       └── register.cpp
    └── platform/
        ├── README.md
        ├── linux_sdl/
        │   ├── build.sh
        │   ├── pocket_os_settings.h
        │   ├── platform_sdl.cpp
        │   └── README.md
        ├── a-shell_gtest/
        │   ├── build.sh
        │   ├── pocket_os_settings.h
        │   └── pocket_os_platform_gtest.cpp
        ├── performance/
        │   ├── build.sh
        │   ├── main.cpp
        │   └── pocket_os_settings.h
        ├── null/
        │   ├── build.sh
        │   ├── pocket_os_settings.h
        │   └── pocket_os_platform_null.cpp
        ├── ppm_800x480/
        │   ├── build.sh
        │   ├── golden.sha256
        │   ├── pocket_os_settings.h
        │   └── pocket_os_platform_ppm.cpp
        ├── freestanding/
        │   ├── build.sh
        │   ├── linker.ld
        │   ├── runtime.cpp
        │   └── pocket_os_settings.h
        └── waveshare_esp32s3_1_8_superamoled/
            ├── build.sh
            ├── platformio.ini
            ├── pocket_os_settings.h
            └── pocket_os_platform_waveshare.cpp
```

The target directory is intentionally both **platform implementation** and **build target**. That keeps SDK/toolchain/configuration knowledge out of the repository root.

---

# `main.cpp`: stay boring

`src/main.cpp` still has exactly one PocketOS include and one OS instance.
Arduino targets expose `setup()/loop()`; hosted targets expose conventional
`main()` and stop only when their platform requests process exit:

```cpp
#include "pocketos/pocket_os.h"

static PocketOSPlatform platform = pocket_os_platform_default();
static PocketOS pocket_os(platform);

#if defined(ARDUINO)
void setup() { pocket_os.init(); }
void loop()  { pocket_os.loop(); }
#else
int main() {
    if (!pocket_os.init()) {
        if (platform.shutdown) platform.shutdown(platform.user);
        return 1;
    }
    while (!platform.should_quit || !platform.should_quit(platform.user)) {
        pocket_os.loop();
        if (platform.delay_ms) platform.delay_ms(platform.user, 1);
    }
    if (platform.shutdown) platform.shutdown(platform.user);
    return 0;
}
#endif
```

It does not select hardware, drivers, services or applications. The active target supplies:

- `pocket_os_platform_default()`, and
- `pocket_os_settings.h`.

Hosted targets can provide `PocketOSPlatform::shutdown` to stop asynchronous
devices and release platform resources before their runtime libraries unload.

The intention is to get from `main.cpp` into reusable PocketOS code as fast as possible.

---

# Root build: test-gated target pipeline

The root `build.sh` contains no compiler flags or SDK knowledge. With no
arguments, it runs a three-stage, fail-fast development pipeline:

1. build the `a-shell_gtest` libraries, execute all tests and produce coverage;
2. build the optimized `performance` target, execute every benchmark and
   print/save the report;
3. build and launch Desktop SDL with the complete 28-app catalogue.

No later stage runs if an earlier build, test or benchmark fails. The SDL
staged boot screen transitions into the `LAUNCHER` application.

The default development command is:

```sh
sh build.sh
```

Individual targets remain directly selectable. The SDL target also accepts the
`sdl32` alias:

```sh
sh build.sh sdl32
sh build.sh a-shell_gtest
sh build.sh performance
sh build.sh null
sh build.sh ppm_800x480
sh build.sh freestanding
sh build.sh waveshare
sh build.sh acceptance
sh build.sh release
```

Build SDL without launching:

```sh
sh build.sh sdl32 --no-run
```

Arguments after the target name are forwarded to that target. For example:

```sh
sh build.sh waveshare upload-monitor
```

`release` is the non-interactive final gate. It runs unit/coverage, acceptance,
performance, deterministic PPM and Desktop SDL build-only checks, then emits
`PocketOS_API_<checksum>.md` and `PocketOS_<checksum>.md`.

The root therefore remains stable as new platforms are added.

---

# Target settings: `pocket_os_settings.h`

Every target has its own `pocket_os_settings.h`.

This file describes the **OS image composition** for that target. Example:

```cpp
#define POCKET_OS_DRIVER_VIDEO   1
#define POCKET_OS_DRIVER_AUDIO   0
#define POCKET_OS_DRIVER_INPUT   0
#define POCKET_OS_DRIVER_NETWORK 0
#define POCKET_OS_DRIVER_SERIAL  1

#define POCKET_OS_SERVICE_VIDEO  1
#define POCKET_OS_SERVICE_THEME  1
#define POCKET_OS_SERVICE_LOGGING 0

#define POCKET_OS_APP_VIDEO      0
#define POCKET_OS_APP_TIME       0
#define POCKET_OS_APP_HELLO      1
```

`src/pocketos/settings.h` includes the target file and supplies `0` defaults for unspecified optional features.

VIDEO and applications are optional. A serial-only image can schedule drivers,
services, logs and the REPL without a framebuffer or app catalogue. Display
targets still use a Core-owned RGB565 framebuffer; the platform converts its
damage stream to the declared native 1BPP, 2BPP, RGB565 or RGB888 format.

Drivers and services are conditionally registered by their respective `register.cpp` files. Default app implementations are also wrapped in `#if POCKET_OS_APP_*`, so a one-app target **does not compile the other app implementations into its image**.

This is important for future tiny/demo/screenshot targets.

---

# Current targets

## 1. `linux_sdl` — Ubuntu desktop target (`sdl32` alias)

Location:

```text
src/platform/linux_sdl/
```

This optional desktop target builds the same modular PocketOS libraries and
links a native simulator at the exact Waveshare logical resolution:
**368×448 RGB565**.

Canonical command:

```sh
sh build.sh sdl32
```

Build without launching:

```sh
sh build.sh sdl32 --no-run
```

The SDL platform supports RGB565 video blits, mouse/finger touch, Left/Right
hardware buttons, SDL audio output and microphone capture when available, host
RTC, host free-space storage, serial-to-stdout, simulated IMU via I/J/K/L and a
deterministic asynchronous network scan. It creates a second 720x560 SDL window
for the Core-owned kernel REPL; serial/log output remains in the invoking shell.
Esc/Q in the device window exits the hosted process.

`platform_sdl.cpp` deliberately loads SDL2 dynamically, so no SDL development
headers are necessary. A normal Ubuntu runtime package (`libsdl2-2.0-0`) is
enough. Core/GUI code never includes SDL.

---

## 2. `a-shell_gtest` — portable test target

Location:

```text
src/platform/a-shell_gtest/
```

This remains the canonical unit-test/coverage target for A-Shell/WASI and other
portable Clang hosts. Invoke it explicitly:

```sh
sh build.sh a-shell_gtest
```

Its `build.sh`:

1. compiles the modular Core/drivers/services;
2. compiles the selected default apps;
3. compiles the A-Shell/GTest platform;
4. creates three pure relocatable libraries;
5. links and executes all unit tests;
6. cross-builds/runs the NULL target using NULL's own settings;
7. compiles every platform settings header and rejects a known-invalid dependency configuration;
8. reports Core coverage using LLVM tools when available, or GCC/gcov as the
   portable fallback.

The aggregate `.o` libraries are linked as pure relocatable objects
(`-nostdlib -Wl,-r`) so WASI CRT/startup symbols such as `_start` cannot leak
into them.

### Coverage

The target prefers `llvm-profdata` and `llvm-cov`. On hosts without those tools,
it rebuilds and reruns the suite with GCC coverage instrumentation and emits a
`gcov` report instead. Coverage is reported unavailable only when neither
toolchain is installed; compile/tests/NULL-smoke remain mandatory in all cases.

---

## 3. `performance` — optimized benchmark target

Location:

```text
src/platform/performance/
```

This dependency-free hosted target compiles the same benchmark manifest used
by the on-device `PERF` app with `-O2`, executes all 31 cases, prints the
categorized calls-per-second report and saves it to
`src/platform/performance/build/performance.txt`.

```sh
sh build.sh performance
```

Memory allocation/free, memory blocks, Core color/registry functions and every
substantive Core graphics operation in the manifest are timed independently.
Rates count API calls rather than pixels and are target/toolchain dependent.
The fixed result table and 64x64 RGB565 workspace avoid benchmark-framework
heap usage; only the explicit allocator cases allocate memory.

---

## 4. `null` — minimum portable target


Location:

```text
src/platform/null/
```

Build directly:

```sh
cd src/platform/null
sh build.sh
```

or from root:

```sh
sh build.sh null
```

The NULL target is intentionally deterministic, single-threaded and free of `<thread>`/`<chrono>` dependencies. It supplies an in-memory framebuffer and virtual time.

Its settings currently demonstrate target composition:

- VIDEO: on
- SERIAL: on
- hardware-oriented drivers: off
- VIDEO service: on
- HELLO app: on
- all other default apps: off

That means the NULL target is not merely a different platform backend; it is a deliberately smaller PocketOS image.

This target should remain the **always-buildable baseline** for any ordinary C++17 compiler.

---

## 5. Waveshare ESP32-S3 1.8" Super AMOLED

Location:

```text
src/platform/waveshare_esp32s3_1_8_superamoled/
```

This directory is itself a PlatformIO project. Enter it and use PlatformIO normally:

```sh
cd src/platform/waveshare_esp32s3_1_8_superamoled
pio run
pio run -t upload
pio device monitor -e esp32s3
```

or via the root dispatcher:

```sh
sh build.sh waveshare
sh build.sh waveshare upload-monitor
```

`platformio.ini` points PlatformIO at the shared `src/` tree, includes this target directory so its `pocket_os_settings.h` is found, and filters out every other platform implementation.

All ESP32/Arduino/Waveshare dependencies remain here. No PlatformIO configuration exists in the repository root.

---

## 6. Acceptance profiles

Location:

```text
acceptance/
```

`sh build.sh acceptance` compiles a headless serial image and a full display
image. It runs the latter against 1BPP 128x64, 2BPP 250x122, RGB565 448x368,
RGB565 800x480 and RGB888 1280x800 contracts with 2, 4, 2, 8 and 32 buttons.
Each display boots PocketOS, executes the universal video script, validates
native bytes and writes a `.pgm` or `.ppm` artifact under `acceptance/build/`.

---

# Library model

Portable targets produce three relocatable object libraries:

```text
pocket_os.o
pocket_os_platform.o
pocket_os_apps.o
```

Meaning:

```text
pocket_os.o
    Core
    graphics
    GUI
    shell
    registries
    enabled driver implementations
    enabled service implementations

pocket_os_platform.o
    exactly one target platform implementation

pocket_os_apps.o
    target-selected default applications
```

The target's `pocket_os_settings.h` is part of the compile contract, so these libraries are **target images**, not universal binaries. The source architecture is reusable; the concrete `.o` output reflects its target composition.

PlatformIO naturally performs its own object/link pipeline for the ESP32 target rather than consuming the portable host aggregate objects.

---

# Video and graphics boundary

This remains one of PocketOS's strictest design rules.

## VIDEO driver / platform

The platform is a pixel transporter. Its key video ABI is:

```cpp
uint16_t* video_framebuffer(void* user, size_t* capacity);
void video_blit_rgb565(
    void* user,
    int x, int y,
    int width, int height,
    const uint16_t* pixels,
    int stride);
```

A platform can optimize that operation however it likes: QSPI partial updates,
DMA, file output, SDL texture updates or USB display transfer. Core always
supplies RGB565; `PocketOSPlatform::video_format` describes the physical output
as `Mono1`, `Gray2`, `RGB565` or `RGB888`, and conversion stays below VIDEO.

It does **not** own:

- line algorithms,
- rectangles,
- circles,
- triangles,
- fonts,
- image decoding,
- widgets.

## Core graphics engine

`src/core/graphics.cpp` renders into RGB565 and implements:

- pixel
- line
- rectangle / fill
- rounded rectangle
- circle / fill
- triangle / fill
- text/glyphs
- damage tracking
- 1BPP, 2BPP, 4BPP and 8BPP packed-mask resource rendering
- RGB565 resource rendering

`pocketos/resource.h` defines the shared resource ABI. Generated fonts and
images retain a small descriptor hierarchy instead of exposing generator-only
types to Core:

```cpp
enum class PocketOSSurfaceFormat : uint8_t {
    Mask1Bpp = 1,
    Mask2Bpp = 2,
    Mask4Bpp = 4,
    Mask8Bpp = 8,
    RGB565 = 16
};

struct PocketOSSurface { /* format, dimensions, byte count, data */ };
struct PocketOSFont { /* ASCII range, atlas grid, advances, surface */ };
struct PocketOSImage { PocketOSImageType type; const PocketOSSurface* surface; };
```

Mask samples are packed most-significant sample first and act as alpha coverage,
so 2BPP/4BPP/8BPP glyph edges blend into the RGB565 framebuffer. RGB565 image
data remains one native-endian `uint16_t` per pixel.

PocketOS has exactly three semantic UI text sizes:

```text
Small   -> stored 16px FreeSans, 2BPP, scale 1
Normal  -> stored 32px FreeSans, 2BPP, scale 1
Big     -> stored 32px FreeSans, 2BPP, scale 2 (64px output)
```

Only the 16px and 32px 2BPP generated font headers are retained. The explicit
low-level font renderer remains format-generic and is tested with synthetic
1BPP, 2BPP, 4BPP and 8BPP atlases. Applications and PocketGUI use
`PocketOSTextSize`, so numeric scale values cannot create undocumented system
text sizes.

Every registered driver, service and default app resolves to the same typed
icon catalogue. `resources/icons/icons_32x32_1bpp.h` keeps each glyph as
readable `#`/`.` ASCII source and constexpr-packs it into a 128-byte mask:

```text
32x32 ASCII source -> packed MSB-first 1BPP -> surface -> image descriptor
```

Boot status, launcher cards and quick actions consume these shared resources.
The separate 64x64 RGB565 crown remains branding/content for boot, HELLO and
the ANIMATION demo.

## PocketGUI

PocketGUI uses only Core graphics primitives. This means GUI tests render entirely in memory on A-Shell/GTest and never need a real display SDK.

`pocketos/gui.h` adds a small object-oriented layer over those primitives:

- `PocketGUIObject` supplies bounds, visibility, rendering and event dispatch;
- `PocketGUIContainer` aligns and dispatches to a fixed-capacity child list;
- `PocketGUILabel`, `PocketGUIButton`, `PocketGUIToggle` and
  `PocketGUISlider` provide reusable controls;
- `PocketGUIChoice` provides a fixed-capacity segmented selection control;
- callback functions keep controls independent from applications and services.

The layer deliberately uses no dynamic allocation, STL containers or external
graphics framework. It preserves the object/container/clickable composition
model while remaining suitable for the embedded image.

---

# Kernel REPL

The REPL is a Core subsystem, not an SDL terminal and not an application-local
parser. Its public contract is `src/pocketos/repl.h`; parsing, history, command
dispatch and rendering live in `src/core/repl.cpp`.

```text
platform keyboard / serial input
              |
              v
    bounded Core parser -------> compiled command catalogue
              |                         |
              +--> registries           +--> generated help
              +--> app actions/settings
              +--> graphics overlay
              |
              +--> 96-line history --> SDL auxiliary framebuffer
                                   +--> REPL application
```

The optional platform REPL ABI consists of transient text/backspace/submit
events and an auxiliary RGB565 framebuffer/blit pair. Platforms never render
fonts or parse commands. Desktop SDL implements the auxiliary display; Waveshare
feeds serial-monitor input into the same parser and writes command output back
to serial. Targets that omit those callbacks still compile normally.

The REPL starts with `OK.`. `?` generates help only for commands compiled into
the current target. `help <prefix>` filters that catalogue. Public commands
cover Core status/FPS/animations, complete app navigation/actions/settings,
generic service writes, driver/service registry introspection, video, input,
raw motion, every Core graphics primitive, common PocketGUI controls, audio,
theme, network, storage, power, date/time, orientation and logging policy.

The parser is allocation-free and accepts quoted text and line comments:

```text
# comments are ignored
motion get
orientation get
orientation lock on
gfx clear #000000
gfx line 10 20 300 200 #ffff
gui label "Hello World!" # hexadecimal colors remain values
```

Graphics and GUI commands are retained in a bounded draw-operation list and
replayed over the current application frame until `gfx reset`. The public
`pocket_os_repl_execute_script()` function runs newline-separated input through
this exact parser without allocation. Representative scripts live in
`scripts/`; unit and acceptance tests load those files and validate resulting
framebuffer and native video pixels.

---

# `ppm_800x480` screenshot target

The dependency-free screenshot target uses **PPM/P6**, not PNG.

PNG is compressed and requires either a library or a meaningful amount of format/deflate code. PPM is deliberately trivial:

```text
P6
800 480
255
<raw RGB888 bytes>
```

The implemented target is:

```text
src/platform/ppm_800x480/
├── build.sh
├── pocket_os_settings.h
├── pocket_os_platform_ppm.cpp
└── golden.sha256
```

Its settings compile only the capability/application under test:

```cpp
#define POCKET_OS_DRIVER_VIDEO 1

#define POCKET_OS_SERVICE_VIDEO 1
#define POCKET_OS_SERVICE_THEME 1

#define POCKET_OS_APP_HELLO 1
```

The platform:

1. exposes an 800×480 framebuffer;
2. receives Core RGB565 blits;
3. executes enough frames to complete boot and render HELLO;
4. converts RGB565 to RGB888;
5. writes `screenshot.ppm`;
6. compares the output SHA-256 with the checked-in golden signature.

The app and GUI have no idea that their "screen" is a file.

---

# Drivers

Drivers are platform-neutral owners of hardware capabilities and publish
`/<id>/<key>` state into the dedicated driver registry. Their documented
internal contract is
`src/drivers/drivers.h`.

```text
hardware -> PocketOSPlatform -> DriverContext -> driver registry
```

Current selectable drivers:

- `VIDEO`
- `AUDIO`
- `INPUT`
- `SENSORS`
- `STORAGE`
- `NETWORK`
- `SERIAL`

`SENSORS` publishes accelerometer `ax/ay/az` in g and gyroscope `gx/gy/gz` in
degrees per second, alongside its RTC and power-controller channels.

Target settings control registration through `src/drivers/register.cpp`.

A disabled driver is not part of the target's scheduled driver set.

---

# Services

Services translate driver state/commands into semantic application APIs. Their
documented internal contract is `src/services/services.h`.

```text
driver registry -> ServiceContext -> service registry -> PocketOSAppContext
```

Current selectable services:

- `VIDEO`
- `DATETIME`
- `ORIENT`
- `POWER`
- `STORAGE`
- `NETWORK`
- `AUDIO`
- `THEME`
- `LOG`
- `INPUT`

`ORIENT` mirrors the six raw IMU channels and publishes `roll`, `pitch`,
`landscape`, `mode` and `locked`. Locking freezes portrait/landscape
classification while raw values and angles remain live.

Selection happens in `src/services/register.cpp` via target settings.

Applications continue to see services, never drivers.

Core lifecycle hooks are documented separately in
`src/core/core.h`:

```text
init -> register -> schedule -> render -> VIDEO present
```

---

# Applications

Every application owns a directory. New and migrated apps are ordinary C++
sources with their catalogue metadata and app-local build entrypoint beside
them:

```text
src/apps/hello_world/hello_world.cpp
src/apps/hello_world/settings.h
src/apps/hello_world/build.sh
```

All built-in applications use this layout. The root catalogue composes selected
built-ins into the firmware; target settings only turn them on or off.

Each app implementation has a compile-time guard such as:

```cpp
#if POCKET_OS_APP_HELLO
// implementation
#endif
```

and the app catalogue uses the same setting. This allows focused targets to build one app without bringing every default app implementation into the image.

Apps receive `PocketOSAppContext`: service access, PocketGUI, Core graphics, beep/alert semantics. They never receive the platform object.

The service-complete A-Shell/GTest, Desktop SDL, Waveshare and acceptance targets
enable the complete default catalogue in this order:

1. `LAUNCHER` - responsive paged 3-column icon grid with five page dots maximum
2. `CORE` - driver/service/app counts, workload, memory and kernel controls
3. `VIDEO` - FPS, last-frame time, frame history, theme and brightness controls
4. `INPUT` - touch coordinates, generic button count and press telemetry
5. `AUDIO` - volume, microphone, mute and test-tone controls
6. `STORAGE` - media readiness and capacity
7. `TIME` - fullscreen RTC time
8. `LEVEL` - orientation level with a zero-angle action
9. `GYROACCEL` - six raw gyroscope and accelerometer bars
10. `ORIENTATION` - portrait/landscape state with an orientation-lock action
11. `POWER` - battery, voltage and charging state
12. `AIR` - network scan status and scan action
13. `PERF` - incremental on-target Core, memory and graphics benchmark suite
14. `REGISTRY` - typed system-registry inspector
15. `LOG` - logging/SERIAL monitor
16. `APPMGR` - installed-application catalogue
17. `THEME` - light/dark theme selector and palette
18. `ANIMATION` - direct, smoothstep and disabled crown-image transitions
19. `REPL` - shared kernel command history and input view
20. `APPSTORE` - downloads bounded `.pos` packages and stores/runs them
21. `RAM` - draining chip visualization for Core memory
22. `FULLFRAME` - true fullscreen frame without titlebar or shell chrome
23. `FOUNTAIN` - uncluttered particle showcase and FPS
24. `HELLO` - Press Me demo and five-second notification
25. `DOMOTICA` - Dutch scene controls over permission-gated HTTP GET
26. `FLAPPY` - layered sprite/ECS game-engine showcase
27. `EVENTTX` - typed IPC publisher example
28. `EVENTRX` - permission-gated IPC receiver example

The catalogue covers every compiled full-image subsystem: VIDEO, AUDIO, INPUT,
STORAGE and NETWORK have direct apps; SENSORS feeds GYROACCEL/ORIENTATION;
SERIAL is represented by LOG; DATETIME, POWER, THEME and LOG have semantic
service apps. REGISTRY and CORE expose cross-system state.

`LAUNCHER` is entry zero and starts after the boot animation. Horizontal swipes
and hardware Left/Right buttons move through the catalogue with wraparound. A
top-edge downward swipe opens round quick actions; a bottom-edge upward swipe
always invokes HOME. All
screens render through `PocketOSAppContext`, PocketGUI/Core graphics, the three
semantic text sizes and shared 32x32 1BPP component icons. The minimal NULL
target deliberately keeps only `HELLO` enabled.

---

# Testing philosophy

Tests remain normal C++ translation units under `tests/` with no external package manager.

Important test areas include:

- typed/fixed registries
- Core graphics primitives
- readable packed 1BPP expected icon rendering
- 1BPP/2BPP/4BPP/8BPP font coverage and 2BPP alpha blending
- 16px/32px/2x-32px semantic typography metrics and rendering
- every component icon's 32x32 1BPP descriptor and ID mapping
- RGB565 image rendering
- VIDEO blit boundary
- beep routing through AUDIO service
- alerts as Core shell semantics
- service transformations
- GUI using Core graphics only
- object layout and toggle/slider event dispatch
- segmented choice rendering and selection
- list scrolling
- complete app-catalogue selection and per-app rendering
- swipe and hardware-button catalogue navigation with wraparound
- VIDEO quick-action rendering and driver/service control
- boot status staging and fade lifecycle
- property animation timing and disabled-animation behavior
- touch gesture recognition and shell precedence
- launcher selection, Core restart and notification lifetime
- ANIMATION app linear, smoothstep and immediate rendering positions
- REPL startup/help generation, parser comments/quotes/colors and graphics replay
- REPL platform input, auxiliary framebuffer, video controls and app metadata
- repository script loading, multiline execution and framebuffer assertions
- Core, INPUT and AUDIO controls through their real service/platform paths
- complete 31-case benchmark manifest, result formatting and on-target PERF
  report publication through the REPL/serial stream
- headless serial scheduling and five native display-format acceptance profiles
- every platform settings combination and negative dependency validation
- scheduler/presentation loop

The A-Shell target keeps broad driver/service coverage and selects the same
complete catalogue as the SDL and Waveshare images. It additionally rebuilds
the NULL target with NULL's own minimal settings; this checks that feature
selection actually compiles as a reduced image.

---

# Adding a new target

Create:

```text
src/platform/my_target/
├── build.sh and/or SDK project file
├── pocket_os_settings.h
└── pocket_os_platform_my_target.cpp
```

Then:

1. implement `PocketOSPlatform` callbacks needed by the target;
2. expose framebuffer storage and `video_blit_rgb565`;
3. set width/height;
4. populate `PocketOSPlatformState` from hardware or simulation;
5. choose drivers/services/apps in `pocket_os_settings.h`;
6. add the target to root `build.sh` if it should have a short alias;
7. do not copy graphics/GUI/service logic into the target.

A target may use clang, PlatformIO, CMake, a vendor SDK, or a tiny shell build. That tooling belongs **inside that target**.

---

# Freestanding target

`src/platform/freestanding` compiles with `-ffreestanding`, no exceptions, no
RTTI, no stack protector and no CRT or host libraries. Its custom runtime
supplies the memory, string, formatting, math and minimal C++ ABI functions used
by PocketOS. A linker script retains global constructors, separates RX/RW load
segments and produces a static executable ELF. The build fails if `nm` reports
any unresolved symbol.

---

# Definition of done

For a new PocketOS feature:

- implementation lives in the correct Core/driver/service/app/platform layer;
- target-specific code never leaks upward;
- feature selection is represented in target settings when appropriate;
- platform graphics remains RGB565 framebuffer/blit only;
- GUI uses Core graphics;
- unit tests exercise the portable behavior;
- A-Shell default build stays green;
- NULL target stays green;
- hardware target configuration remains local to its platform directory.

### A-Shell compiler wrapper noise

A-Shell injects a linker input such as `-lunwind` into `clang++` invocations.
During compile-only (`-c`) steps Clang would normally report that as
`-Wunused-command-line-argument`. PocketOS suppresses **only that diagnostic**
with `-Wno-unused-command-line-argument`; all normal C++ warnings remain fatal
through `-Werror`.

---

## Linux, macOS and Windows SDL desktop target

The SDL simulator remains directly available from the repository root:

```sh
sh build.sh desktop
# aliases: linux, windows, macos, osx, sdl32
```

This builds the same three target libraries (`pocket_os.o`,
`pocket_os_platform.o`, `pocket_os_apps.o`), links a native desktop executable
and launches PocketOS in an exact **368x448 RGB565** SDL device window plus a
720x560 `PocketOS REPL` window. Both belong to the same process and start
together. The invoking shell retains serial/log output; no external terminal,
log follower or D-Bus terminal service is involved.

The shared platform implementation is `src/platform/linux_sdl/platform_sdl.cpp`.
PocketOS Core remains unaware of SDL. Core graphics rasterizes into the RGB565
framebuffer, the VIDEO driver requests a blit, and SDL only moves that rectangle
to a streaming RGB565 texture. Core independently renders the REPL history and
input line into the auxiliary texture exposed by the platform ABI.

Desktop mappings:

- mouse/finger -> touch driver
- Left/Right keys -> hardware buttons
- I/J/K/L -> simulated IMU tilt
- host clock -> RTC
- host free disk -> storage
- stdout -> serial logging
- REPL-window text/Backspace/Enter -> Core command input
- top-edge swipe down/up -> open/close the current app's quick actions
- SDL audio queue/capture -> audio
- simulated asynchronous scan -> network
- Esc/Q -> hosted process quit

SDL2 is loaded dynamically at runtime, deliberately avoiding a compile-time
development-header dependency. The loader accepts Linux `.so`, macOS
`.dylib`/framework, and Windows `SDL2.dll`; the build links only the native
host support library (`dl` or Winsock).

---

# Release services, security and polish

Silk owns titlebar layout, gestures, HOME, quick actions, press feedback,
notifications and transitions. It is controlled by `POCKETOS_SILK_ENABLED`
and settings for press scale, scroll friction and rubber-band limits. The
optional `POCKETOS_TITLE_BAR_ON` titlebar uses live registry/service state:
time and current app on the left/center, then alarm, Wi-Fi and power status on
the right. Fullscreen apps opt out without bypassing input routing.

Core has three explicit scheduling modes: `ONE_TICK` renders once for golden
images, `SLEEPY_CORE` targets 50 FPS and yields unused budget for power saving,
and `NO_BRAKES` continuously renders games and benchmarks. CPU MHz, core count,
load, loop/draw time and mode are available through `SYSINFO` and `core status`.

The network ABI is deliberately bounded HTTP GET/POST. Credentials, ESSID,
password, app-server URL and domotica URLs are target settings. The storage ABI
is bounded binary/text read/write over a platform FAT-compatible filesystem.
The app store retrieves `.pos` packages, saves them under `apps/`, and executes
them through a bounded graphics/GUI-only subset of the Core REPL parser;
`tools/app_server.py` serves packages. A `.pos` file is an unsigned runtime
script package, not a native PocketOS app. Native apps are C++ components
compiled for a specific target by the firmware build.

Apps have non-overlapping 256-byte private memory blocks. Network, storage and
shared IPC calls are denied unless the app descriptor grants the corresponding
permission. This is API-level capability enforcement, not a process sandbox:
native apps share the firmware address space and there is no MMU-backed memory
isolation. IPC is a fixed 16-message sequence-addressed event ring with sender,
target, topic and a 48-byte payload buffer. `EVENTTX` and `EVENTRX` are the
executable example. `IDENTITY/address` and `IDENTITY/owner` are available
through the service API and configured per target.

`scripts/validation.pos` is executable rendering documentation. It covers
icons, labels, button states and progress rendering; acceptance executes it on
the 800×480 RGB565 profile and writes `acceptance/build/validation.ppm`.

The Waveshare target initializes NiusAudio control/I²S pins and exposes volume
and tone callbacks, mounts SD_MMC, joins configured Wi-Fi, provides HTTP GET/POST,
and fixes target-specific orientation-axis swapping. The portable A-Shell test
target supports iPad/A-Shell toolchains; the freestanding image provides the
architecture-neutral base for RISC-V, while the supported embedded board target
is the Waveshare 1.8-inch ESP32-S3 AMOLED.

---

## Public App Contract 1.0

`PocketOSApp` is the compiled native-app descriptor. Its
`PocketOSAppManifest` contains a display name separate from the stable technical
ID, the app version, minimum PocketOS version, required capabilities and
optional capabilities. Capabilities describe what hardware semantics an app
needs; permissions describe which guarded OS operations it may perform.

Targets expose semantic bits (`VIDEO`, `TOUCH`, `BUTTONS`, `AUDIO_OUT`,
`AUDIO_IN`, `ORIENTATION`, `RTC`, `POWER`, `STORAGE`, `NETWORK`, `SERIAL`).
Apps never require concrete parts such as a QMI8658. Initialization rejects an
app whose minimum OS is too new or whose required bits are absent. Missing
optional bits never reject an image.

The public headers are `pocket_os.h`, `app.h`, `gui.h`, `resource.h`, `repl.h`,
`performance.h`, `platform.h`, `game.h` and `version.h`. Their checksum-named
API report is the 1.0 contract. PocketOS 1.x may add backward-compatible APIs;
breaking changes require 2.0.

### Graphics, PocketGUI and Silk

Graphics owns pixels, shapes, text, images and sprites. PocketGUI builds
semantic controls and layouts from Graphics. Silk owns OS interaction around an
app: gestures, HOME, quick actions, notifications, transitions, press feedback,
smooth scrolling and rubber-band limits. With `POCKETOS_SILK_ENABLED=0`, app
rendering and direct event handling remain active while Silk navigation,
transitions and chrome are omitted. The kiosk target demonstrates that profile.

### Fixed limits

| Resource | 1.0 limit |
|---|---:|
| Compiled apps / private-memory slots | 32 |
| Private memory per app | 256 bytes |
| Drivers | 12 |
| Services | 12 |
| Concurrent animations | 12 |
| PocketGUI container children | 12 |
| PocketGUI choice options | 6 |
| REPL history | 16 lines |
| REPL line | 96 bytes including terminator |
| REPL output | 96 lines |
| REPL draw operations | 64 |
| IPC ring | 16 messages |
| IPC payload buffer | 48 bytes including terminator |
| Platform buttons | 32 |
| `.pos` package | 768 bytes |

All truncating text buffers retain a null terminator. Binary storage reads may
fill the caller's exact capacity and report that exact size.

### `.pos` trust model

Downloaded `.pos` content is unsigned in 1.0. It may contain blank lines,
comments, quoted arguments and only `gfx` or `gui` commands. Unknown commands,
privileged Core/service/app commands, malformed quoting, embedded nulls,
overlong lines and packages over 768 bytes are rejected before completion.
Cryptographic package manifests, hashes, signatures and trusted keys are 1.1
work.

### Official support matrix

| Target | Status | 1.0 evidence |
|---|---|---|
| Linux SDL | Supported | Host compile and acceptance |
| Waveshare ESP32-S3 AMOLED | Supported | PlatformIO compile and physical attestation |
| NULL | Supported | Compile and smoke test |
| PPM 800x480 | Supported | Golden SHA-256 |
| Freestanding | Reference target | CRT-free link and runtime helpers |
| A-Shell/iPad | Test target | Portable unit-test composition |
| Windows SDL | Compatible, unverified | Loader/backend implemented |
| macOS SDL | Compatible, unverified | Loader/backend implemented |

`sh build.sh release-host` proves host gates without claiming embedded status.
`sh build.sh embedded-release` requires PlatformIO compile evidence and the
physical checklist recorded by `tools/record_waveshare_acceptance.sh`. The final
`release` target requires both phases, sanitizers, generated reports and a clean
source archive with SHA-256.
