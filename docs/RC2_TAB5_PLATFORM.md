# M5Stack Tab5 — native PocketOS 1.1 RC2

**Source candidate, not firmware-qualified.** The ESP-IDF 5.5.x toolchain and
physical Tab5 were not available during this release's host validation. No
flash binary, firmware build PASS, physical PASS or target FPS is asserted.

## Dependency boundary

PocketOS applications → services → drivers → existing PocketOSPlatform ABI →
this board adapter → ESP-IDF peripheral drivers + Espressif no-graphics BSP.
PocketOS Core alone owns GUI, fonts, drawing and the logical RGB565 framebuffer;
neither RAITH nor Arduino nor LVGL supplies the render pipeline. This port uses
FreeRTOS indirectly through ESP-IDF, and is not freestanding.

IDF component manifest pins espressif/m5stack_tab5_noglib 1.3.4,
esp_hosted 3.1.0 and esp_wifi_remote 1.6.5; the CI job requests IDF 5.5.2.
Transitive dependencies will be locked by the first real component resolution;
retain that generated lockfile after successful qualification. The existing
public header checksum must remain unchanged.

## Build and configuration

From the repository root:

```sh
sh build.sh tab5 test
# Install the ESP-IDF 5.5.2 P4 toolchain separately, then:
. /path/to/esp-idf/export.sh
sh build.sh tab5
cd src/platform/tab5_native
idf.py menuconfig
```

Menu **PocketOS Tab5** enables optional PPA (default OFF), mic-level sampling
(default ON), camera frame probe (default OFF), Wi-Fi scan (default ON), and
one of shared port idle (default), USB host or RS485. No camera recording or
microphone recording is performed. Shared port modes are mutually exclusive.
Wi-Fi uses the existing C6 firmware; no automatic pairing, credential
provisioning or reflash of the coprocessor is performed.

The partition table is a **new factory-image layout**. Before flashing,
confirm board revision, flash/PSRAM size, P4 minimum silicon revision and
existing flash backup. Flash only your own board, and only after the compiler
gate passes. This firmware does not preserve the factory application's
partition layout and is not an OTA update. Use an expendable FAT microSD
during physical testing. There is no automatic card formatting, nor erase
flash command in the build script. Do not select automatic card formatting.

```sh
# from repository root, AFTER the above checks and a successful build
sh build.sh tab5 flash /dev/ttyACM0
sh build.sh tab5 monitor /dev/ttyACM0
```

## Implemented code and acceptance matrix

Each row requires a physical PASS before being claimed as supported. A host
logic PASS is not a hardware driver PASS.

| Hardware | Source candidate path | Physical acceptance / outstanding |
|---|---|---|
| ESP32-P4 / PSRAM | Native app_main, two aligned 720×1280 RGB565 buffers, OS state in PSRAM | Boot log, 30 min soak, memory headroom, both board revisions |
| MIPI DSI, backlight | No-graphics BSP ILI/ST panel selection; native present and brightness | First light, RGB test card, 4 rotations, dirty rectangle, no tearing/freeze |
| Capacitive touch | BSP touch, inverse rotation mapping | Corners, drag, HOME/swipe; all panel revisions |
| BMI270 accel/gyro | I2C native BSP sensor, g and degrees/s | Stationary gravity, known axis rotations and disconnect failure |
| RX8130CE RTC | I2C BCD read with invalid-voltage check | Compare clock to reference; RTC set/timezone/persistent sync not implemented |
| SDMMC microSD | Mount, capacity MiB, scoped read/write | Read/write then readback checksum; absence/removal, full card. No hotplug recovery or atomic file replacement yet |
| ES8388 speaker | Codec worker bounded stereo tone queue and volume | Test tone, mute, concurrent mic, no crackle; arbitrary PCM playback not in current ABI |
| ES7210 mic | Codec worker peak level normalized 0..1, no samples retained | Quiet/loud input; no PCM API, recording or multi-channel capture |
| INA226 power | Read bus/shunt registers, expose voltage, SOC/source unknown | Compare with meter; fuel gauge/SOC, charging/USB source not inferred |
| USB Serial/JTAG | Bounded serial input/console | REPL input, console close/reopen, no battery-dependent freeze |
| C6 Wi-Fi | ESP-Hosted SDIO, async scan | Compile/configure actual C6, scan; provision/connect/REST and BLE not implemented |
| CSI camera | Optional capture/discard one frame via V4L2; no automatic capture | Validate format, frame and camera variant; no app camera contract/preview |
| USB host | Optional BSP host start, exclusive with RS485 | Attach/detach/power; HID/mass storage and enumeration diagnostics not implemented |
| RS485 | Optional UART1 half-duplex receive byte count, no auto TX | Loopback/external fixture, direction; transmit and app protocol not implemented |
| Headphone detect, charge controls, external port/Grove, user power controls, BLE | Board-specific follow-up | Not implemented or qualified; no claim of complete peripheral support |

