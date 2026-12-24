# PocketOS programmer reference — Contracts

Source of truth: [PocketOS-Contracts 4fc27a9](https://github.com/vincentteuben/PocketOS-Contracts/tree/4fc27a97f209f231f355785defb20fee5df6c1d3). This sprint preserves all upstream declarations. The three vendored headers and their [lock](../tests/fast/contracts.lock) match the exact pinned blobs.

**The complete per-operation mapping is [CONTRACT_COVERAGE.md](CONTRACT_COVERAGE.md)** — 29 top-level hardware/resource contracts, 87 public callable operations (excluding C++ class lifetime), plus separate Store manifest contracts. Each operation records the pinned native audit, actual Registry keys with type/access/units, readiness, legacy Application ABI and PVM1 route, remaining audit gaps, and example/source fixtures. Its additional Contract-call columns and the [wire-format and executable package reference](VM_CONTRACT_OPERATIONS.md) give the current route for all 87 stable IDs. Its authoritative machine-readable inventory is [CONTRACT_COVERAGE.json](CONTRACT_COVERAGE.json).

The four runtime registries remain distinct. The PVM1 VM accesses copied Services values and independently opted-in Contract calls through the Application ABI only under explicit host policy; it cannot access private Core/Driver registry values, raw pointers, boot controls, unrestricted native peripherals or IO simply because an operation is present in the C++ contract. Use [VM instructions](VM_INSTRUCTIONS.md), [Registry schema](REGISTRY_KEYS.md), [public API](foundation/PUBLIC_API.md), [platform ABI](../src/pocketos/platform.h) and [controls](../CONTROLS.md) to implement apps. Do not equate transport availability with complete contract semantics, nor source support with hardware acceptance.

## Quick reference (native audit and provider constraints)

For the current VM-specific transport and each operation’s availability, consult the [Contract-call reference](VM_CONTRACT_OPERATIONS.md). The summary below describes native platform constraints from the original audit, not the addition of stable operation IDs.

| Contract | PocketOS support |
| --- | --- |
| [Accelerometer](Accelerometer.md) | Adapted; SI-unit Registry aliases and legacy g preserved |
| [Audio](Audio.md) | Volume control; adapted PCM providers, no universal queue contract |
| [Bootloader](Bootloader.md) | Privileged ATUM/host boot; intentionally not a VM service |
| [Camera](Camera.md) | Native Tab5 preview/still provider, not canonical RGB888 capture |
| [Clock](Clock.md) | Calendar/time readiness and native Tab5 ClockRead/Set; no portable UTC epoch API |
| [Console](Console.md) | Adapted shell/serial text, not raw byte stream |
| [Display](Display.md) | App dimensions/rendering; format conversion and readback gap |
| [File](File.md) | Native scoped provider on hosted; no VM handles |
| [Filesystem](Filesystem.md) | Scoped native streams / whole-file backends; incomplete CRUD |
| [GPIO](GPIO.md) | Restricted native Tab5 expansion pins; no generic mode or ADC bridge |
| [Gamepad](Gamepad.md) | Semantic axes/actions, not full raw state |
| [Gyroscope](Gyroscope.md) | Adapted motion snapshot; readiness/axes target-dependent |
| [Http](Http.md) | Native text transport; no portable binary/timeout semantics |
| [Keyboard](Keyboard.md) | Semantic navigation/text; no universal raw HID queue |
| [LightSensor](LightSensor.md) | No verified public provider |
| [Memory](Memory.md) | Adapted 32-bit telemetry; no full 64-bit RAM domain |
| [Microphone](Microphone.md) | Level plus native capture routes, no canonical PCM read/availability |
| [Mouse](Mouse.md) | Semantic pointer/touch, no raw three-button state |
| [Network](Network.md) | Explicit connection knowledge/IP snapshot on native providers; no VM join/leave |
| [Orientation](Orientation.md) | Adapted sensor/display orientation; lock is OS extension |
| [Power](Power.md) | Adapted provider telemetry; availability/readiness required |
| [Random](Random.md) | No verified seedable provider |
| [Resource](Resource.md) | Borrowed native descriptor, not a wire format |
| [ResourceManager](ResourceManager.md) | Native bounded retrieval, no VM resource handles |
| [Socket](Socket.md) | No verified portable socket provider |
| [System](System.md) | Version metadata; reset/shutdown privileged |
| [Timer](Timer.md) | Optional exact 64-bit monotonic provider, compatibility 32-bit API |
| [Touch](Touch.md) | Single contact and semantic event adapter, no portable multitouch IDs |
| [Store metadata](CONTRACT_COVERAGE.md#store-separate-metadata-contracts) | Independent manifest contracts, not hardware API or PVM1 format |

## Verification

- `python3 tools/check_contract_coverage.py --check` checks the inventory and generated document against existing Registry metadata and vendored headers, offline.
- `python3 tools/check_contract_coverage.py --check --upstream /path/to/PocketOS-Contracts` also verifies the exact pinned upstream checkout, blobs and every operation signature. No network involved.
- `sh build.sh fast` runs native/ABI/VM and Registry tests as part of normal FAST qualification. See [examples and test entry points](CONTRACT_EXAMPLES.md).

This is source and runtime-fixture evidence, not a change to the canonical contract or hardware release qualification. See [Actions](https://github.com/vincentteuben/PocketOS/actions), [target matrix](TARGET_MATRIX.md) and individual target notes. Update the machine-readable inventory when provider/Registry/ABI/VM coverage changes, regenerate its Markdown and run the offline check.
