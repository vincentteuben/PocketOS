# PocketOS Android native — first-light candidate

Builds the original PocketOS Core, Silk and thirteen built-in applications from the canonical source manifest using the Android NDK. Java owns SurfaceView, lifecycle, touch transport and Android tone playback; native C++ renders RGB565. No WebView, WASM, SDL or replacement launcher. This initial target uses direct Core boot and the local Android presenter, not ATUM/RAITH qualification. App-private storage supports the original TODO app. RTC and tone audio output are now advertised; network, microphone and physical sensors are not.

JDK 17, Gradle 8.9, Android SDK 35, NDK 27.2.12479018, CMake 3.22.1:

    cd src/platform/android
    gradle :app:assembleDebug

Install app/build/outputs/apk/debug/app-debug.apk, or download the PocketOS-Android-native artifact from a successful Android native APK workflow. Universal debug APK (ARM64 + x86-64); no permissions. Verify SHA256SUMS after extraction. Debug signing keys may vary by CI runner; do not uninstall an existing build without backing up required data.

Physical acceptance: launch and inspect Silk and Launcher, tap HELLO and return HOME, verify four corners and swipe, background/foreground, close and reopen. Observe CORE INIT PASS and FIRST RGB565 FRAME PASS via adb logcat -s PocketOSNative. Native build and real-device acceptance are separate gates. Surface recreation currently cold-boots Core; full PCM audio, SPECTACLE, RIDDIM, ATUM and RAITH integration are later gates.

The Android SDK setup and RGBA8888 native surface presentation follow the existing [ATUM-Ports Android Spectacle implementation](https://github.com/vincentteuben/atum-ports/tree/main/targets/android). Core pixels remain RGB565; only the Android compositor boundary converts them. RAITH-Ports main currently lists Android as planned. This is not yet a claim that the independent RAITH kernel is integrated into PocketOS.

## S21 Ultra first light (2026-12-16)
The operator supplied a photo of the original launcher on a physical Galaxy S21 Ultra 5G running c83797a. Display first light PASS; touch, persistence and other apps are not independently qualified by this photo. The fixed 1280x720 framebuffer stretched on the 20:9 display. This candidate allocates native buffers at the actual Android view pixel size (up to 3200x1440 on the S21 Ultra when WQHD+ is active). Size changes rebuild Core, preserving app-private files; no forced display-mode change. Touch uses the matching surface bounds. TODO uses its existing UI, database and checksum; native file storage uses atomic replacement under Android's private files directory. Test capture, app exit, process restart and saved item. Reminder timing and full high-DPI TODO layout still require physical validation. Debug APK signing remains CI-local; replacing a differently signed APK requires uninstall, which deletes app data.

## Native touch launcher
The Android-only launcher uses a six-column touch grid where space permits, with UI dimensions based on the Tab5 720-pixel short-edge baseline. At 2400x1080 the square tiles are 288 px and labels 45 px high; at 3200x1440 they are 384 px and 60 px. The launcher title bar uses the same scale. Vector icons are rasterized at the target size, not enlarged from the desktop bitmap; the core and scanout remain at the actual surface resolution. Drawing and touch use the same grid geometry. Individual apps retain their existing layouts pending app-by-app high-DPI validation. The Android home-screen icon is the existing PocketOS/KEHMRA crown (including its original jewels), with adaptive and legacy drawable resources.

## Android app scale and Alarm
The native view now uses a logical RGB565 short edge of at most 720 pixels (1600x720 for a 20:9 phone). Android presents this buffer across the full native view without aspect stretching. This intentionally trades native-density raster detail for consistent, larger app controls and text; touch maps to the same logical coordinates. Launcher ratios and the original crown icon are retained, with a second launcher page for the thirteenth visible app. The existing Alarm app uses local civil time from the Android C library, private persistent storage and nonblocking AudioTrack sine tones using media volume. It is not an Android system alarm: the Core loop runs only while the Activity is resumed; no wakeup, lock-screen or background delivery is promised. Physical tests: alarm list, toggle, timer, audible tone, persistence, TODO keyboard and launcher paging. Boot PCM and app-by-app layout qualification remain open.

## RIDDIM Android
The original RIDDIM app is enabled, including the sequencer, instruments, mixer, keyboard, pattern bank and song arranger. Its native PCM16 contract copies samples across JNI; an AudioTrack streaming worker writes complete repeating clips, applying the latest queued replacement at the next submitted loop boundary (same sample rate/channel format). One-shot previews use a separate static track and Alarm keeps its own tone track. Audio is paused when the Activity is paused, stopped on surface loss, and loop transport state is reset on a new Core. The existing app-private storage supports bank and song files. Physical tests are required for audible playback, latency, loop continuity, live edits, save/load and lifecycle. The Android media volume and PocketOS volume both affect output. No background playback or glitch-free timing claim.

## Time

The built-in Time launcher tile displays the local system clock as fullscreen HH:MM in both themes. It scales to the logical framebuffer in either orientation; physical acceptance includes a minute rollover, theme switching and returning HOME.
