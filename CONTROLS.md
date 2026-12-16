# PocketOS — Controls

The authoritative user-facing control map. Physical controls are translated
by each platform adapter into PocketOS input or host actions; they are not
interchangeable just because two targets share the same Core.

Status vocabulary: **Implemented** = present in source; **CI verified** =
automated evidence for a named revision; **Hardware verified** = actual
operator/device evidence for a named revision. A mapping in this document is
implemented unless stated otherwise. See current Actions and target acceptance
records for qualification. Windows desktop parity is a candidate until its
new CI and physical tests pass.

## 1. SILK — common touch and pointer controls

A swipe may start anywhere on the guest display. On release, movement below
35 logical pixels on both axes is a tap; otherwise the dominant axis
determines the swipe direction (ties are vertical). Apps may receive drag
events before release.

| Input | HOME (LAUNCHER) | Active app | PULSE open |
| --- | --- | --- | --- |
| Tap | Open tile; footer selects page | App-specific | Activate control |
| Swipe up | HOME | HOME | Dismiss PULSE |
| Swipe down | Open PULSE | Open PULSE | Overlay-specific |
| Swipe left | Next launcher page, wrapping | Forward to app | Next overlay page* |
| Swipe right | Previous launcher page, wrapping | Forward to app | Previous overlay page* |

*PULSE controls take precedence; horizontal drags starting on its sliders
do not change page. Page navigation requires multiple pages.

Default SILK runtime registry values:

    service set SILK swipe_up 1
    service set SILK swipe_down 2
    service set SILK swipe_left 0
    service set SILK swipe_right 0

0 forwards to app; 1 HOME; 2 opens PULSE. Former actions 3 and 4
(previous/next app) are retired and forward to the app, as do unknown
values. HOME horizontal page navigation and PULSE handling take precedence
over these mappings. Defaults are recreated on initialization; no persistent
gesture editor is promised. App-specific actions remain in each app's own
documentation.

## 2. RAITH desktop — Ubuntu and Windows

Targets: raith_linux and raith_windows. Same 34-app desktop profile;
1280x720 physical guest framebuffer (profile L), with logical orientation changes.
Windows F1–F10 and SPECTACLE parity are implemented but awaiting
new Windows acceptance; a green Linux result is not a Windows result.

| Input | Meaning |
| --- | --- |
| Left mouse / drag | Touch / swipe on guest display |
| Escape in app | Normal app exit and HOME |
| Escape on HOME | Close PULSE if open; otherwise exit host |
| Left / right arrow | Previous / next HOME page; outside HOME, previous / next catalogue app; dismiss PULSE if open |
| Held arrow keys | App movement axes (left/right X, up/down Y) |
| Space | Jump counter |
| Enter | Primary action counter |
| Gamepad | Left stick movement if keyboard axis is zero; right stick look, when device is available |
| Window close | Exit host |
| Terminal stdin / stdout | Guest CONSOLE commands and output; Enter submits |

Arrows here are hardware-button counters and movement axes, not Cardputer
launcher focus navigation. Enter does not universally open a selected tile.
WASD, IJKL, F/E, R and numeric slots are not mapped by this adapter.

### Alarm (RAITH desktop candidate)

Tap the bottom tabs for Alarm, Clock, Stopwatch or Timer. Tap an alarm row to
edit its hour, minute and weekday repeat mask; tap its switch to enable or
disable it. Changes take effect immediately; the visual switch uses the
shared smooth 180 ms transition when system animations are enabled. Add alarm opens the editor; Save commits the changes, Cancel
leaves them unchanged, Delete removes an existing alarm. Up to eight alarms
are supported, with four rows per page. Stopwatch and Timer use Start/Pause
and Reset; timer duration can be adjusted before starting. Dismiss or Snooze
5 min appear while an alarm rings. Alarm uses the host local civil time on Ubuntu/Windows (UTC on the null
target); the system title bar retains the RAITH UTC clock. On a DST jump, a
skipped minute is not replayed and a repeated minute rings at most once. Alarm scheduling runs
while PocketOS is running, including when another app is active. It cannot wake
an asleep or powered-off host and obeys the system mute/volume settings. The
first release is a candidate, not an independently verified wake-up device.

### Desktop system keys

| Key | Action |
| --- | --- |
| F1 | HOME then reset request; host reboots guest |
| F2 | HOME |
| F3 | Toggle PULSE |
| F4 | Toggle light/dark theme |
| F5 | CONSOLE; toggle back to prior app through normal lifecycle |
| F6 | Toggle FPS / process CPU / resident memory overlay |
| F7 | Save actual presented RGB565 display as lossless 1280x720 PNG |
| F8 | Lock auto-orientation and rotate logical orientation +90 degrees |
| F9 | Toggle host audio mute; retain requested volume |
| F10 | RAITH host window fullscreen toggle; consumed by host |

F1–F9 are routed by PocketOS; F10 by RAITH. F11 is not the documented
fullscreen key. F7 creates numbered files in screenshots/ under the current
working directory. Linux compresses with zlib; Windows uses lossless stored
blocks. The Windows native PlatformIO run target starts in
.pio/build/raith_windows/; the Linux shell launcher starts in
src/platform/raith_linux/build/. Windows process memory is the working set;
Linux reports RSS. CPU can exceed 100% for multi-threaded work.
Do not assume SDL dummy tests certify physical window, input or audio behavior.

## 3. TAB5 / TAB5 SD

