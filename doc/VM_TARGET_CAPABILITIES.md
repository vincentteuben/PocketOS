# PVM1 target capability matrix

An ID identifies a wire route, not a physical capability. This is a per-operation
source/test inventory; never use it to bypass the VM allowlist, native app
permissions, provider readiness or actual ABI result. Firmware on devices is
not qualified by this matrix.

| Target/profile | Dispatcher and evidence |
| --- | --- |
| Linux console | Real headless executable; all 87 sample ABI results checked by FAST; RAM-only storage and read-only UTC clock. |
| RAITH NULL | Simulated providers; explicit extended-operation and TCP loopback acceptance in its target executable. |
| RAITH Linux / Windows (including XL) | Extended dispatcher compiled; readiness and native provider behavior require separate target tests. |
| Native Linux SDL, Android, native TAB5, Cardputer ADV, Waveshare AMOLED, interactive WASM | Base dispatcher: common routes are provider-dependent; optional exact routes report missing capability by default. |
| FAST | Host Core fixture with mock exact providers enabled; not a device target. |

The following common-route provider wiring is a **source** inventory for the
other targets. Ready hardware, current app permissions and valid request sizes
are still required. "No" here means no corresponding exact platform hook, not
that the device lacks that hardware or its legacy PocketOS API.

| Target | Display 25–33 | Timer 83/84 (exact 64-bit) | Scoped File/Filesystem 34–42, 44, 46 | Safe update 43 |
| --- | --- | --- | --- | --- |
| Linux console | No display | Host monotonic | RAM | RAM |
| RAITH NULL / Linux / Windows | Logical RGB565 | Monotonic | Guest filesystem | Safe RAM/image replacement |
| Native Linux SDL | Logical RGB565 | Monotonic | No stream hook | No |
| TAB5 native | Logical RGB565 | Monotonic | No stream hook (legacy SD whole-file API separate) | No |
| Android native | Logical RGB565 | Monotonic | No stream hook (legacy host files separate) | No |
| Cardputer ADV | Logical RGB565 | No exact 64-bit hook | No stream hook | No |
| Waveshare AMOLED | Logical RGB565 | No exact 64-bit hook | Optional read-only SD candidate | No |
| Interactive WASM | Logical RGB565 | No exact 64-bit hook | No stream hook (legacy guest storage separate) | No |

Display.pixels requires the entire RGB565 frame in its bounded result span; most
displays exceed it. Lack of the exact 64-bit Timer wire provider does not mean
the VM has no execution clock: the native adapter's trusted 32-bit wrapping
clock remains independent of the guest-visible Timer64 operations.

Linux's numeric entries below are **expected sample ABI statuses**, not permission
grants. 0 = OK transport (also examine File::Result/Socket::Result), -1 = invalid
argument (the one-shot sample File token is stale/unopened), -3 = permission
denied, -4 = capability missing, -6 = not found, -7 = backend failure.
Linux's network operations are -3 because VMHOST has no Network permission;
Clock setters return -7 because the host is read-only. Legitimate File tokens
work during a stateful VM lifecycle; the sample resource is absent. RAITH NULL
acceptance covers marked extended routes, but the complete camera image exceeds
the PVM payload. The remaining common routes require provider-specific checks.

For targets without the extended dispatcher, the 'base build' column identifies
the routes which can run when their Core provider is present. Filesystem.update
additionally needs an explicitly safe replacement provider; stream-only targets
must report CAPABILITY_MISSING rather than truncate the original.

