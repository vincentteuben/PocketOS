# RC4 Tab5 physical qualification — NOT RUN

## Compiler gate

Install the official ESP-IDF v5.5.2 ESP32-P4 toolchain, then from the archive
root:

    . /path/to/esp-idf/export.sh
    sh build.sh tab5 test
    sh build.sh tab5 matrix

Matrix entries: default, minimal, camera-ppa, usb-ble, rs485-ppa, usb-ppa.
For one profile: sh build.sh tab5 profile camera-ppa. Every profile has
its own resolved config, ELF, binary and checksum. All must pass compilation;
retain the dependency lockfile and identical evidence artifacts.
The profile gate checks the actual Kconfig output; an ignored default is a
failure, not PASS. CI is in .github/workflows/ci.yml, with separate jobs.

## Physical checklist

Record date, owner, board serial/revision, panel driver, battery or USB power,
C6 firmware version, resolved sdkconfig and exact flashed binary SHA-256.
Back up the existing flash before installing. This is a new factory partition
layout, not OTA. Use expendable FAT cards and a controlled external fixture.
No test auto-formats storage or flashes the C6.

Mark one status per row: PASS / FAIL / BLOCKED / NOT RUN, include log evidence.
No entries are pre-filled as PASS.

| Test | Stimulus and acceptance | Status |
|---|---|---|
| First light | Boot without serial monitor, battery and USB separately; display and launcher, correct panel revision | NOT RUN |
| Display | Asymmetric RGB565 test pattern, 4 rotations, dirty redraw, full/partial frames, brightness 0-100%, no freeze | NOT RUN |
| Touch | All four corners, drag, gestures, repeated taps, rotation mapping | NOT RUN |
| Memory | Log memory, repeated app cycles, 60 min soak, no allocation failure or progressive growth | NOT RUN |
| IMU | Known gravity and angular movement on all axes, no stale success | NOT RUN |
| RTC | Clock set/readback, leap date, loss-of-voltage flag, backup time, daily alarm/clear, independent wake test | NOT RUN |
| Audio | Test tone, volume, recording/playback WAV, clipping, dual mic channels, capture-stop, headset plug/unplug | NOT RUN |
| Camera | Confirm negotiated frame size and orientation, preview, full still PPM bytes/readback, repeated start/stop, timeout and missing SD, cancellation | NOT RUN |
| SD | Export/readback checksum, remount, full/no card, removal handling, interrupted still save | NOT RUN |
| C6 Wi-Fi | Scan, explicitly join, DHCP/IP, HTTP, certificate-validated HTTPS, timeout, leave, repeat | NOT RUN |
| BLE | Scan, connect, GATT discovery/read/write; explicit pairing and CCCD notification; coexistence with Wi-Fi; disconnect/reset | NOT RUN |
| USB | Host profile, powered fixture, boot keyboard, mouse touch/release, FAT mount/readback/removal | NOT RUN |
| RS485 | RS485 profile, controlled loopback, byte equality, TX/RX direction, repeated packets | NOT RUN |
| Grove | Known I2C slave probe/read/write; absence and NACK | NOT RUN |
| M5-Bus GPIO | Safe fixture, known inputs and outputs, app exit returns outputs to input | NOT RUN |
| M5-Bus SPI | USB host disconnected, CS16/MOSI18/MISO19/SCK5 fixture, correct mode and bytes; blocked in USB profile | NOT RUN |
| M5-Bus UART | Fixture GPIO37/38, 115200 8N1, loopback and exit release | NOT RUN |
| Power | Known rail/load, calibrated voltage/current reference, charge/headphone raw polarity, expansion rail and antenna control | NOT RUN |
| USB serial | Monitor close/open, input/REPL, no freeze unconnected | NOT RUN |
| PPA | camera-ppa profile, boot self-check exact all rotations, fill/blit comparison, repeated partial/full frames and CPU fallback | NOT RUN |

## Collect actual benchmark data

Build and flash the camera-ppa profile only after successful compile and board
backup. Use the same build directory for monitoring, save one complete boot
serial log with several hundred present operations:

    cd src/platform/tab5_native
    idf.py -B build-rc4-camera-ppa -D SDKCONFIG="$PWD/build-rc4-camera-ppa/sdkconfig" -p /dev/ttyACM0 monitor

Capture output to a text file using your serial terminal. Then:

    python3 benchmark-report.py actual-tab5-uart.log --require-ppa

Do the same with default (CPU) profile without --require-ppa. Record
ROTATE_BENCH, PPA_FILL_BENCH, PPA_BLIT_BENCH and PRESENT lines. The parser
rejects host-only test logs, mixed boots, false verification and missing PPA
results. Timer resolution and workload can dominate microbenchmarks.
Presentation latency is not rendered FPS; independently measure actual
frame cadence with the same app, rotation and dirty workload.
