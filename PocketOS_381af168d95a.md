# PocketOS 1.1.0 verified build report — `381af168d95a`

This immutable report is generated from the public-header checksum. The authoritative human documentation is [PocketOS.md](PocketOS.md); the exact callable inventory is [PocketOS_API_381af168d95a.md](PocketOS_API_381af168d95a.md).

## Verification evidence

- Unit suite: PASS (58 tests, 2155 assertions, 0 failures).
- Public-header SHA-256 prefix: `381af168d95a`.
- Release-source SHA-256: `bdae15b9a1dfad45555086bd39ebd65cc873f2073c06d4ad10ad558a0e7b19a6`.
- Rendered executable documentation: `acceptance/build/validation.ppm`.

| Gate | Result | Evidence scope |
|---|---:|---|
| Unit, NULL and settings | PASS | machine-readable unit result and target settings matrix |
| Coverage | PASS | formal Core line threshold: 65% |
| Acceptance | PASS | serial-only and five display profiles |
| Performance | PASS | optimized shared benchmark |
| PPM golden | PASS | deterministic SHA-256 comparison |
| Freestanding | PASS | CRT-free compile, link and runtime helpers |
| Desktop SDL | PASS | current host compile; Linux runtime is the verified desktop |
| Sanitizers | PASS | AddressSanitizer and UndefinedBehaviorSanitizer |
| SDK examples | PASS | all official examples compile |
| Kiosk | PASS | single-app image boots with Silk and other apps omitted |
| Tab5 ESP-IDF profiles | EXTERNAL GATE | requires six successful target builds; run tab5 matrix |
| Tab5 peripheral acceptance | EXTERNAL GATE | requires actual board and measured PPA serial evidence |
| Waveshare compile | EXTERNAL GATE | PlatformIO evidence is required by embedded-release |
| Waveshare hardware | EXTERNAL GATE | physical checklist and >=60 minute soak are required by embedded-release |

## Artifact SHA-256

| Artifact | SHA-256 |
|---|---|
| `acceptance/build/validation.ppm` | `16a2c9b24ef9abe8b80cc01da18152e5372698853c03518d105473ad4fcbe311` |
| `src/platform/freestanding/build/PocketOS.elf` | `0ca7f4b26b04ac22ceb2aa86fbe7fe9efdd2b5ece56301b800210e9ecc527cfc` |
| `src/platform/ppm_800x480/build/screenshot.ppm` | `b6e577f9ee82ebc06b1a018e1587795dc46cb2a8aa1f5099f482f01abe60ad42` |
| `src/platform/linux_sdl/build/PocketOS` | `c21678a3f0b1d6f89cee773bd525162fbede06c252beb428b2fcd724dfd74c9a` |

Native app permissions are API-level operation checks, not process or memory isolation. Compiled apps share the firmware address space and receive 256 bytes of fixed private storage each. `.pos` files are unsigned, bounded graphics/GUI script packages.

## REPL command contract

The release suite covers command introspection, parser, script and acceptance behavior. The status below is suite-level evidence, not a per-command coverage claim.