| ID | Operation | Linux console sample | RAITH NULL acceptance | Base build |
| ---: | --- | ---: | --- | --- |
| 1 | Accelerometer.get | -4 | Simulated | Missing |
| 2 | Audio.available | -4 | Simulated | Missing |
| 3 | Audio.write | -4 | Simulated | Missing |
| 4 | Audio.clear | -4 | Simulated | Missing |
| 5 | Audio.set_volume | -4 | Provider dependent | Provider dependent |
| 6 | Bootloader.tx | -3 | Denied | Denied |
| 7 | Bootloader.rx | -3 | Denied | Denied |
| 8 | Bootloader.capacity | -3 | Denied | Denied |
| 9 | Bootloader.write | -3 | Denied | Denied |
| 10 | Bootloader.read | -3 | Denied | Denied |
| 11 | Bootloader.boot | -3 | Denied | Denied |
| 12 | Camera.get_resolution_x | -4 | Simulated | Missing |
| 13 | Camera.get_resolution_y | -4 | Simulated | Missing |
| 14 | Camera.capture | -4 | Buffer too small | Missing |
| 15 | Clock.get_time | 0 | Simulated | Missing |
| 16 | Clock.get_date | 0 | Simulated | Missing |
| 17 | Clock.get | 0 | Simulated | Missing |
| 18 | Clock.set_time | -7 | Simulated | Missing |
| 19 | Clock.set_date | -7 | Simulated | Missing |
| 20 | Clock.set | -7 | Simulated | Missing |
| 21 | Clock.now | 0 | Simulated | Missing |
| 22 | Console.available | 0 | Simulated | Missing |
| 23 | Console.read | 0 | Simulated | Missing |
| 24 | Console.write | 0 | Simulated | Missing |
| 25 | Display.get_resolution_x | -4 | Provider dependent | Provider dependent |
| 26 | Display.get_resolution_y | -4 | Provider dependent | Provider dependent |
| 27 | Display.get_pixel_format | -4 | Provider dependent | Provider dependent |
| 28 | Display.set_pixel | -4 | Provider dependent | Provider dependent |
| 29 | Display.fill_span | -4 | Provider dependent | Provider dependent |
| 30 | Display.fill_rect | -4 | Provider dependent | Provider dependent |
| 31 | Display.clear | -4 | Provider dependent | Provider dependent |
| 32 | Display.get_pixel | -4 | Provider dependent | Provider dependent |
| 33 | Display.pixels | -4 | Provider dependent | Provider dependent |
| 34 | File.read | -1 | Provider dependent | Provider dependent |
| 35 | File.write | -1 | Provider dependent | Provider dependent |
| 36 | File.seek | -1 | Provider dependent | Provider dependent |
| 37 | File.tell | -1 | Provider dependent | Provider dependent |
| 38 | File.size | -1 | Provider dependent | Provider dependent |
| 39 | File.flush | -1 | Provider dependent | Provider dependent |
| 40 | File.close | -1 | Provider dependent | Provider dependent |
| 41 | Filesystem.open | 0 | Provider dependent | Provider dependent |
| 42 | Filesystem.create | 0 | Provider dependent | Provider dependent |
| 43 | Filesystem.update | 0 | Provider dependent | Provider dependent |
| 44 | Filesystem.read | 0 | Provider dependent | Provider dependent |
| 45 | Filesystem.remove | 0 | Simulated | Missing |
| 46 | Filesystem.get_size | 0 | Provider dependent | Provider dependent |
| 47 | Filesystem.rename | 0 | Simulated | Missing |
| 48 | Filesystem.list | 0 | Simulated | Missing |
| 49 | GPIO.set_mode | -4 | Simulated | Missing |
| 50 | GPIO.analog_read | -4 | Simulated | Missing |
| 51 | GPIO.digital_read | -4 | Simulated | Missing |
| 52 | GPIO.digital_write | -4 | Simulated | Missing |
| 53 | Gamepad.get | -4 | Simulated | Missing |
| 54 | Gyroscope.get | -4 | Simulated | Missing |
| 55 | Http.get | -4 | Simulated | Missing |
| 56 | Keyboard.is_down | -4 | Simulated | Missing |
| 57 | Keyboard.read | -4 | Simulated | Missing |
| 58 | LightSensor.get | -4 | Simulated | Missing |
| 59 | Memory.get_total | 0 | Simulated | Missing |
| 60 | Memory.get_free | 0 | Simulated | Missing |
| 61 | Microphone.available | -4 | Simulated | Missing |
| 62 | Microphone.read | -4 | Simulated | Missing |
| 63 | Mouse.get | -4 | Simulated | Missing |
| 64 | Network.is_connected | -3 | Provider dependent | Provider dependent |
| 65 | Network.get_ip_address | -3 | Provider dependent | Provider dependent |
| 66 | Network.connect | -3 | Provider dependent | Provider dependent |
| 67 | Network.disconnect | -3 | Provider dependent | Provider dependent |
| 68 | Orientation.get | -4 | Provider dependent | Provider dependent |
| 69 | Power.get_battery_percent | -4 | Provider dependent | Provider dependent |
| 70 | Power.is_charging | -4 | Provider dependent | Provider dependent |
| 71 | Power.is_external_power | -4 | Provider dependent | Provider dependent |
| 72 | Random.get | 0 | Provider dependent | Provider dependent |
| 73 | Random.seed | 0 | Provider dependent | Provider dependent |
| 74 | ResourceManager.retrieve | -6 | Provider dependent | Provider dependent |
| 75 | Socket.open | -4 | TCP loopback | Missing |
| 76 | Socket.connect | -4 | TCP loopback | Missing |
| 77 | Socket.write | -4 | TCP loopback | Missing |
| 78 | Socket.read | -4 | TCP loopback | Missing |
| 79 | Socket.close | -4 | TCP loopback | Missing |
| 80 | System.get_version | 0 | Provider dependent | Provider dependent |
| 81 | System.reset | -3 | Denied | Denied |
| 82 | System.shutdown | -3 | Denied | Denied |
| 83 | Timer.millis | 0 | Provider dependent | Provider dependent |
| 84 | Timer.micros | 0 | Provider dependent | Provider dependent |
| 85 | Touch.get | -4 | Simulated | Missing |
| 86 | Vibration.start | -4 | Simulated | Missing |
| 87 | Vibration.stop | -4 | Simulated | Missing |

Generated by [tools/pvm_target_matrix.py](../tools/pvm_target_matrix.py).
FAST checks this document and executes the Linux column against actual PVM1
dispatch. RAITH NULL runs [its acceptance suite](../src/platform/raith_null/main.cpp).
Update this inventory and its actual target tests together when wiring a provider.
For wire formats and payload constraints, see [all 87 operations](VM_CONTRACT_OPERATIONS.md).
