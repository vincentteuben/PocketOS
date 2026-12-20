### Check all tasks first, some are depended or related to reach other!

# Todo
[x] Freeze Public App Contract 1.0 with app/display versions, minimum OS, capabilities and separate permissions.
[x] Add semantic target capabilities, compatibility rejection and compatible/missing/optional/minimum-version tests.
[x] Centralize the PocketOS version and derive runtime, help, tests, docs and release filenames from it.
[x] Correct App Store and `.pos` terminology; document script packages versus compiled native apps.
[x] Generate release test counts/evidence instead of hardcoded per-call PASS claims.
[x] Gate every claimed target, including freestanding, Waveshare compile and physical hardware attestation.
[x] Freeze and audit public headers; replace theme magic integers with semantic slots.
[x] Document the honest native-app permission/address-space model and bounded `.pos` trust model.
[x] Add sanitizer and fixed-capacity boundary coverage.
[x] Produce a clean source archive with hashes and no build/VCS/coverage artifacts.
[x] Add LICENSE, README, CHANGELOG, exact support matrix, known limits, Silk contract and naming cleanup.
[x] Add CI, formal coverage evidence, reproducible docs, SDK examples, kiosk profile and final 1.0 cheatsheet.
[x] linux-sdl target should display the FPS in the title-bar of the window.
[x] launcher now uses black/white images. Use a flat tile (square with rounded corners) in blue and set the icon and text color to the background.
[x] when the device rotates to landscape the screen gets mangled. More-over, I found out in the level app that my X/Y is swapped.
[x] Audio on waveshare device is still not working! audio on linux-sdl is working; I expect something in the audio driver code; check the git history, it used to work (many version ago).