Power readings use the INA226 bus register (1.25mV per LSB) and shunt
register (2.5µV per LSB). The current platform ABI does not carry independent
valid flags for battery percentage/source; unavailable SOC uses -1 and the
Power app displays unknown. Never infer a battery percentage from raw voltage.

SD paths stay under `/sdcard/pocketos`, no automatic migration from another
target. Existing files are written directly: do not use irreplaceable data until
power-loss and SD-removal behavior are qualified.

## Graphics acceleration contract (optional, local)

`tab5_logic.h::FrameAccelerator` is a small C++ sidecar to the frozen platform
ABI. It offers an optional synchronous, bit-exact RGB565 full-frame
transformation. No mandatory acceleration or separate graphics engine.
The PPA scale/rotate/mirror backend uses 1:1 scaling with no color swap.
It accelerates rotated complete frames only. Partial damage always uses CPU.
At startup the opt-in backend compares asymmetric test patterns pixel-for-pixel
in all supported rotated modes; a failed/incorrect operation disables the
accelerator for the rest of the boot. On an error the CPU rewrites the entire
frame, including any pixels the failing accelerator changed. A successful
hardware callback must make its output CPU-visible before returning.

Software remains default. PPA fill/blend, core glyph acceleration,
asynchronous DMA2D scanout and arbitrary blit/scale are deliberately not
advertised. A single IDF DPI framebuffer is used, with its synchronous
non-DMA2D copy path; tearing and bandwidth must be measured on silicon.
The driver logs `PRESENT count` every 120 presents (full/partial counts and
mean times in microseconds). Experimental PPA logs `ROTATE_BENCH` CPU/PPA
timings per rotation after the bit-exact self-check; neither timing is FPS.
Measure actual frame cadence from the PocketOS PERF app and serial logs.

## Hardware gate before release

1. Build normal, PPA+camera+RS485, and USB-host variants using IDF 5.5.2.
   Save the exact sdkconfig, dependency lock, chip/board revision and build log.
2. Run first-light, both landscape/portrait viewport mappings, touch corners,
   Home/swipes, core and 28 built-in app smoke; compare asymmetric RGB565 colors.
3. Run a 30-minute test with USB and battery power, SD reads/writes, audio
   output + mic input, IMU, RTC and Wi-Fi scan. Record memory and failure states.
4. Qualify camera, USB and RS485 separately, never combine shared pin modes.
5. Benchmark software vs PPA with identical content, resolution, rotation,
   target FPS, damage size, clock and power source. Save serial evidence and
   actual measured FPS, not host CPU timings. PPA remains opt-in until PASS.
6. Implement and qualify the outstanding peripheral functions listed above
   before declaring "all peripherals"; never substitute an initialized
   controller for a working end-to-end feature.

Sources: M5Stack Tab5 documentation
https://docs.m5stack.com/en/core/Tab5 ; Espressif BSP
https://components.espressif.com/components/espressif/m5stack_tab5_noglib/versions/1.3.4 ;
ESP-IDF PPA API https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32p4/api-reference/peripherals/ppa.html ;
ESP-Hosted configuration: https://github.com/esphome/esphome/blob/dev/esphome/components/esp32_hosted/__init__.py .