Targets: tab5 and tab5_sd. 1280x720 landscape default, touch coordinates
adjusted to logical rotation. Common SILK touch gestures above; first pressed
touch contact only. No desktop function keys, keyboard navigation or physical
app-button mapping in this adapter. USB CONSOLE: 115200 baud, printable ASCII,
LF submits, CR ignored, Backspace/DEL deletes. Example:

    app list
    app launch HELLO
    app launch LAUNCHER

SD adds read-only resource access, not different controls. Physical SD
acceptance remains separate. See src/platform/tab5/README.md.

## 4. Cardputer ADV

Target: cardputer_adv (ADV TCA8418 keyboard, not original Cardputer).
No touchscreen or desktop function-key mapping. Keyboard navigation is
implemented by raw key IDs; physical labels/behavior must be verified
on the ADV, especially directional keys.

| Physical control / raw press ID | HOME behavior |
| --- | --- |
| Direction left / 54 | Focus previous tile |
| Direction right / 64 | Focus next tile |
| Direction up / 57 | Focus one row up |
| Direction down / 58 | Focus one row down |
| Tab / 2 | Next page |
| Fn (3) or Aa (7) held + Tab (2) | Previous page |
| Enter (67) or Space (68) | Activate focused tile |
| Escape (1) or Backspace (65) | Return HOME from an app; dismiss PULSE on HOME if open |

Focus and pages wrap. Direction events and activation in apps are
app-specific, not guaranteed game actions. On HOME Escape is not a host
shutdown on Cardputer: the embedded shell ignores the exit return value.
USB CONSOLE fallback at 115200 baud: same printable ASCII/LF/Backspace
handling as TAB5, e.g. app launch SPECTACLE or app launch LAUNCHER.
No generic keyboard text-entry, PULSE hotkey or unsupported keys are promised.

## 5. Interactive WebAssembly — browser / iPad

Target: atum_interactive. The [public browser runner](https://vincentteuben.github.io/PocketOS/) starts automatically without audio; Start PocketOS retries and Enable sound requests audio. Additional controls are in the diagnostics disclosure. The developer candidate retains manual IGNITE. Browser host buttons IGNITE, PAUSE/RESUME,
REBOOT, ENABLE KEYBOARD and ENABLE SOUND; separate audio diagnostics.
Pointer/touch on guest canvas uses common SILK gestures. Keyboard when
enabled and not typing in a host input field:

| Control | Guest input |
| --- | --- |
| WASD or arrows | Movement |
| IJKL | Look axes |
| Space | Jump |
| F / E | Primary / secondary |
| R | App reset action |
| 1–6 | Select slot 0–5 |
| Guest console form + EXECUTE / Enter | Submit command |

Focus loss/pause clears held keys. Desktop F1–F10 and Escape host exit
are not implemented as equivalent browser actions. Browser iPad uses this
profile where supported; physical iPad touch, sound and keyboard acceptance
are separate from emulated WebKit. Native in-chat LLM execution is
host-dependent and not qualified as a separate PocketOS input adapter.
Do not claim access to a physical keyboard, speaker or touch event merely
because the WASM compiles.

## 6. Legacy Linux SDL2 / ATUM BURNER

Targets: linux_sdl and atum_burner (shared SDL2 adapter; app catalogues differ).
These are compatibility profiles, not RAITH desktop.

| Control | Meaning |
| --- | --- |
| Left mouse / touch | Common SILK touch |
| Left / right | Hardware button counters |
| WASD | Movement axes |
| IJKL | Look axes and simulated IMU |
| Right mouse drag | Relative look |
| Right click without drag | Secondary action |
| Space / F / E | Jump / primary / secondary |
| R / 1–6 | Reset action / slot selection |
| Esc / Q in device window | Quit host |
| Separate CONSOLE window | Text, Enter submit, Backspace, history arrows, Escape clear |

Text focus takes precedence. F1–F10 RAITH host bindings do not apply.

## 7. Automated and limited profiles

| Target | Controls |
| --- | --- |
| raith_null | Test-injected touch, keyboard, gamepad and console; no interactive window |
| atum_spark / atum_flame | Automated boot and image verification; no interactive input |
| atum_web | FOUNTAIN-only demonstration, host IGNITE/PAUSE/RESUME/REBOOT; no guest input driver |

ATUM-Ports and RAITH-Ports standalone firmware are not PocketOS targets;
use their own qualification records. No current PocketOS control map is
promised for a board merely because it exists in either Ports repository.

## 8. Maintenance and acceptance

- Update this file in the same commit as any user-visible input mapping change.
- Keep hardware labels, raw events, system semantics, app actions and host
  actions separate. Record unsupported controls explicitly.
- Keep a single source of truth: target README files link here and only
  document target-specific setup/acceptance, not competing mappings.
- Exercise relevant mappings in foundation, native hosted, browser or port
  tests; record actual physical observations separately. A build alone is
  not control acceptance. Do not mark a red or pending candidate verified.

Implementation references: src/core/shell.cpp, src/core/pocket_os.cpp,
src/apps/launcher/launcher.cpp, src/platform/raith_null/main.cpp,
src/platform/cardputer_adv/platform.cpp, src/platform/tab5/platform.cpp,
src/platform/linux_sdl/platform_sdl.cpp and
src/platform/atum/interactive/pocketos.html. RAITH owns the SDL3 host
window and F10 handling in include/raith_linux.h at the pinned revision.

### TODO

When enabled, TODO occupies the first launcher tile. In Inbox, tap **+ New task**.
Tap Shift for uppercase, 123 or ABC to switch layouts, DEL to erase, Space to
insert a space, Cancel to discard or Done to submit. Tap an inbox row to
process it. Delegation uses the same keyboard and 1, 3, 7 or 14 day presets.
Tap a finished task to choose **Delete** or **Re-open**. Re-open returns it to Inbox.
