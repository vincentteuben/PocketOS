# PocketOS Foundation — subsystem register v0.1

Approved kickoff: 2026-12-14. Source baseline: [763fbf78270dab45ba9bb40b7f61cf1689604e44](https://github.com/vincentteuben/PocketOS/commit/763fbf78270dab45ba9bb40b7f61cf1689604e44).

Purpose: know what exists, define every public contract and prove each supported capability. No runtime, graphics or ABI change is authorized by this document. Team names are fictional engineering roles. This is a working inventory, not release sign-off.

## Core and software

| ID | Subsystem | Source / interface | Lead | Evidence / next gap |
|---|---|---|---|---|
| C01 | Lifecycle, boot, core loop | src/core/pocket_os.cpp, boot.cpp; src/pocketos/pocket_os.h | CP/Bob | Boot CI; restore loop/mode tests |
| C02 | Context, bridge, state | src/core/context.cpp, contexts.cpp, bridge.cpp; src/pocketos/internal.h | CP | Lifetime/bounds audit |
| C03 | Registry / typed values | src/core/registry.cpp, src/pocketos/app.h | Bob | Restore registry tests |
| C04 | Scheduling / timing / performance | src/core/performance.cpp; src/pocketos/performance.h, platform.h | Bob/Robert | Browser PERF; wrap, jitter and native timing |
| C05 | App catalogue, manifests, lifecycle | src/apps/pocket_os_apps.cpp, per-app runtime.h and .cpp; src/pocketos/app.h | CP/Jan | 31 original web apps, two Cardputer apps; behavior beyond launch |
| C06 | Application ABI/runtime | src/abi/application.h, src/runtime/ | CP/Kevin | Package fixture; compatibility and negative cases |
| C07 | VM/POS packages | src/vm/, packages/ | CP/Kevin | Restore VM tests and malformed package cases |
| C08 | IPC, permissions, app memory | src/pocketos/app.h, pocket_os.h; src/runtime/ | Kevin/Bob | IPC fixture; bounds and permission tests; no native process isolation |
| C09 | Console and serial commands | src/core/console.cpp, src/pocketos/console.h, src/drivers/serial.cpp | CP/Bob | Restore REPL/script/command tests |
| C10 | Logging | src/core/logging.cpp, src/services/logging.cpp | Bob | Retention, wrap, offset and instance isolation covered by Logging_RetentionWrapOffsetsAndPerInstanceSerial; physical serial acceptance separate |
| C11 | Raster graphics, framebuffer, damage | src/core/graphics.cpp, src/pocketos/platform.h | Lotti/Bob | Golden pixels and byte order; restore format matrix |
| C12 | PocketGUI | src/core/gui.cpp, gui_objects.cpp; src/pocketos/gui.h | Eline/Lotti | Restore widget rendering and event tests |
| C13 | Silk shell, gestures, animation | src/silk/silk.cpp, silk.h, silk_input.h; Core animation.cpp, boot.cpp | Lotti/Eline/Lisa | Golden boot; restore shell tests and physical UX |
| C14 | Resources/font/icon/image/brand audio | src/resources/, src/pocketos/resource.h | Lotti/Eline/SID | Restore resource tests; preserve assets |
| C15 | Configuration, contracts, versioning | contracts/, src/pocketos/settings.h, version.h, per-target settings | CP/Bob | Restore contract tests; map domain contracts to actual adapters |
| C16 | Game helper API | src/pocketos/game.h | CP/Bob | Inline World/entity API requires its own inventory and bounds tests |

C16 is an explicit addition to the initial 15-item draft after inspecting the public header list.

## Services and drivers

Conditional registration source: src/services/register.cpp (10 IDs) and src/drivers/register.cpp (7 IDs). Registration does not prove availability on every target.

| Service ID | Driver | Lead | Required evidence |
|---|---|---|---|
| VIDEO | VIDEO | Lotti/Robert | Pixel format, clipping, orientation, damage, physical presentation |
| DATETIME | SENSORS | Robert | RTC, rollover, unavailable |
| ORIENT | SENSORS | Robert/Lisa | Axes, units, rotation, permission, stale samples |
| POWER | SENSORS | Jeroen | Valid/unavailable telemetry; measured current and voltage |
| STORAGE | STORAGE | Charaf/Kevin | Persistence, full media, errors, bounds, corrupt data |
| NETWORK | NETWORK | Frank | Scan state, HTTP error/timeout, authorized backend |
| AUDIO | AUDIO | SID | PCM, tone, volume, audible output; iPad failure remains open |
| THEME | Software | Eline/Lotti | Palette and golden pixels |
| LOG | Software | Bob | Retention, overflow |
| INPUT | INPUT | Lisa/Robert | Touch/buttons/keyboard/actions, focus, release |
| — | SERIAL | Frank | Transport, bounded buffers, console integration |

## Target paths and capability gaps

| Target | Current documented scope | Open |
|---|---|---|
| Direct Linux SDL2 | Original desktop baseline | Restore original tests and physical run |
| ATUM native SPARK/FLAME/BURNER | Boot/golden/negative/hosted tests | Physical verification |
| ATUM web FOUNTAIN | Demo boot/pixels | Separate from full OS qualification |
| Interactive WASM | 31 app launches; RAITH display; host input/audio/storage adapters | Physical iPad audio FAIL; motion/touch/storage; full RAITH computer contracts; native ChatGPT |
| RAITH NULL | Headless lab | Capability matrix |
| RAITH Linux SDL3 | Optimized and sanitizer CI, PCM | Actual display/audio/input/persistence and prolonged session |
| Cardputer ADV | Two-app candidate: launcher + Spectacle; ten host chapter frames | Real LCD/keyboard/boot, runtime heap, FPS; audio/full catalogue out of scope |

RAITH is not used by every target. RASTA and KEHMRA are additive on Cardputer Spectacle, not established replacements for original core graphics. Radio/LocalLink is not integrated. SneakerNet is external team communication.

## Public interface surfaces: initial audit queue

These headers were inspected at the pinned baseline. The queue is not an exhaustive function inventory. Include overloads, inline operations, callbacks, public data contracts and availability semantics; exclude internal-only access guarded by POCKETOS_INTERNAL_ABI and deleted operations from callable coverage.

| Surface | Header | Next step |
|---|---|---|
| OS lifecycle / controls | src/pocketos/pocket_os.h | Distinguish public methods from internal ABI |
| App context / manifests / permissions | src/pocketos/app.h | Enumerate service, graphics, GUI, IO, IPC, lifecycle and callbacks |
| Platform ABI | src/pocketos/platform.h | Map callback contracts and null capability behavior |
| GUI objects | src/pocketos/gui.h | Include inline/public inherited behavior |
| Console | src/pocketos/console.h | API and command grammar separately |
| Resources | src/pocketos/resource.h | Formats, assets and lookup behavior |
| Game | src/pocketos/game.h | Entity bounds, update and render |
| Performance | src/pocketos/performance.h | Clock and result limits |
| Version/settings | src/pocketos/version.h, settings.h | Compatibility and compile-time constraints |
| Application C ABI | src/abi/application.h | System/service/graphics/IO tables and lifecycle |
| Domain contracts | contracts/PocketOS_OperatingSystemDomainObjects.h | Separate specification from implemented runtime; map each method |

## Restore historical acceptance before claiming coverage

Both supplied V1.0 and V1.1 RC1 archives contain the historical acceptance harness. RC1 adds application ABI and VM tests. Restore mechanically against current source, not by weakening assertions. Historical results cannot be reused as present-day coverage.

| Recovery batch | Historical test source names (under tests/) |
|---|---|
| Harness | test.h, fixture.h, pocket_os_all_test.cpp |
| Core | pocket_os_loop.cpp, pocket_os_core_registry.cpp, pocket_os_core_beep.cpp, pocket_os_core_alert.cpp |
| Contracts | pocket_os_contract_boundaries.cpp, pocket_os_settings_contract.cpp, pocket_os_application_abi.cpp, pocket_os_vm.cpp |
| Graphics & GUI | pocket_os_graphics_primitives.cpp, pocket_os_driver_video.cpp, pocket_os_gui.cpp, pocket_os_gui_objects.cpp, pocket_os_gui_render_icon.cpp, pocket_os_resources.cpp |
| Shell & apps | pocket_os_shell_experience.cpp, pocket_os_apps_smoke.cpp, pocket_os_quick_actions.cpp, pocket_os_release_features.cpp |
| Services & commands | pocket_os_services.cpp, pocket_os_motion.cpp, pocket_os_repl.cpp, pocket_os_scripts.cpp |
| Other profiles | pocket_os_null_test.cpp, pocket_os_kiosk_test.cpp, pocket_os_freestanding_runtime_smoke.cpp, pocket_os_performance.cpp |
| Display and serial | acceptance/display_acceptance.cpp, serial_acceptance.cpp, build.sh and profile settings |

Historical display matrix: 128x64 1BPP, 250x122 2BPP, 448x368 RGB565, 800x480 RGB565, 1280x800 RGB888, plus headless serial. Confirm exact references and acceptance conditions before restoration.

## Definition of done and ordering

1. Stable IDs, source, owner, interfaces, dependencies and capabilities per subsystem.
2. Enumerate public operations; each maps to positive, negative, boundary and unavailable-capability acceptance or explicit gap.
3. Restore historical harness and run on clean current source; capture actual coverage and failures.
4. Restore golden display matrix. Preserve original PocketOS visual identity.
5. Produce machine-readable capability/test matrix with evidence pinned to source SHA.
6. Keep build, automated integration and physical evidence separate; unsupported is not pass.
7. No release qualification until required gates pass. No architecture rewrite for Foundation.

Baseline CI evidence: [acceptance](https://github.com/vincentteuben/PocketOS/actions/runs/49190849428), [Cardputer](https://github.com/vincentteuben/PocketOS/actions/runs/49190849373), [interactive WASM](https://github.com/vincentteuben/PocketOS/actions/runs/49190849355), [RAITH Linux](https://github.com/vincentteuben/PocketOS/actions/runs/49190849382). See ../qualification-ledger-2026-12-13.md and ../integration-review-2026-12-13.md. No fresh compile, coverage measurement or physical test performed for this register.

## Optional native app-private storage

Existing `PocketOSAppContext::private_memory()` keeps its fixed 256-byte,
zero-initialized, per-app/per-OS byte buffer and existing bounds. It is not
resized and does not promise object alignment. Native apps needing larger or
typed state can explicitly opt in:

```cpp
struct AppState {
    int selected = 0;
    uint8_t history[1024] = {};
};
if (auto* state = context.private_object<AppState>()) {
    // Use stable, value-initialized state, owned by this PocketOS instance.
    state->selected = 2;
}
```

Alternatively `extended_private_memory(bytes)` supplies zeroed raw storage.
The first successful request determines the exact size and raw/typed identity;
subsequent requests must match. These two forms share one optional allocation
per app, separate from the legacy buffer. No allocation happens until requested,
and no pointer moves or is freed on app exit/relaunch. The owning OS destroys
typed objects once and releases allocations at teardown after stopping its audio
callbacks. Constructors/destructors must not throw, access the OS, or re-enter
the allocator; callbacks and allocations are on the cooperative OS thread, not
audio/interrupt callbacks. Do not retain pointers beyond OS lifetime.

Allocation can fail: handle a null result rather than falling back to shared
global state. Native targets enable this by default; freestanding targets
default off unless they provide a heap and set `POCKETOS_EXTENDED_APP_MEMORY=1`.
The interactive WASM target opts in to its existing bounded heap, while the
minimal FOUNTAIN target stays heap-free. The default per-app requested-payload
limit is 32 KiB (`POCKETOS_EXTENDED_APP_MEMORY_LIMIT`, configurable by target);
allocation also needs a small header and remaining heap. Alignment is
`max_align_t`, not arbitrary over-alignment. `extended_private_memory_limit()`
returns zero on disabled targets. No change to platform, hardware contract,
native app descriptor or external package ABI.

PERF is the first migrated large-state app: result table, working framebuffer,
navigation and completion flag are owned by the instance. Its benchmark
implementation still uses cooperative global scratch for timing individual
operations; simultaneous multi-threaded benchmark execution is not supported.

The interactive acceptance runs the real allocator self-test cold and after
PERF holds a live allocation. FAST also compiles that guest allocator under
distinct host symbols and exercises a fragmented heap with guarded payloads,
complete free-run exhaustion and reuse. No actual browser is implied by FAST.
