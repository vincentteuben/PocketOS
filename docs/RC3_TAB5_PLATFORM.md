# M5Stack Tab5 — native PocketOS 1.1 RC3

**Source candidate, not firmware-qualified.** See
[RC3 release evidence and capability matrix](../../../docs/RC3_RELEASE.md).
RC2 architecture and original physical checklist are retained in
[historical RC2 platform notes](../../../docs/RC2_TAB5_PLATFORM.md).

PocketOS Core owns GUI and RGB565 drawing, with an independent C++ provider
for native peripherals. RAITH, Arduino, SDL and LVGL are not required.
ESP-IDF and its FreeRTOS runtime are required. The C6 must already have
compatible ESP-Hosted firmware; this target does not flash it.

## Build and configuration

From the repository root:

```sh
sh build.sh tab5 test
. /path/to/esp-idf/export.sh # ESP-IDF 5.5.2 with ESP32-P4 toolchain
sh build.sh tab5
cd src/platform/tab5_native
idf.py -B build-usb -D SDKCONFIG=sdkconfig.usb -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/usb-ble.defaults' build
idf.py -B build-rs485 -D SDKCONFIG=sdkconfig.rs485 -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/rs485-ppa.defaults' build
```

The optional USB/BLE and RS485/PPA configurations are separate; the default
shared port mode is idle. Both profiles need actual IDF compile validation.
Use menuconfig for settings; retain the generated dependency lockfile after
first successful component resolution. The manifest pins top-level versions.

The partition table is a new factory-image layout, not an OTA update.
Confirm board/panel revision, flash/PSRAM and P4 silicon revision, and make
a flash backup before flashing. Flash only your own board after compiler
success. Use expendable FAT microSD and USB media; writes are not atomic.
No automatic formatting or flash erase is performed by the build script.
Do not enable expansion power, charge controls or transmit onto an external
bus until the actual hardware setup has been checked.

From the repository root, after successful build and backup:

```sh
sh build.sh tab5 flash /dev/ttyACM0
sh build.sh tab5 monitor /dev/ttyACM0
```

For non-default builds, use the matching IDF build directory/configuration.

## Native app

Launch **Hardware** from the Tab5 launcher. Use the pages to inspect sensors,
capture/play a short WAV, preview/save a camera thumbnail, scan/connect to
Wi-Fi, discover/read/write BLE characteristics, inspect USB HID reports and
exercise a FAT volume, TX/RX RS485, test Grove I2C, read/set the RTC,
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
is claimed. No full-res camera/video, general M5Bus, BLE bonding or complete
battery/power management is claimed. See the release matrix for more detail.
