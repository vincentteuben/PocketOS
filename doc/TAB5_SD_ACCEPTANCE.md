# TAB5 SD physical acceptance (pending)

Historical first independent SD compile PASS:
[a3cca92 / run 49435319312](https://github.com/vincentteuben/PocketOS/actions/runs/49435319312).
This proves compilation, not a physical mount or read.

## Preparation

- Use a spare backed-up FAT32 microSD card and the qualified native `tab5` firmware.
- Record the exact source SHA and artifact/run. The old `tab5_sd` target is retired; use `sh build.sh tab5 pio-build` (or `pio-flash` only when ready to upload) as documented in the [native Tab5 guide](../src/platform/tab5_native/README.md).
- Generate a new local fixture directory: `python3 tools/make_tab5_sd_fixture.py tab5-sd-fixtures`.
- With the device off, copy one case's resources folder to the card root.
  Remove only your own previous fixture files between cases.
- If flashing manually, back up device firmware/data first. Never erase all
  flash, format the card, or remove the card while powered.

## Acceptance

| Case | Expected | Result |
| --- | --- | --- |
| Valid | SD mounted; STORAGE shows capacity and red/green/blue/white quadrants (TL/TR/BL/BR) | pending |
| Relaunch STORAGE | Same preview, no reset or progressive allocation | pending |
| Cold restart valid | Same preview; built-in resources unchanged | pending |
| Malformed P565 | Mounted, NO ASSET; launcher/embedded resources intact | pending |
| Missing texture | Mounted, NO ASSET | pending |
| No card | SD unavailable, STORAGE NO MEDIA; normal launcher | pending |

Serial baud: 115200. Record mount message, capacity, core init, first RGB565
frame, and relevant heap logs. Capture one photo of valid and missing previews.
Hash the fixture files before/after testing to detect unintended modifications.
This fixture exercise is read-only at the asset level. The current native
Tab5 provider also has app storage write hooks; SDK mount and ordinary app
saves may modify filesystem metadata or app-owned files. Do not equate asset
preview with write/persistence qualification. Exercise supported app save/reopen
separately on spare backed-up media, and do not infer power-loss atomicity.
No hotplug or arbitrary writes are part of this fixture milestone.

M5Stack SPI pin reference: https://docs.m5stack.com/en/arduino/m5tab5/microsd .
SCK 43, MISO 39, MOSI 44, CS 42. Formatting on mount failure is disabled.
