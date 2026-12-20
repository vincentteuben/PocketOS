# PocketOS acceptance tests

These tests run complete PocketOS images against concrete platform contracts,
not mocked individual functions.

```text
                     Core RGB565 damage stream
                                |
             +------------------+------------------+
             |          platform conversion        |
             v                                     v
       1BPP / 2BPP                       RGB565 / RGB888
             |                                     |
             +-------- native bytes + image --------+
                                |
                       shared assertions
```

`sh acceptance/build.sh` builds and runs:

- headless SERIAL + LOG + REPL;
- 128x64 1BPP with two buttons;
- 250x122 2BPP e-paper with four buttons;
- 448x368 RGB565 with two buttons and all hardware capabilities;
- 800x480 RGB565 with eight buttons and all hardware capabilities;
- 1280x800 RGB888 with 32 buttons and all hardware capabilities.

Display checks boot the 28-app image, execute `scripts/acceptance_video.pos`,
assert the public registries and native output bytes, and write `.pgm`/`.ppm`
artifacts to `acceptance/build/` for visual inspection.