| Category | Command | Purpose | Release suite |
|---|---|---|---:|
| Core | `reset` | Resets PocketOS. | PASS |
| Core | `version` | Shows PocketOS version | PASS |
| Core | `help [prefix]` | Shows compiled commands. | PASS |
| Core | `clear` | Clears REPL output. | PASS |
| Core | `core status` | Shows scheduler and memory telemetry. | PASS |
| Core | `core fps [10-60]` | Gets or sets the target frame rate. | PASS |
| Core | `core mode [one_tick|sleepy|no_brakes]` | Gets or sets scheduling/power mode. | PASS |
| Core | `core animations [on|off|toggle]` | Gets or sets animations. | PASS |
| Applications | `app list` | Lists compiled applications. | PASS |
| Applications | `app launch <id>` | Launches an application. | PASS |
| Applications | `app next` | Launches the next application. | PASS |
| Applications | `app previous` | Launches the previous application. | PASS |
| Applications | `app quick <app> [action] [value]` | Lists or invokes quick actions. | PASS |
| Applications | `app settings <app>` | Lists application settings. | PASS |
| Applications | `app setting <app> <key> [value]` | Gets or sets an application setting. | PASS |
| Drivers | `driver list` | Lists loaded drivers. | PASS |
| Drivers | `driver status <id>` | Shows driver registry values. | PASS |
| Services | `service list` | Lists loaded services. | PASS |
| Services | `service status <id>` | Shows service registry values. | PASS |
| Services | `service set <id> <key> <value>` | Writes a public service value. | PASS |
| Registry | `registry get <path>` | Reads a public registry value. | PASS |
| Video | `video status` | Shows FPS and frame timing. | PASS |
| Video | `video brightness [5-100]` | Gets or sets display brightness. | PASS |
| Video | `video orientation [0|90|180|270]` | Gets or sets screen orientation. | PASS |
| Graphics | `gfx reset` | Removes the REPL drawing overlay. | PASS |
| Graphics | `gfx clear <color>` | Clears the drawing overlay. | PASS |
| Graphics | `gfx pixel <x> <y> <color>` | Draws a pixel. | PASS |
| Graphics | `gfx line <x0> <y0> <x1> <y1> <color>` | Draws a line. | PASS |
| Graphics | `gfx rect <x> <y> <w> <h> <color>` | Draws a rectangle. | PASS |
| Graphics | `gfx fill_rect <x> <y> <w> <h> <color>` | Draws a filled rectangle. | PASS |
| Graphics | `gfx round_rect <x> <y> <w> <h> <r> <color>` | Draws a rounded rectangle. | PASS |
| Graphics | `gfx fill_round_rect <x> <y> <w> <h> <r> <color>` | Draws a filled rounded rectangle. | PASS |
| Graphics | `gfx circle <x> <y> <r> <color>` | Draws a circle. | PASS |
| Graphics | `gfx fill_circle <x> <y> <r> <color>` | Draws a filled circle. | PASS |
| Graphics | `gfx triangle <x0> <y0> <x1> <y1> <x2> <y2> <color>` | Draws a triangle. | PASS |
| Graphics | `gfx fill_triangle <x0> <y0> <x1> <y1> <x2> <y2> <color>` | Draws a filled triangle. | PASS |
| Graphics | `gfx crown <x> <y> [scale]` | Draws the system image. | PASS |
| Graphics | `gfx icon <name> <x> <y> [size] [color]` | Draws a semantic system icon. | PASS |
| GUI | `gui label [x y small|normal|big color] <text>` | Draws a label. | PASS |
| GUI | `gui panel <x> <y> <w> <h>` | Draws a themed panel. | PASS |
| GUI | `gui button <x> <y> <w> <h> <text> [pressed|selected]` | Draws any button state. | PASS |
| GUI | `gui progress <x> <y> <w> <0-100>` | Draws a progress control. | PASS |
| Audio | `audio beep [hz] [ms]` | Plays a tone. | PASS |
| Audio | `audio mute [on|off|toggle]` | Gets or sets mute. | PASS |
| Audio | `audio volume [0-100]` | Gets or sets output volume. | PASS |
| Input | `input status` | Shows touch and button state. | PASS |
| Theme | `theme [light|dark|toggle]` | Gets or sets the GUI theme. | PASS |
| Network | `network status` | Shows network status. | PASS |
| Network | `network scan` | Starts a network scan. | PASS |
| Storage | `storage status` | Shows storage status. | PASS |
| Power | `power status` | Shows battery status. | PASS |
| Date/time | `time get` | Shows the current time. | PASS |
| Motion | `motion get` | Shows raw gyro and accelerometer values. | PASS |
| Orientation | `orientation get` | Shows mode, lock, roll and pitch. | PASS |
| Orientation | `orientation lock [on|off|toggle]` | Gets or sets orientation lock. | PASS |
| Logging | `log tail [count]` | Shows recent kernel log entries. | PASS |
| Logging | `log level [trace|debug|info|warn|error]` | Gets or sets serial log filtering. | PASS |
| Logging | `log serial [on|off|toggle]` | Gets or sets serial log output. | PASS |

## Optimized performance report

```text
PocketOS performance results

Memory:
      alloc                        124306464.000 / sec.
      free                         126659352.000 / sec.
      memcpy_256b                  118811888.000 / sec.
      memset_256b                  225296448.000 / sec.

Core:
      rgb565                       898203584.000 / sec.
      mix565                       278940000.000 / sec.
      registry_hash                144927536.000 / sec.
      registry_set                 52409920.000 / sec.
      registry_get                 65088756.000 / sec.

Gfx:
      attach                       523690784.000 / sec.
      begin_frame                  721500736.000 / sec.
      clear                         1739562.625 / sec.
      draw_pixel                   161812288.000 / sec.
      draw_line                    13998250.000 / sec.
      draw_rect                    26772434.000 / sec.
      fill_rect                     5021520.500 / sec.
      draw_round_rect                576092.188 / sec.
      fill_round_rect               1780151.375 / sec.
      draw_circle                   6734006.500 / sec.
      fill_circle                   1565295.125 / sec.
      draw_triangle                 6859382.500 / sec.
      fill_triangle                  380662.344 / sec.
      draw_text_small                269700.812 / sec.
      draw_text_normal               123982.953 / sec.
      draw_text_big                   51903.113 / sec.
      text_width                   114000000.000 / sec.
      text_height                  301764160.000 / sec.
      draw_icon_1bpp                 641797.062 / sec.
      draw_image_rgb565              254668.938 / sec.
      draw_image_scaled              249687.891 / sec.
      fade_to                         55668.957 / sec.

Benchmarks: 31
```

## First build

```sh
sh build.sh release
sh build.sh desktop
```

The first command regenerates this report only after unit, acceptance, performance and screenshot targets pass. The second launches PocketOS and the Core-owned REPL on SDL2.
