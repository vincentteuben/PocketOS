# Build and target reference — historical PocketOS 1.1.0 notes

This preserves the full former root README as it existed at commit [`074e1ac`](https://github.com/vincentteuben/PocketOS/blob/074e1ac1022765f977539e13808bf346a65b9585/README.md). Historical acceptance, platform coverage and release statements below are not current status claims; in particular older claims about Android, the app catalogue and available targets may be superseded. Use [the current target matrix](TARGET_MATRIX.md), [controls](../CONTROLS.md), target-specific instructions and actual CI evidence to verify current capabilities. Execute commands from the repository root. See [the new community README](../README.md) for entry points.

**Community development:** [Boot or Create](../llms.txt) · [Community workflow](COMMUNITY.md) · [PocketOS Store](https://github.com/vincentteuben/PocketOS-Store)

Create original apps with your own LLM in an isolated fork. Official core changes and Store contributions go through maintainer review; generation is funded by the user's own AI provider, not a fee from PocketOS.

## Native Tab5 (current)

From the repository root, `sh build.sh tab5 pio-build` builds the native ESP-IDF 5.5.2
image with the current shared Core and launcher, without RAITH or Arduino.
Use `sh build.sh tab5 pio-flash` for build, upload and monitor using the
isolated CI-pinned PlatformIO Core. See [native target setup](../src/platform/tab5_native/README.md) for flashing
and physical acceptance. `tab5` is the only supported PlatformIO Tab5 target;
its internal IDF profiles are CI qualification configurations.

## Native Linux console (current)

`sh build.sh linux-console` boots the real Core without graphics, SDL, ATUM or
RAITH. Launch the interactive terminal with
`pio run -e linux_console -t pocketos_run`; test with
`pio run -e linux_console -t pocketos_test`. See [the target guide](../src/platform/linux_console/README.md)
for Registry, PVM1 commands and explicit provider limitations.

## Fast developer feedback (current)

`sh build.sh fast` builds and executes the Foundation synthetic-platform suite,
Time display, clock outlines, PocketGUI components and RIDDIM workspace tests,
with Alarm enabled in the host test profile. No SDL, network download or
external device is required.
It uses the canonical source manifest and dependency files for incremental builds.
`sh build.sh fast clean` measures a cold build; set `CXX` or `JOBS` to select
the compiler and parallelism. Aim for ten seconds on a capable development host,
not a hard cross-machine guarantee. This is separate from `raith-null`, which
validates real ATUM/RAITH integration and pinned dependencies. Fast does not
replace full Foundation (including sanitizers) or target acceptance.
See the [graphical unit-test standard](GRAPHICS_TESTS.md).

## License — MIT

PocketOS is free to use, modify, distribute and commercialize under the [MIT License](../LICENSE), including in closed-source products. Retain the copyright and permission notices as required by MIT. Third-party components retain their own licenses.

### A little request from the creator

<img src="../license/crown.svg" alt="Vincent Teuben's original crown" width="100">

If PocketOS becomes part of your creation, I kindly ask you to display my original crown somewhere in your product, splash screen or About page, and credit me by name.

This is a personal request, not a licensing requirement.

Build whatever you dream of. Just leave a little sparkle.

**Vincent Teuben**  
vincentteuben@gmail.com

Original artwork: [SVG](../license/crown.svg) · [PNG](../license/crown.png). See [attribution and project policy](../license/ATTRIBUTION.md).

**[Controls — official target-by-target operating guide](../CONTROLS.md)**

**[Programmer reference — all 29 hardware contracts](CONTRACTS.md)** · [Display profiles and resolutions](Display.md)

The restored native desktop baseline, from the original PocketOS source archive
(commit recorded in the archive comment: `47d31394f75bc8300cea96d29c5e7ca812fabc15`).

One target: Linux/SDL2. All original desktop application switches remain enabled.
The original core, application ABI, VM, drivers, services, resources, contracts
and package example are retained. Historical build pipelines, other targets,
release tooling, tests and saved application state are not part of this baseline.

## Build and run

On Ubuntu/Debian:

```sh
sudo apt install clang libsdl2-2.0-0
sh build.sh
./build/PocketOS
```

SDL2 is loaded dynamically; no SDL2 development headers are required.
Use Esc or Q in the device window to exit. The separate CONSOLE window accepts
PocketOS commands. Build output and locally saved application data are ignored
by Git. Network applications retain the original behavior; the default app
server is localhost. No Radio integration has been added.

## ATUM SPARK

Linux x86_64: `sh build.sh atum` — original 800x480 RGB565 Silk hero-frame via the pinned ATUM native bootstrap. See [target details](../src/platform/atum/README.md). The default SDL build remains unchanged.

For bounded cold-boot acceptance: `sh build.sh atum flame` (32 fresh processes, exact pixel hashes, invalid-image checks and recovery).

Interactive hosted Linux x86_64 (SDL2 runtime): `sh build.sh atum burner`. Automated acceptance: `sh build.sh atum burner-test`. The BURNER profile starts at 800x480 RGB565 via the pinned ATUM bootstrap, with network disabled.

Offline WebAssembly FOUNTAIN demo: `sh build.sh atum web`. Builds separate real ATUM, RAITH and PocketOS WASM modules, verifies pixel transport, and generates a self-contained HTML runner. See [web target](../src/platform/atum/web/README.md).

CI: [PocketOS acceptance](https://github.com/vincentteuben/PocketOS/actions/workflows/acceptance.yml) runs desktop build, native FLAME/BURNER and WASM FOUNTAIN on clean checkouts. Native BOOT v4 requires an explicit reinstall of old BURNER storage (see target documentation).

RAITH NULL laboratory: `sh build.sh raith-null` ([target notes](../src/platform/raith_null/README.md)).

RV32 frame budget: `sh build.sh rv32-budget` counts the instructions every rendered frame retires on an emulated RV32IMAFC processor, built with the Tab5 compiler, options and settings. No device is needed, and two runs give the same numbers ([target notes](../src/platform/rv32_budget/README.md)).

## RAITH Linux hosted integration candidate

With SDL3 development libraries (3.2.2 or newer) and pkg-config installed on Linux x86_64:

```sh
sh build.sh raith-linux
```

This explicit new target uses the real pinned ATUM loader and RAITH's SDL3/POSIX computer. Terminal stdin is the CONSOLE; the native 1280x720 profile L RAITH window is the display. See [target notes](../src/platform/raith_linux/README.md). The default SDL2 baseline remains unchanged. This is not yet a qualified release.

The [hosted acceptance workflow](https://github.com/vincentteuben/PocketOS/actions/workflows/raith-linux.yml) runs optimized, ASan/UBSan and ASan-instrumented SDL variants. Build #12 passed all three, including independent PCM regression. See the target notes for outstanding physical acceptance.

## Interactive WebAssembly candidate

`sh build.sh atum interactive` builds an isolated 31-app candidate on the real ATUM/RAITH WASM boot path, with pointer input, browser audio and guest file storage. See [interactive target and acceptance scope](../src/platform/atum/interactive/README.md). All 31 original apps launch in the automated target, with capability limitations documented in the target README. This is not a qualified release; native and FOUNTAIN targets remain unchanged. See the [qualification ledger](qualification-ledger-2026-12-13.md) for frozen CI evidence and open G8 gates.

### Safari HTTPS preview (opt-in)

The manual [Safari HTTPS preview workflow](https://github.com/vincentteuben/PocketOS/actions/workflows/safari-preview.yml) stages the exact qualified standalone HTML from run #25 (artifact 16701463011, source revision b7980cf62fb120b2b648af9c774ecf90ad7be6c8; automated acceptance passed, physical iPad retest pending). A push validates the ZIP digest and extracts the HTML, but does not publish. For public deployment, an owner must enable Pages with GitHub Actions as source in repository Settings, then explicitly select `publish_public` when running the workflow on main. The intended URL is https://vincentteuben.github.io/PocketOS/; only treat it as available after successful Pages deployment and a real HTTP check. Pages may be public even when the source repository is private; the embedded compiled modules are downloadable by visitors. No source tree or private files are deployed. The static preview is for boot, graphics, touch, audio and storage testing; leave LOCAL HTTP disabled (no APPSTORE or DOMOTICA backend is deployed). The native targets are unchanged. The frozen artifact expires; failure to retrieve or match its recorded digest blocks publication. Do not silently substitute an unqualified artifact.

## Cardputer ADV / SPECTACLE candidate

The new target boots PocketOS through the pinned ATUM/RAITH native path and registers SPECTACLE as an ordinary full-screen PocketOS app. It uses the original ten-chapter Cardputer renderer, 240x135 RGB565 / AA1. See [build, flash and qualification instructions](../src/platform/cardputer_adv/README.md). This is a reduced catalogue hardware candidate with four-icon HOME (one row in landscape), ES8311 PCM output and BMI270-driven orientation. Audio and orientation require physical acceptance; it is not an all-app release.

## RAITH Windows x64 candidate

From Windows PowerShell or VS Code terminal with Git, Python/PlatformIO and CMake on PATH:

```sh
pio run -e raith_windows
python tests/hosted_windows_acceptance.py .pio/build/raith_windows/program.exe
pio run -e raith_windows -t pocketos_run
```

Uses the shared hosted adapter and native Win32 ATUM v4 loader. Output: `.pio/build/raith_windows/program.exe`. Windows now shares the Linux desktop application profile, including SPECTACLE, registry capacity and F1–F10 host controls. The F7 PNG uses lossless stored blocks on Windows, so no additional zlib DLL is required. Network remains offline. Automated candidate; physical acceptance pending.

## PlatformIO unified entry point (migration candidate)

Select the environment explicitly with `pio run -e <environment>`. The existing Cardputer environment remains the default. Except for native Windows and Cardputer, host environments delegate to the existing pinned shell pipelines; they are not yet native SCons compilation recipes. Install the same compiler, shell and SDL dependencies described above.

| Environment | Operation |
| --- | --- |
| linux_console | Native headless console build/run/test |
| linux_sdl | Original SDL2 build |
| raith_linux | SDL3 Linux build |
| raith_windows | Native SDL3 Windows x64 build; automatic pinned compiler |
| raith_null | Headless build and acceptance |
| atum_spark | SPARK and golden frame |
| atum_flame | FLAME acceptance |
| atum_burner | BURNER build and automated acceptance |
| atum_web | FOUNTAIN WASM pipeline |
| atum_interactive | Interactive WASM pipeline |
| cardputer_adv | Native PlatformIO firmware |

For Windows use `pio run -e raith_windows -t pocketos_run`. Linux offers both pocketos_run and pocketos_test. The original SDL2 target also offers pocketos_run. CrowPanel and native Android ports are not implemented yet. LLM uses the existing WASM candidate; independent host qualification remains open. These new entry points require CI validation.

### Windows first light (2026-12-14)

Owner reported successful native PlatformIO build, visible launcher at approximately 41–45 FPS, and audible output on a physical Windows PC, at PocketOS revision `3c9ed8b`. This is a manual observation, not full catalogue, persistence or audio-quality acceptance. Run from PowerShell with `pio run -e raith_windows -t pocketos_run`; Git and PlatformIO are required, compiler and SDL3 are provisioned locally. Output is `.pio/build/raith_windows/program.exe`. The MSYS2 shell wrapper delegates to the same native PlatformIO pipeline; CMake is required for the pinned SPECTACLE library.

## Target architecture

See [the shared target matrix](TARGET_MATRIX.md) for reference targets,
ATUM-Ports and RAITH-Ports, downstream migration gates, and separate physical
acceptance requirements.

## Experimental desktop XL (1920×1080)

L (1280×720) remains the default. XL compiles the same hosted RAITH adapter at native Full HD, with separate build and guest storage directories. No runtime resize is implied.

- Ubuntu: `pio run -e raith_linux_xl -t pocketos_run` or `sh build.sh raith-linux-xl`.
- Windows: `pio run -e raith_windows_xl -t pocketos_run`.

XL is experimental pending build, rendering and physical acceptance on both hosts.
