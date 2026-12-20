# M5Stack Tab5 — native PocketOS 1.1 RC4

**Source candidate, not firmware-qualified.** See
[RC4 release evidence and capability matrix](../../../docs/RC4_RELEASE.md).
RC2 architecture and original physical checklist are retained in
[historical RC2 platform notes](../../../docs/RC2_TAB5_PLATFORM.md).

PocketOS Core owns GUI and RGB565 drawing, with an independent C++ provider
for native peripherals. RAITH, Arduino, SDL and LVGL are not required.
ESP-IDF and its FreeRTOS runtime are required. The C6 must already have
compatible ESP-Hosted firmware for the radio-enabled profiles; this target does not flash it. The default PlatformIO profile is camera-ppa-offline; see [test instructions](../../../TEST_TAB5.md).

## Build and configuration

From the repository root:

```sh
sh build.sh tab5 test
. /path/to/esp-idf/export.sh # ESP-IDF 5.5.2 with ESP32-P4 toolchain
sh build.sh tab5 profiles
sh build.sh tab5 matrix
sh build.sh tab5 profile usb-ble
```

All seven named configs are isolated; actual IDF 5.5.2 builds and resolved
configuration checks must pass. USB host and RS485 are mutually exclusive.
See [RC4 physical qualification](../../../docs/RC4_TAB5_ACCEPTANCE.md).
Retain real firmware and generated dependency lockfile after successful CI.


The partition table is a new factory-image layout, not an OTA update.
Confirm board/panel revision, flash/PSRAM and P4 silicon revision, and make
a flash backup before flashing. Flash only your own board after compiler
success. Use expendable FAT microSD and USB media; writes are not atomic.
No automatic formatting or flash erase is performed by the build script.
Do not enable expansion power, charge controls or transmit onto an external
bus until the actual hardware setup has been checked.

From the repository root, after successful build and backup:

```sh
sh build.sh tab5 profile camera-ppa
sh build.sh tab5 flash-profile camera-ppa /dev/ttyACM0
sh build.sh tab5 monitor-profile camera-ppa /dev/ttyACM0
```

Each profile retains its own configuration and flash layout. The profile wrappers check the exact config and binary before invoking IDF. Never flash an unverified profile or a different board.

## Native app

Launch **Hardware** from the Tab5 launcher. Use the pages to inspect sensors,
capture/play a short WAV, preview/save a camera thumbnail or full negotiated-resolution still, scan/connect to
Wi-Fi, discover/read/write BLE characteristics, inspect USB HID reports and
exercise a FAT volume, TX/RX RS485, test Grove I2C and M5-Bus GPIO/SPI/UART, read/set the RTC and daily alarm,
inspect power/expander states, change power/antenna/charge controls, test
SD/USB storage, and inspect PPA diagnostics. Operations report explicit
statuses. Exclusive camera, PCM and BLE operations are released on app exit.
Select the corresponding optional boot profile for USB, BLE or RS485.
Credentials are entered by the owner and are not persisted by the demo.
Mic peak sampling does not automatically record. The camera starts only
on explicit request. Device peripherals do not belong in the portable Core.

## Physical acceptance (not executed here)

- First light, resolution, brightness, color test, 4 rotations, touch corner
  mapping and gestures, memory headroom, 30 min soak.
- Known IMU axes; verified RTC time/set, invalid voltage and retained time.
- Record/playback loop and WAV, tone, mute, headset, clipping and mic noise.
- Camera image orientation/formats and save/readback.
- SD and USB read/write checksums, absent/full/removed media, USB HID hotplug.
- Wi-Fi scan/join/leave and HTTPS, C6 BLE scan/connect/read/write under actual
  hosted firmware; concurrent Wi-Fi/BLE conditions.
- RS485 external loopback and port exclusivity; Grove I2C external fixture.
- INA226 raw readings versus meter, charge/headphone state polarity, safe
  expansion power enable/disable, antenna select.
- PPA startup comparisons and diagnostics, software fallback on injected
  failure, measured on-device present/render latency and FPS with PPA on/off.
- Serial console connected/disconnected, USB or battery power, restart and
  repeated app activation; record exact firmware hash and board revision.

The CPU framebuffer remains canonical. PPA full-frame rotate is opt-in and
falls back to CPU; fill/blit timing is diagnostic only. No target benchmark
is claimed. A full negotiated-resolution still is implemented but not qualified. Video recording, unrestricted M5-Bus, BLE bonding and complete
battery/power management are not claimed. See the release matrix for more detail.