# Are these all done?
[x] Applications are still in one cpp file. Make shure they stay in /src/apps, but give every application it's own directory. Use 0_ for bare nessecities, 1_ for core stuff 2_ for drivers, 3_ for services, 4_ for OS apps and 5_ for other default applications of PocketOS.
[x] internal ABI should be hidden from the Public PocketOS api. The public API should have a document (PocketOS_API_<checksum>.md). The first few lines are a quick introduction into PocketOS. After that, every Public PocketOS version is described and a PASS is added if the acceptance test for this function is passed. Also, the result of the performance test is added here (calls/sec.).
The last few lines is a example for impacient devs; how to compile their hello_world.cpp with PocketOS and run the example. This is THE document to open to quickly get up and running with PocketOS; a fired up dev that scrolls to the api to the end sees exactly what he wants to see; how to get it up and running.
[x] launcher now shows icons on panels, do not show the panels, only show the icon and name beneath it. If the icon is pressed, the whole panel "lights up" and the name/icon are now on a highlighted panel
[x] launcher can easilly fit 3 apps horizontally. Make sure launcer fills the whole screen with apps
[x] the icons for launcher are too small; can you scale them 2X and make the icons bigger?
[x] there is a PocketOS title-bar right now. That should be optional by the OS (POCKETOS_TITLE_BAR_ON). I don't care what's in there, as long as it's a GUI element and is aligned automaticly.
[x] If there are more apps than fit in the launcher, draw max 5 dots below the apps. Use these dots to indicate the page.
[x] When swiping up from the bottom, call the launcher (HOME function)
[x] Video-app: Make the FPS BIG. It's the most important thing here. The history is very fast (40ms) make this slower.
[x] Audio-app: to set volume should be a slider; it would be awesome to have 10 indicators (5 green, 3 yellow, 2 red) and have the volume visualized.
[x] Time-app: Use a BIG font (what's the biggest we got?) and add seconds to this. Display: HH:MM:ss
[x] Level-app: When I lay it down on the table, I see the blue dot jump from one side to the other... looks like a miscalculation
[x] GYRO-ACCEL-driver: don't touch it; it's perfect for now and a inspiration how the rest should look like.
[x] orientation-app: remove the ugly gray color of the panel.
[x] POWER: should have a state: icon of a plug or icon of a battery. That indicates if being fed from usb or battery.
[x] REGISTRY: scrolling should be WAY better.... it's almost hardly moving now. Just start on the scroll when a drag from the element is detected and make sure to keep spinning for a bit.
[x] LOG: Hardly readable.
[x] THEME: When pressing a color, we should be able to edit it. Make a fullscreen color picker for this.
[x] ANIMATION: Perfect for now!
[x] FOUNTAIN: remove the gray panel and all the other clutter. Add a FPS text in the top-left corner.
[x] REPL: I cannot type. When pressing the REPL window, make sure to popup a fullscreen keyboard and have text-input like that.
[x] PocketOS REPL SDL: pressing UP would recall last typed message, pressing DOWN would cycle up in history (default bash behavior)
[x] The acceptance test should render examples/01_hello_world
[x] On top of my GUI I want to have a "full-screen-frame". So a application in which none of the UI elements are being renderd.
[x] The should be a flappy bird game AND there should be a game library in the core of the OS. The gamelibrary uses GFX to blit sprites (with a given alpha-key, for instance #ff00ff or the RGB565 equivalent ). This functions should be in graphics, should be FAST and the game library should not care about this functionality, just call it. There should be a small ECS and properties like scale, rotate, etc should exist. The bird should jump, rotate and scale to make it nice. There will be 3 backgrounds: 1 pipes (foreground, one mountains (behind foreground) and one sky (behind mountains)). The bird should be a sprite. Make the flappy bird game like a showcase of what the game engine can do.
[x] I have a domotica controller and I can control the lights in my house. It's done by getting a few urls like:
http://domotica:8080/json.htm?type=command&param=switchscene&idx=1&switchcmd=On&passcode=. So, I need a few buttons and when I click them, just send urls. Create 4 buttons (off, pauper, gezellig, normal) and create 4 placeholder-urls for them. PocketOS will try to connect to a essid with a password, just place these in the settings.h (they will come from persitant storage in the future).
[x] Core should expose some CPU information: speed, nof cores, load, etc. This is the same information as the app for the core shows. This information can also be get from function interface of the core via REPL.
[x] At the end there should be a REPL script; like validation.pos. This REPL script is being executed and the output is compared. Every important OS function for rendering is called in this app. The output PPM can be used as documentation: The REPL script writes a string "ICONS" and simply renders every icon below it with the name besides it. After that it will Render the text "button" and it will render any state of the button besides it. The engine validation is the documentation!
[x] There should be a PocketOS titlebar. Left aligned the time in HH:MM, center aligned the 32x32 PocketOS logo and the name "PocketOS" that should come from the registry; it's known by the core (/root/os_name). Right aligned are 3 icons: Bell (alarm or muted), Wifi symbol (or striped through when not connected), battery symbol or power plug when connected to USB. There is no line beneath the titlebar.
[x] We have a GUI library a graphics library, but there is also a component that watches for gestures, spwans the launcher, spans the quick_action screen (when configured like that)... etc. I want to capture this functionality in 1 class (or so) and make a true framework/engine out of it. Silk is responsible for geastures and coupled functions. It's also the part that shows a notification in the screen and will manage default transitions and make everything sexy and smooth.
[x] orientation on the waveshare is now inverted (portrait==landscape, landscape==portrait). If the screen flips to landscape, the resolution changes and the whole GUI has to be re-renderd. Don't use fixed pixels anymore, let the GUI framework layout the elements.
[x] Silk is really "slick" it can be disabled in the silk service, but when a element is pushed, it's faintly scaled up. Scrolling is pixel smooth; it is responsive and has "rubber band" limits. It would be nice if SILK settings can be set from the settings file.
[x] When a app is running and the title bar is enabled; the PocketOS and logo are changed for the logo and name of the app.
[x] One app called "RAM" with a image of a chip who (just like a battery) drains. The chip will indicate the RAM memory (its written above it) and in the draining-bar; the percentage is shown.
[x] I would like a graph-library that draws a line-diagram with a gradient beneith it. Make it beautifull and moke it default voor the GUI library so all apps use it.
[x] There should be 3 types of cores: ONE_TICK; only 1 frameupdate and exit, SLEEPY_CORE (runs at a predef 50FPS and sleeps if too early), NO_BRAKES (runs at fast as it can!)
[x] Sound on waveshare is not working anymore...
[x] Network for PocketOS should be simple; I forsee only some HTTP get/post communication with REST API's... And stuff like ESSID / PASSWD should be set in the settings file.
[x] Filesystem for PocketOS should be simple; only FAT and simple stuff like reading/write text/bin files.
[x] PacketOS needs to be able to read a application from sd-card and run it.
[x] PocketOS needs a "app-store"; a app that will connect to a "server". This can be a simple 1-file python script that hosts a directory of pre-buid "apps". The address of the app-server will be configured in the settings file. The address of the app-server is something known in PocketOS.
[x] PocketOS needs security. Some kind of identity service that uses a unique address and couples it to a nice/person. PocketOS native apps share firmware memory, while guarded APIs and shared memory require explicit permissions.
[x] PocketOS needs a way of doing IPC probably using the event mechanism. Make a nice standard for it and use it in a HelloEvent example that uses 2 apps and communicates between them.
[x] Finish documentation. I forsee a "PocketOS.md". This is the main and only documentation and the bible on PocketOS. If it's not in here it does not exists. I also forsee a "PocketOS_<hash/checsum>.md". This is technical report on the PocketOS buid, the performance and how to compile your first hello world. This file will be generated by running unittests and performance/acceptance tests. It also describes the PocketOS API and lists all available commands. Every command that is listed has a background-story of unit-, acceptance and performance tests. If you read this document, you exactly know what your version of PocketOS can do and every PocketOS function that is available is listed there.
[x] Finish PocketOS. Make sure it supports linux (sdl), windows (sdl), OSX (sdl) and it supports esp32s3/riscv. It has a few supported platforms: a-shell on ipad, waveshare 1.8" esp32s3 super amoled devboard.
[x] I need a domotica application. Just 4 buttons that do a HTTP_GET for these url's:
    OFF: curl -u admin:domoticz 'http://domotica:8080/json.htm?type=command&param=switchscene&idx=2&switchcmd=On&passcode='
    FULL_ON: curl -u admin:domoticz 'http://domotica:8080/json.htm?type=command&param=switchscene&idx=1&switchcmd=On&passcode='
    COZY: curl -u admin:domoticz 'http://domotica:8080/json.htm?type=command&param=switchscene&idx=3&switchcmd=On&passcode='
    PORN: curl -u admin:domoticz 'http://domotica:8080/json.htm?type=command&param=switchscene&idx=5&switchcmd=On&passcode='
    Use dutch labels for the buttons "Uit", "Alles Aan", "Gezellig" en "Pauper".
[x] Silk needs to become something cool. Make sure it uses the PocketOS gamelibrary, the PocketOS GFX and GUI but let all effects, transitions, "os-polish" be handled by silk.
[x] PocketOS needs a power managener; it can be very simple; i forsee only SLEEPY_CORE to have some power management, NO_BRAKES will run as fast as possible (for games) and ONE_TICK will be used for validation/solo-rendering.
[x] Make sure the spirit of PocketOS is still alive after all tasks: 3 separated systems: core, platform, apps. A single build.sh in the root and a PocketOS.md file; nothing else!






















# I think finished but need to be processed in todo.md
- [x] Add an animated boot screen with the 64x64 crown, staged 32x32 driver/service status icons and a final fade.
- [x] Recognize left, right, up and down swipe gestures in Core.
- [x] Route horizontal swipes through the same previous/next behavior as hardware buttons 1 and 2.
- [x] Open quick actions with a top-edge downward swipe.
- [x] Render quick actions as round controls, including Core restart and VIDEO theme/brightness actions.
- [x] Add a launcher application with a paged 2x3 icon grid.
- [x] Render scrollable iPod/Android-style tables with rounded light panels and centered content.
- [x] Add fixed-capacity property animations with lerp timing, delay and duration.
- [x] Add the HELLO app, Press Me interaction and a five-second fading notification below quick actions.



# PocketOS TODO / completed architecture milestones

## Completed

- [x] Split monolithic OS into Core / drivers / services / apps / platforms.
- [x] Keep `src/main.cpp` intentionally tiny with one PocketOS include.
- [x] Build portable targets into `pocket_os.o`, `pocket_os_platform.o`, `pocket_os_apps.o`.
- [x] Move graphics algorithms into Core; platform VIDEO only supplies framebuffer + RGB565 blit.
- [x] Support packed 1BPP/2BPP/4BPP/8BPP masks and RGB565 image resources.
- [x] Standardize UI text on Small (16px), Normal (32px) and Big (2x 32px)
      using only generated 2BPP system fonts.
- [x] Add shared readable-source 32x32 1BPP icons for every driver, service and
      default application.
- [x] Document Core, driver and service internal contracts in layer headers.
- [x] Keep readable 32×32 1BPP graphics tests.
- [x] Make A-Shell/WASI unit tests portable and stack-safe.
- [x] Make LLVM coverage optional on hosts that do not provide coverage tools.
- [x] Remove repository-root PlatformIO configuration.
- [x] Make root `build.sh` a target dispatcher only.
- [x] Make `linux_sdl` the default Ubuntu desktop target; keep `a-shell_gtest` as the explicit portable test target.
- [x] Add per-target `pocket_os_settings.h`.
- [x] Make driver registration target-selectable.
- [x] Make service registration target-selectable.
- [x] Make default app implementations target-selectable at compile time.
- [x] Add standalone NULL target build.
- [x] Add target-local PlatformIO project for Waveshare ESP32-S3 1.8" Super AMOLED.
- [x] Document future 800×480 dependency-free PPM screenshot target.

## Next useful targets

- [x] `ppm_800x480` screenshot/golden-image target.
- [x] Linux SDL/window target at exact 368×448 with video, touch, buttons, audio, RTC, storage, serial and simulator inputs.
- [x] Pure freestanding compiler/linker target with custom libc helpers.

## Quality

- [x] Increase branch coverage across boot, animations, gestures, quick actions, launcher and notifications.
- [x] Add target-setting dependency validation (for example AIR requires NETWORK service).
- [x] Test every documented target setting combination in the mandatory GTest pipeline.
- [x] Add `linux_sdl` as default Ubuntu target at exact 368x448 RGB565.
- [x] Linux SDL platform supports video blit, mouse/finger touch, hardware-button keys, audio output/capture, RTC, storage, serial, simulated IMU and simulated network scan.
- [x] Keep SDL below the VIDEO driver: Core Graphics remains the only rasterizer.
- [x] Add a Core-owned kernel REPL with generated compile-time help, public
      command introspection, quoted arguments, comments and graphics commands.
- [x] Add a second Core-rendered SDL REPL window and serial REPL transport for
      the Waveshare target.
- [x] Add the REPL application with shared history, quick actions and settings.
- [x] Publish raw gyroscope and accelerometer channels through SENSORS and
      ORIENT on Waveshare, SDL and test platforms.
- [x] Add GYROACCEL and ORIENTATION apps with orientation-lock quick action.
- [x] Add a shared on-target performance suite, PERF application and optimized
      hosted benchmark target; gate the SDL build behind tests, coverage and
      the printed benchmark report.

## Open roadmap

- [x] Create polished, consistent applications for every compiled driver and
      service.
- [x] Add a Core monitor application showing active driver, service and app
      counts, scheduler workload, memory usage and other public Core state.
- [x] Audit Core functionality so all appropriate public functions, settings,
      quick actions and generated help are exposed through the REPL, allowing
      the complete OS to be operated from it.
- [x] Add a `scripts/` directory with representative PocketOS scripts and run
      them as end-to-end tests, including validation of the resulting video
      output.
- [x] Add an `acceptance/` test directory containing end-to-end platform
      profiles and shared behavioral assertions for:
  - [x] A serial-only platform.
  - [x] A 1BPP monochrome 128x64 platform with two buttons.
  - [x] A 2BPP 250x122 e-paper platform with four buttons.
  - [x] An RGB565 448x368 platform with two buttons, audio, touch and the full
        hardware capability set.
  - [x] An RGB565 800x480 platform with eight buttons, audio, touch and the full
        hardware capability set.
  - [x] An RGB888 1280x800 platform with 32 buttons and the full hardware
        capability set.
