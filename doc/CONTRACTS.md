# PocketOS programmer reference — Contracts

Source of truth: [PocketOS-Contracts 4fc27a9](https://github.com/vincentteuben/PocketOS-Contracts/tree/4fc27a97f209f231f355785defb20fee5df6c1d3). This sprint preserves all upstream declarations. The three vendored headers and their [lock](../tests/fast/contracts.lock) match the exact pinned blobs.

**The complete per-operation mapping is [CONTRACT_COVERAGE.md](CONTRACT_COVERAGE.md)** — 29 top-level hardware/resource contracts, 87 public callable operations (excluding C++ class lifetime), plus separate Store manifest contracts. Each operation records the pinned native audit, actual Registry keys with type/access/units, readiness, legacy Application ABI and PVM1 route, remaining audit gaps, and example/source fixtures. Its additional Contract-call columns and the [wire-format and executable package reference](VM_CONTRACT_OPERATIONS.md) give the current route for all 87 stable IDs. Its authoritative machine-readable inventory is [CONTRACT_COVERAGE.json](CONTRACT_COVERAGE.json).

The four runtime registries remain distinct. The PVM1 VM accesses copied Services values and independently opted-in Contract calls through the Application ABI only under explicit host policy; it cannot access private Core/Driver registry values, raw pointers, boot controls, unrestricted native peripherals or IO simply because an operation is present in the C++ contract. Use [VM instructions](VM_INSTRUCTIONS.md), [Registry schema](REGISTRY_KEYS.md), [public API](foundation/PUBLIC_API.md), [platform ABI](../src/pocketos/platform.h) and [controls](../CONTROLS.md) to implement apps. Do not equate transport availability with complete contract semantics, nor source support with hardware acceptance.

## Quick reference (current PVM1 transport and native constraints)

Every callable operation has a stable Contract ID. The 79 non-privileged IDs
have a native wire route; eight privileged IDs are hard denied. A wire route
does not establish the corresponding hardware provider on each target.
The original native audit remains in [CONTRACT_COVERAGE](CONTRACT_COVERAGE.md);
use the [current wire reference](VM_CONTRACT_OPERATIONS.md) and
[target matrix](VM_TARGET_CAPABILITIES.md) for executable PVM1 status.

| Contract | Current PVM1 route and provider constraints |
| --- | --- |
| [Accelerometer](Accelerometer.md) | Exact coherent SI samples with optional provider; legacy g retained in Registry |
| [Audio](Audio.md) | Optional native PCM queue; set_volume uses existing audio readiness and service |
| [Bootloader](Bootloader.md) | Six stable IDs, privileged ATUM/host boot; denied from bytecode |
| [Camera](Camera.md) | Optional exact RGB888 provider; full frame must fit bounded payload |
| [Clock](Clock.md) | Optional UTC date/time snapshot, setters, Unix epoch; headless Linux read-only |
| [Console](Console.md) | Optional dedicated raw guest stream; independent of kernel shell |
| [Display](Display.md) | Core RGB565 framebuffer; full-copy pixels bounded by VM RAM; absent headless |
| [File](File.md) | One VM-owned scoped stream token; no pointer transport; hosted providers only where wired |
| [Filesystem](Filesystem.md) | Scoped streams; optional exact CRUD/list/rename; update requires safe replacement provider |
| [GPIO](GPIO.md) | Optional exact mode/read/write provider; native expansion APIs are separate |
| [Gamepad](Gamepad.md) | Optional complete raw state; semantic Core actions remain separate |
| [Gyroscope](Gyroscope.md) | Exact coherent angular velocity with optional provider |
| [Http](Http.md) | Optional binary GET/status; VM deadline clamps native timeout |
| [Keyboard](Keyboard.md) | Optional app-owned raw HID queue; semantic navigation/text remains separate |
| [LightSensor](LightSensor.md) | Optional exact lux provider; simulated in RAITH NULL |
| [Memory](Memory.md) | Optional 64-bit total/free RAM bytes; legacy heap telemetry is a separate domain |
| [Microphone](Microphone.md) | Optional dedicated nonblocking PCM samples; no universal physical backend |
| [Mouse](Mouse.md) | Optional raw state; legacy semantic pointer/touch separate |
| [Network](Network.md) | Native snapshot/join/leave wire routes; readiness and native permissions required |
| [Orientation](Orientation.md) | Core sensor-backed screen orientation; lock is OS extension |
| [Power](Power.md) | Core provider telemetry; availability/readiness required, browser source uncertain |
| [Random](Random.md) | Core OS-scoped deterministic get/seed, not cryptographic |
| [Resource](Resource.md) | C++ descriptor, not a callable operation or wire pointer |
| [ResourceManager](ResourceManager.md) | Bounded copy of binary/text resources; no borrowed pointer |
| [Socket](Socket.md) | Optional scoped one-socket TCP/UDP token, RAITH NULL loopback tested |
| [System](System.md) | Version metadata; reset/shutdown stable IDs denied |
| [Timer](Timer.md) | Optional exact 64-bit monotonic provider, compatibility 32-bit API |
| [Touch](Touch.md) | Optional raw contacts with stable IDs; Event lifecycle exposes typed input fields separately |
| [Store metadata](CONTRACT_COVERAGE.md#store-separate-metadata-contracts) | Independent manifest contracts, not hardware API or PVM1 format |

## Verification

- `python3 tools/check_contract_coverage.py --check` checks the inventory and generated document against existing Registry metadata and vendored headers, offline.
- `python3 tools/check_contract_coverage.py --check --upstream /path/to/PocketOS-Contracts` also verifies the exact pinned upstream checkout, blobs and every operation signature. No network involved.
- `sh build.sh fast` runs native/ABI/VM and Registry tests as part of normal FAST qualification. See [examples and test entry points](CONTRACT_EXAMPLES.md).

This is source and runtime-fixture evidence, not a change to the canonical contract or hardware release qualification. See [Actions](https://github.com/vincentteuben/PocketOS/actions), [target matrix](TARGET_MATRIX.md) and individual target notes. Update the machine-readable inventory when provider/Registry/ABI/VM coverage changes, regenerate its Markdown and run the offline check.
