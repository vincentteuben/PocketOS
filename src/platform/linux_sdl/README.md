# portable desktop SDL target

This SDL target is the optional interactive desktop build for Linux, macOS,
and Windows/MSYS2.
It displays the exact Waveshare logical resolution: **368 x 448 RGB565**.

## Build and run

From the repository root:

```sh
sh build.sh desktop
```

This is also the third stage of the no-argument root command: GTest/coverage
and the optimized performance report must pass before SDL is built and
launched.

Build without launching:

```sh
sh build.sh sdl32 --no-run
```

No SDL development headers are required. `platform_sdl.cpp` dynamically loads
SDL2 as a Linux `.so`, macOS `.dylib`/framework, or Windows `SDL2.dll`. On
Ubuntu the only runtime package normally required is:

```sh
sudo apt install libsdl2-2.0-0
```

`build.sh` starts one process with two native SDL windows:

- `PocketOS - Desktop SDL`: the 368x448 device display;
- `PocketOS REPL`: a 720x560 kernel command interface.

The REPL window is not a terminal emulator or a log follower. Core renders its
RGB565 framebuffer using the PocketOS font/graphics stack, while SDL only
transports keyboard events and presents pixels. Serial/log output remains in
the shell that launched `build.sh`, so it cannot obscure either SDL window.

## Controls

- mouse / touchscreen: PocketOS touch
- Left / Right or horizontal swipe: previous / next app
- top-edge swipe down / swipe up: open / close current-app quick actions
- I/J/K/L: simulated accelerometer tilt and gyroscope motion
- REPL keyboard: text input, Backspace and Enter
- Esc / Q: close the simulator

The image boots through the staged status animation into `LAUNCHER` and includes
all 20 default apps, including the `CORE`, `INPUT`, `AUDIO`, `STORAGE` and
on-device `REPL` views. `GYROACCEL`
shows the six raw IMU channels. `ORIENTATION` shows portrait/landscape state
and exposes its lock quick action. `VIDEO` exposes theme and brightness quick
actions; `LEVEL` exposes angle zeroing; `AIR` exposes network scanning.
`ANIMATION` demonstrates direct, smooth and disabled property transitions;
`PERF` runs one benchmark per update to keep the UI responsive, then writes its
complete categorized report to the shared REPL/serial output; `HELLO` remains
the notification sample.

The platform also maps the Linux system clock to RTC, free disk space to the
storage driver, stdout to serial logging, SDL queued audio to the audio driver,
and exposes a deterministic simulated Wi-Fi scan for the AIR demo app.

## REPL

The REPL starts with `OK.`. Enter `?` for generated help, or filter it with
`help gfx`, `help video`, and similar prefixes. Example commands:

```text
version
core status
core fps 30
app next
video brightness 65
video orientation 90
motion get
orientation get
orientation lock on
gfx clear #001018
gfx line 20 20 300 200 #ffff
gui label "Hello World!"
gui progress 20 350 300 75
app list
app quick VIDEO BRIGHT 80
app settings REPL
```

The same command stream can be executed as a script with
`pocket_os_repl_execute_script()`. Repository examples are under `scripts/`.

Quoted arguments and `#` comments are supported. Hex colors beginning with `#`
remain values, so a future script can use lines such as:

```text
# PocketOS startup drawing
gfx clear #000000
gui label "Hello World!" # centered by default
```
