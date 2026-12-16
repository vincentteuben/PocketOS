# PocketOS programmer reference — Contracts

One quick reference per top-level contract class/struct. Contract source: [PocketOS-Contracts dfc7450](https://github.com/vincentteuben/PocketOS-Contracts/tree/dfc745064b8c35850cfd7b109e4a51248aeea5d0). PocketOS source audited at [c729c6b](https://github.com/vincentteuben/PocketOS/commit/c729c6b4016191d46d21a3babdfa9b1ccd4fdda0).

**Implemented** = an OS path exists, not a claim that every target implements the entire contract. **Partial** = OS adapter or subset; **Contract only / not verified** = no verified public OS bridge. Optional hooks, target settings and readiness determine actual availability. Test fixtures are not physical evidence. The PocketOS platform ABI and application API differ from the upstream C++ interfaces; use [public API](foundation/PUBLIC_API.md), [platform ABI](../src/pocketos/platform.h) and [controls](../CONTROLS.md) to implement apps. Do not call hardware classes directly from portable apps unless an explicit adapter is supplied.

| Contract | PocketOS support |
| --- | --- |
| [Accelerometer](Accelerometer.md) | Partial |
| [Audio](Audio.md) | Implemented, target-dependent |
| [Bootloader](Bootloader.md) | Implemented on ATUM targets |
| [Camera](Camera.md) | Contract only / not verified |
| [Clock](Clock.md) | Partial |
| [Console](Console.md) | Implemented, adapted |
| [Display](Display.md) | Implemented, format/profile dependent |
| [File](File.md) | Implemented on hosted; limited SD |
| [Filesystem](Filesystem.md) | Partial / hosted backend |
| [GPIO](GPIO.md) | Contract only / not verified |
| [Gamepad](Gamepad.md) | Partial |
| [Gyroscope](Gyroscope.md) | Partial |
| [Http](Http.md) | Partial / target-dependent |
| [Keyboard](Keyboard.md) | Partial / semantic adapter |
| [LightSensor](LightSensor.md) | Contract only / not verified |
| [Memory](Memory.md) | Partial / telemetry |
| [Microphone](Microphone.md) | Partial / level only |
| [Mouse](Mouse.md) | Partial / touch translation |
| [Network](Network.md) | Partial / target-dependent |
| [Orientation](Orientation.md) | Implemented, sensor support partial |
| [Power](Power.md) | Partial / target-dependent |
| [Random](Random.md) | Contract only / OS bridge not verified |
| [Resource](Resource.md) | Implemented |
| [ResourceManager](ResourceManager.md) | Implemented, bounded |
| [Socket](Socket.md) | Contract only / not verified |
| [System](System.md) | Partial |
| [Timer](Timer.md) | Implemented, width adaptation |
| [Touch](Touch.md) | Implemented, single contact at OS boundary |
| [Vibration](Vibration.md) | Contract only / not verified |

## Qualification

Source inventory only. Current cleanup regressions (Foundation, display matrix, Tab5 lifecycle, WASM and desktop XL at the original pre-cleanup revision) are not waived by this reference. See [Actions](https://github.com/vincentteuben/PocketOS/actions), [target matrix](TARGET_MATRIX.md) and individual target notes. Update the relevant page with any contract or platform capability change. Keep API signatures, units, ownership, failure semantics and implementation evidence distinct.
