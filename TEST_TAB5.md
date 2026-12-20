# Tab5 ESP-IDF test branch

This is the isolated V1.1 RC4 archive-derived source tree, **not a merge candidate for main**. Preserve main and the immutable RC4 ZIP. Real ESP-IDF compilation is the qualification gate; only the owner can attest physical operation.

## PlatformIO (recommended)

From the repository root, with PlatformIO Core 6.1.18 or newer:

    pio run -e tab5
    pio run -e tab5 -t upload --upload-port /dev/ttyACM0
    pio device monitor -e tab5 --port /dev/ttyACM0

The default `tab5` environment is camera-ppa. No separate ESP-IDF installation
or export script is required; the pinned pioarduino platform supplies IDF
5.5.2. Back up the existing flash before changing the partition layout.
Other environments: tab5_default, tab5_minimal, tab5_usb_ble,
tab5_rs485_ppa and tab5_usb_ppa. Substitute your actual serial port.
All profiles use the same native component and Kconfig defaults as the direct
ESP-IDF build. A resolved profile mismatch fails configuration.

## Local build and flash (direct ESP-IDF alternative)

Use ESP-IDF v5.5.2 with ESP32-P4 tools installed, and a compatible Tab5 C6 image. Identify the physical board, panel and the USB serial port. Back up the existing flash before changing partition layout. No erase, SD formatting or automatic flashing of the C6 is done by the provided scripts.

    . /path/to/esp-idf/export.sh
    sh build.sh tab5 test
    sh build.sh tab5 profiles
    sh build.sh tab5 matrix

Select one of default, minimal, camera-ppa, usb-ble, rs485-ppa, usb-ppa:

    sh build.sh tab5 profile camera-ppa
    sh build.sh tab5 flash-profile camera-ppa /dev/ttyACM0
    sh build.sh tab5 monitor-profile camera-ppa /dev/ttyACM0

Only flash after the selected profile has successfully built. Substitute the actual port. USB host and RS485 are mutually exclusive. M5-Bus SPI cannot coexist with USB host. Follow the board electrical specifications before connecting an external fixture or enabling power/charging.

Use the native Hardware app. See [the physical checklist](docs/RC4_TAB5_ACCEPTANCE.md), [the capability boundary](docs/RC4_RELEASE.md) and [the platform README](src/platform/tab5_native/README.md). The user performs actual tests with every supported mode. CI is not physical validation.

CI uploads app, ELF, bootloader, partition table, resolved sdkconfig, dependency lock and flash arguments after successful builds. A local IDF profile build/flash is recommended to ensure identical SDK/configuration. Never flash just the app bin to address zero.
