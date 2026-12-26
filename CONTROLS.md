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

On release, movement below 35 logical pixels on both axes is a tap;
otherwise the dominant axis determines the swipe direction (ties are vertical).
For the default vertical system actions, SILK uses the **initial touch** in
logical display coordinates (including rotated displays). The bottom 10% of
rows is reserved for an upward HOME swipe; the top 10% for a downward PULSE
swipe, rounding up to a complete pixel row. Vertical swipes starting outside
their respective edge bands go to the active app for scrolling; a swipe may
end anywhere. Taps, horizontal swipes, and explicit key/host actions are
unchanged. Apps may receive drag events before release.
All valid `PocketOSEvent` values enter `Silk::dispatch()`, including Escape
from keyboard queues and desktop host adapters. Escape is handled before PULSE
and app callbacks. An exit-host result is a request to the desktop adapter,
not a shutdown on embedded devices. Raw physical counters and explicit host
commands are not `PocketOSEvent` values; their existing mappings are unchanged.
The recognizer and route policy have hardware-independent unit and stress tests;
see [Silk gestures](doc/silk-gestures.md). These tests preserve the mappings below.

| Input | HOME (LAUNCHER) | Active app | PULSE open |
| --- | --- | --- | --- |
| Tap | Open tile; footer selects page | App-specific | Activate control |
| Swipe up from bottom 10% | HOME | HOME | Dismiss PULSE |
| Swipe down from top 10% | Open PULSE | Open PULSE | Overlay-specific |
| Other vertical swipes | Page navigation | Forward to app (scroll) | Swipe up dismisses PULSE |
| Swipe left | Next launcher page, wrapping | Forward to app | Next overlay page* |
| Swipe right | Previous launcher page, wrapping | Forward to app | Previous overlay page* |

*PULSE controls take precedence; horizontal drags starting on its sliders
do not change page. Page navigation requires multiple pages.

The launcher slides its entire app grid and page indicators horizontally in
the swipe direction (240 ms eased transition); the SILK title bar stays fixed.
Page keys and footer selection use the same transition. Disabling animations
makes paging instant. Tiles cannot be activated during the slide, including
a touch that starts while moving and ends after the slide. Rapid navigation
starts a new slide from the previous logical destination; it never queues
stale pages.

PULSE slides down over the live app and retracts up (240 ms eased motion).
A reversal resumes from the visible position, without queuing a transition.
PULSE's horizontal pages now use the same 240 ms slide as HOME pages.
Returning from an app to HOME slides the actual last presented RGB565 frame
upward (240 ms), holds an empty launcher for 40 ms, then flies the launcher
icons into their final positions (280 ms), from double size and fully
transparent to normal size and fully opaque. The title bar returns when
the launcher appears; a short descending HOME sound accompanies the exit.
Launching an app from HOME reverses that choreography: launcher icons fly
out from normal size/opaque to double size/transparent (280 ms), the empty
launcher holds (40 ms), then the actual new app frame slides down into view
(240 ms). An ascending confirmation chime accompanies app launch. Direct
app-to-app switches retain the short icon-and-name panel (240 ms).
F4 or a theme-mode control reveals the new theme with a 220 ms horizontal
wipe. A new pointer press or navigation key settles an app-to-app/theme
reveal immediately; the structural HOME/launcher departure gates input. Toasts enter
upwards (up to 180 ms) and retain their existing expiration fade.
No additional framebuffers are allocated for any of these effects.

Taps and activation of moving HOME, app launch and PULSE controls are suppressed, including
touches begun while moving; a swipe or F3 can still reverse PULSE. Horizontal
PULSE navigation can retarget the logical destination; sliders accept input
when settled. App buttons light up under a finger or pointer for as long as
lifting it would tap them; moving 35 pixels away releases them without a tap.
Explicit keyboard mappings are unchanged; opening/reopening PULSE by swipe requires the top edge.

`core animations off` (or CORE's PULSE animation toggle) immediately finishes
active and delayed Core animation slots and SILK transitions, skips boot motion
when disabled during boot, makes toggles and toast presentation instantaneous,
removes list inertia/rubber-band and keeps direct pointer scrolling.
FENIX, FOUNTAIN and SPECTACLE pause their automatic demonstration motion;
tapping or dragging still works where supported. The animation test app
snaps to its endpoint. Game physics, clocks, alarms, audio playback,
sequencing, live sensors and functional feedback remain active.
`core animations on` enables future transitions without replaying canceled ones.
The flag is runtime state; it is not a new persistent boot preference.


RIDDIM exception: both vertical swipes go to the workstation (including
its legacy and V2 editors), irrespective of the configured SILK action.
Use **HOME** directly from the sequencer; Escape remains an explicit system exit.
Other apps, HOME and PULSE keep the normal mappings.

System: horizontal swipes, Left/Right and page keys cycle the capability-filtered
fullscreen diagnostic views. The footer has previous, page-specific action and
next controls. Enter activates the displayed action (when enabled); a normal
page change stays inside SYSTEM. The advanced Hardware workstation, benchmark
and Theme editor retain their respective application routes; the Accelerometer
page opens the existing Level tool when available. On Video, the footer
Profiler action (or Enter) cycles overview, frame, loop, renderer, present and
workload, present cadence and rates breakdowns, then the continuous Benchmark, and returns to
overview. In the profiler, tap the source button or press Up/Down to select
Live, Last app or Launcher samples. Benchmark starts in Live and running;
the first two top buttons (or Up and Down) toggle motion/pause and full/sparse
patterns. The third button toggles serial diagnostics ON/OFF without requiring
a serial console command. On native TAB5 diagnostics boot OFF; enabling logs
does not reset the benchmark cadence. On TAB5 serial records are sent only
within existing scheduled idle time; overloaded frames defer output rather
than waiting for USB. Left/Right and
the outer footer buttons still change System pages. SILK's configurable
horizontal actions still take precedence, as do the common HOME/PULSE gestures.
Old diagnostic IDs remain individually callable by console, but the launcher
groups CORE, RAM, STORAGE, POWER, REGISTRY, LOG, PERF, VIDEO, INPUT, AUDIO,
GYROACCEL, ORIENTATION, LEVEL, AIR, APPMGR, HARDWARE and THEME under System where
SYSTEM is enabled. TODO stays the first tile. A page absent because its
capability is not supported has no navigation slot.
Audio volume can be tapped or dragged, or adjusted in 5% steps with Up/Down;
the page action plays a test tone.
Core Details switches between the approved meter and OS metadata. Orientation's
action toggles lock/auto; Network starts a Wi-Fi scan on native scan-capable
targets only (browser shows its online hint). Log and Applications use vertical
swipes within the list, More, or Up/Down to scroll their entries. Registry uses
vertical swipes or Up/Down, and Settings / All keys filters editable controls.
Tap an RW row to edit it; on keyboard Enter opens Settings and then the first
visible control. In the editor, +/- or arrows adjust a draft, Apply/Enter
commits, Cancel discards. HOME discards any draft without saving. The standalone
REGISTRY ID also offers Settings / All keys through PULSE, and Enter or a tap
on a writable row opens the same editor. A successful
page change plays a short direction-specific tone on audio-output targets
(subject to mute); no telemetry refresh plays a sound.

Default SILK runtime registry values:

    service set SILK swipe_up 1
    service set SILK swipe_down 2
    service set SILK swipe_left 0
    service set SILK swipe_right 0

0 forwards to app; 1 HOME; 2 opens PULSE. Former actions 3 and 4
(previous/next app) are retired and forward to the app, as do unknown
values. HOME horizontal page navigation and PULSE handling take precedence
over these mappings. Configured vertical system actions also require their
respective start edge. Defaults are recreated on initialization; no persistent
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
shared PocketGUIToggle smooth 180 ms transition when system animations are enabled. Add alarm opens the editor; Save commits the changes, Cancel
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

## 3. TAB5

Native target: `tab5` (PlatformIO / ESP-IDF), 720×1280 portrait-native panel,
1280×720 in landscape. The platform adapter swaps the panel rotation for
logical landscape 90° and 270°; portrait 0° and 180° are unchanged. Display
and touch share the same transform (including partial damage and PPA).
Uses current SILK and the shared touch launcher; consult the native
[setup and acceptance notes](src/platform/tab5_native/README.md).

USB CONSOLE: 115200 baud. Common SILK touch gestures above.
Runtime telemetry boots off; `log serial on` enables Core and native TAB5
performance diagnostics, `log serial off` silences them again. The on-screen
profiler and console commands remain available in either mode. Boot and
fault status still appear; runtime serial transport is bounded/best-effort.
The native adapter keeps polling at the original rate until a real touch IRQ
is observed; during idle it then uses the IRQ plus a 120 ms recovery heartbeat.
An asserted interrupt, active touch (including release), or failed read keeps
the original per-loop polling cadence. The ST7123 may use a verified 400 kHz
per-device touch IO, reverting to the BSP IO on failure. Gesture mappings are unchanged.
The native Hardware and Storage apps expose SD capability; actual mount and
physical SD acceptance remain separate. Historical Arduino acceptance is in
[src/platform/tab5/README.md](src/platform/tab5/README.md), not a supported target.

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

HOME selects the complete icon-and-label tile, including the first tile on
arrival. Four square icons per page with captions below: four across in
landscape, two by two in portrait. The same app remains focused when the screen rotates.
Automatic orientation uses the BMI270; use USB CONSOLE `orientation get`
and `orientation lock on/off` for diagnosis or to hold the current angle.
Physical direction keys retain their original logical actions.
Focus and pages wrap. Direction events and activation in apps are
app-specific, not guaranteed game actions. On HOME Escape is not a host
shutdown on Cardputer: the embedded shell ignores the exit return value.
USB CONSOLE fallback at 115200 baud: same printable ASCII/LF/Backspace
handling as TAB5, e.g. app launch SPECTACLE or app launch LAUNCHER.
No generic keyboard text-entry, PULSE hotkey or unsupported keys are promised.

## 5. Interactive WebAssembly — browser / iPad

Target: atum_interactive. The [public browser runner](https://vincentteuben.github.io/PocketOS/) starts automatically; the first real touch, mouse click or keypress activates Web Audio within the browser gesture policy. Start PocketOS retries boot. RETRY AUDIO remains in diagnostics for backend recovery; sensors, microphone and HTTP are not enabled automatically. The developer candidate retains manual IGNITE. Browser host buttons IGNITE, PAUSE/RESUME,
REBOOT and ENABLE KEYBOARD; separate audio diagnostics.
The optional [native HiDPI page](https://vincentteuben.github.io/PocketOS/hidpi.html)
uses a separate 1600×960 guest framebuffer and matching RAITH kernel; it retains
the same input actions and maps CSS pointer coordinates to actual guest pixels.
The default runner remains 800×480. HiDPI uses four times the pixels per frame,
and is a browser candidate, not an embedded resolution or physical iPad claim.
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

Focus loss/pause clears held keys and pending touch input. A browser pointer
cancellation only clears the active pointer; a late capture-loss or cancel
notification must not erase the release already queued for the guest. Desktop F1–F10 and Escape host exit
are not implemented as equivalent browser actions. Browser iPad uses this
profile where supported; physical iPad touch, sound and keyboard acceptance
are separate from emulated WebKit. Native in-chat LLM execution is
host-dependent and not qualified as a separate PocketOS input adapter.
Do not claim access to a physical keyboard, speaker or touch event merely
because the WASM compiles.

### Store Preview Lab (separate RAITH ABI 1 draft host)

The public Create handoff is not the SILK launcher. Review app.js, select
Run preview to start the isolated worker, and Stop to discard it. Tap/drag
the 800 × 480 canvas or focus it and use arrows, Space or Enter; meaning
is app-specific. No OS hotkeys, audio or native installation. Browser
fixture tests and physical iPad acceptance are separate.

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

## 7. Native Linux console (linux_console)

Start `sh build.sh linux-console` or `pio run -e linux_console -t pocketos_run`.
There is no physical or virtual display, SILK navigation, graphical launcher
or F-key mapping. The normal terminal line discipline handles echo and
Backspace; Enter submits one command. Up/Down command history and tab
completion are not provided. Ctrl-D (EOF), `exit` or `quit` ends the process;
Ctrl-C and SIGTERM interrupt it. `reset` reboots the guest Core and clears
volatile guest data and grants. Piped stdin uses the same command path; a
malformed command makes the batch exit nonzero, while a recoverable VM
Contract ABI error is a normal result and must be inspected by the caller.

Use `help` or `help vm` for the target extension. `registry list [prefix]`
shows the four live Registry layers, `registry get <path>` reads a value and
`service set <id> <key> <value>` uses the Core's schema-checked write. The
`vm load/start/tick/event/stop/status/mem` commands manage a PVM1 lifecycle;
`vm event <type> <x> <y> [dx dy duration_ms]` injects one event (0 = Tap);
the three-argument form keeps delta and duration zero.
`vm status` reports state, PC, opcode, instruction count and available elapsed time;
`vm allow/grant/revoke/call` control and inspect its explicit policy.
`vm input <hex>` and `vm output` address the dedicated guest Console;
the VM never receives operator stdin. See the [target guide](src/platform/linux_console/README.md).

## 7a. Automated and limited profiles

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

Implementation references: src/silk/silk.cpp, src/core/pocket_os.cpp,
src/apps/launcher/launcher.cpp, src/platform/raith_null/main.cpp,
src/platform/cardputer_adv/platform.cpp, src/platform/tab5/platform.cpp,
src/platform/linux_sdl/platform_sdl.cpp and
src/platform/atum/interactive/pocketos.html. RAITH owns the SDL3 host
window and F10 handling in include/raith_linux.h at the pinned revision.

### TODO

When enabled, TODO occupies the first launcher tile. In Inbox, tap **+ New task**.
The shared Silk text edit session opens on capture or delegation. Without a
reported hardware text keyboard, PocketGUI renders Vincent's scaled QWERTY
layout in the current light/dark theme. Tap Shift, 123/ABC, the smiley
(symbol page; not an emoji font), the top-right backspace, Space, the L-shaped
Enter, or Cancel in the suggestion band. A pressed letter has a blue preview.
Suggestions are reserved, not predictive. Hardware text mode renders only the
field/cursor; printable ASCII, left/right, Backspace, Enter and Escape edit,
submit or cancel. HOME, app changes and PULSE discard the active draft; text
input is isolated from CONSOLE and game navigation. Tap an inbox row to
process it. Delegation uses the same editor and 1, 3, 7 or 14 day presets.

RAITH SDL3 reports keyboard presence; its HID fallback and native Tab5 boot
USB keyboard use US-layout ASCII. Android reports non-virtual alphabetic
devices. Legacy SDL2 desktop assumes a keyboard. Web starts with the software
keyboard until a keyboard event is observed; browser APIs cannot reliably
report physical attachment/detachment, and blur/visibility loss resets the
hint. Cardputer ADV navigation-only input is unchanged, and BLE keyboard
text input is not implemented. Physical acceptance remains pending.
Tap a finished task to choose **Delete** or **Re-open**. Re-open returns it to Inbox.


### RIDDIM compact synth editor (legacy layout)

On supported compact touch/pointer layouts, tap SYNTH in the RIDDIM top row
(minimum width 340; the editor also requires sufficient height). Tap PATTERN
to return. Tap an oscillator to select it. Tap a rotary knob to advance
10% of its normalized travel (wrap at maximum), or drag horizontally for
fine control (100 logical pixels for the full travel). The displayed
cutoff, resonance and ADSR use musical units; knob travel need not be linear.
Tap AUDITION to submit a short PCM phrase using the current draft; active
loop/song playback must be stopped first. Draft changes are not persisted
or assigned to sequencer channels yet. RIDDIM reserves vertical swipes for its controls.
Compact/physical input and audible acceptance remain pending.

### Reusable PocketGUI components (candidate)

These are widget-level controls available to applications; they do not
register global bindings or change SILK defaults. The application owns focus,
routes keyboard events to one focused widget, and cancels held input before
exit, focus loss or opening overlays.

- **Knob:** tap advances (wrap at maximum) and horizontal drag adjusts.
  Configured step sizes are in domain units; continuous controls use 10%
  normalized travel per tap. With explicitly assigned widget focus,
  Left/Down decreases, Right/Up increases, Activate resets the default
  and Escape clears focus. Arrows clamp; disabled controls ignore input.
  No new RIDDIM or global keyboard binding is installed.
- **WaveformView:** tap or drag the nearest trim marker horizontally, exact
  source-frame changes with start < end. With focus, KeyActivate selects
  the other marker, KeyLeft/Right moves it one source frame, KeyEscape
  clears focus. The caller supplies zoom/scroll window and playhead.
- **PianoKeyboard:** pointer down presses a key; drag changes the note;
  release/cancel releases it. Physical navigation uses focused KeyLeft/Right
  and KeyActivate (one press/release pair). The caller handles timed
  audition for instantaneous events and supplies physical note mappings.
  Current SILK is one pointer stream; explicit distinct tokens permit up
  to eight externally mapped simultaneous notes, not eight physical touches.
- **LevelMeter:** display only; caller supplies measurements, timestamps,
  no-data state and optional peak-reset controls.
- **DataGrid:** tap selects; tap the focused selected cell again requests
  editing if writable. Focused arrow keys navigate; KeyNext/PreviousPage
  move by a visible page, KeyActivate requests editing, KeyEscape clears
  focus. Drag scrolls by full rows/columns when delivered to the widget.
  A scroll gesture cannot activate editing. App-provided scroll controls
  can set the viewport directly. Read-only cells can be selected but not
  activated; disabled grids do not handle input.

- **TextView:** read-only wrapped text with a caller-owned source; focused
  Up/Down moves by a line and Previous/NextPage moves by a screen. Drag
  scrolling is available where the app receives the pointer events. The
  app must provide visible page controls for keyboard or non-touch operation.

Interior vertical swipes are forwarded to apps for list, grid or text scrolling.
Only the bottom/top starting edge bands reserve vertical HOME/PULSE actions.
RIDDIM is exempt. The components do not promise new device mappings or
independently qualified touch/physical input.

### Store and Chronicles (candidate)

Tap **Open** on an accepted community entry to inspect format and launch
availability. Native execution of `raith-web-v1` is not supported by the
existing native package runner; the Store must not run a web package as a
`.pos` script. **Create an app** is disabled. Tap **The PocketOS Chronicles**
to read the accepted chapter in the native TextView. Use **Previous**, **Next**
and **Back** or horizontal swipes within the reader. When routed to the app,
KeyActivate opens app details and KeyDown opens Chronicles from the catalogue;
within the reader Up/Down scroll a line, Left/Right and Previous/NextPage page,
and KeyEscape returns to the catalogue. SILK HOME/PULSE gestures keep their
usual meaning, and platform-specific key delivery is unchanged. The explicitly selected legacy
package diagnostics still require the local, configured HTTP backend and
can fetch/run the original hello.pos fixture; no download or installation
happens on opening Store or Chronicles.

## RIDDIM V2 workspace (default)

RIDDIM opens directly into the V2 workspace on framebuffers at least 800×480.
Smaller framebuffers retain the compact legacy layout; there is no version switch.
The V2 session is retained in RAM; opening it does not migrate or overwrite V1 banks.

- Sequencer: tap a blue/gray pad to toggle its note in the selected pattern;
  tap a channel name to select it without changing notes. The selected pad can
  be edited precisely with **KEYBOARD ENTRY**. For patterns longer than 16 steps,
  use the arrows above the channel names to page through steps. Pads may be
  changed during continuous streaming and are published at a safe pattern
  boundary; stop first on clip-only targets. **NEW** creates an empty 16-step pattern;
  previous/next select a pattern. **EDIT** edits the selected channel's
  existing instrument; source buttons add channels only after Apply/Select.
- Keyboard: tap/touch a note or use the focused keyboard navigation to enter
  a sixteenth note, then advance one row. Octave +/- changes the note range;
  Rest/Next advances without changing a cell; Clear Cell removes its event.
- Synth: choose oscillator; drag the round cutoff, resonance and ADSR knobs.
  Audition Loop previews middle C. Oscillator and all six synth knobs stay
  editable during audition; the newest PCM edit queues at the next one-second
  loop boundary on compatible providers (otherwise immediate safe replacement
  where supported). Apply stops audition and assigns the draft to the song;
  Pads stops audition and discards an unapplied draft.
- Bank: choose a local synth preset or browse the 128-program mapped synth
  bank. During Audition Loop, tap another instrument to immediately replace
  the repeating preview without pressing Stop (already queued device audio
  may drain; providers that reject direct replacement use the next loop).
  Page and bank controls stay available during audition. Select/Pads stop
  the audition. No General MIDI hardware/soundfont is claimed.
- Sampler: built-in kick or Load WAV from `apps/riddim-sample.wav` (PCM16
  mono/stereo, at most 32768 interleaved samples, bounded file size); drag
  waveform markers, select one-shot/loop, adjust pitch/gain/release, then Select.
  Gain is a non-destructive sample-patch control, with boost limited by the
  selected PCM peak. **NORMALIZE** sets that gain to approximately -1 dBFS
  peak over the marker interval (all channels); silence stays unchanged.
  The waveform displays gained PCM without altering the recorded samples.
  Gain, Normalize, trim markers, mode and the other knobs remain editable during Audition Loop
  with the same loop-boundary PCM update as Synth. Stop before changing the
  source sample; Record detaches audition before capture on capable targets.
  Select and Pads stop the audition before leaving the editor.
  REC N/A is disabled because PCM capture is not available in this adapter.
- Mixer: previous/next channel, gain/pan knobs, mute/solo and master gain;
  meter displays measured peak of the last successful render, not live audio.
- Song Arrangement: add the currently selected pattern, remove/move rows,
  adjust repeats. Play Loop previews an arrangement clip up to four seconds.
- Playback: Play Loop/Stop; stop before arrangement edits.
  Synth, Bank and Sampler audition support live draft edits and stop on Apply/Select/Pads. Audition
  Loop is a repeating one-second clip; no live recording. Project is a
  nonfunctional information screen. No V2 save/load/share yet.

Headless workspace integration is checked with real PocketGUI objects and a
fake drawing/PCM sink; physical target input, appearance and audio are not
qualified by that test.


## RIDDIM V2 continuous Player and local projects

These controls supersede the workspace's clip-only limitations on
RAITH NULL and the hosted Linux/Windows adapter using the native 44.1 kHz
PCM pull source. On other targets the existing bounded loop preview remains;
no continuous capture/streaming support is assumed.

- **Play** loops the selected pattern; on Arrangement it plays the complete
  ordered list once (including repeats and release tails), then stops.
  A moving step-column highlight follows the Player's sample-frame cursor.
  Stop cancels playback and cuts voices, detaches the source.
- **REC** arms/disarms sequencer note recording. Play a pattern/song, enter
  Keyboard Entry, then play notes. Completed notes are quantized and copied
  into the Song by the control thread. Queue overflow is visible. This is
  note recording, not microphone audio recording.
- PianoKeyboard also auditions the selected instrument on stream-capable
  targets; velocity +/- and length +/- affect step entry, OFF inserts an
  explicit Release cell, Rest advances and Clear deletes. During transport
  played notes are recorded only when REC is armed. Touch tap audition has a
  short minimum gate so down/up in one GUI tick is audible.
- Navigate to Mixer while playing: gain, pan, mute, solo and master controls
  apply via bounded commands, and its meter shows peaks of real rendered
  PCM blocks (not DAC measurements). Tempo edits apply at a pattern
  boundary. Other instrument/arrangement edits require Stop.
- **Project → Save Project / Open Project** uses one local versioned
  `apps/riddim-v2.project` slot with embedded imported PCM and checksum.
  Invalid or unavailable files leave the in-memory song unchanged. Do not
  confuse this with the V1 bank format, asset browser, export or share.

The Sampler's REC button is still unavailable without PCM input, the bank
is still the internal synth bank, and the draft audition still uses its
bounded clip loop. A physical listening/latency test is required per target.

## RIDDIM V2 expanded bank and microphone (provider milestone)

- Instrument Bank opens the GM-numbered **software** map (001–128 in
  16 families). Previous/next browse families; the bank button switches
  to the original eight internal patches. Audition and Select use the
  same synth runtime as the sequencer. GM-like labels are not a claim of
  authentic acoustic instruments or General MIDI hardware compatibility.
  Unavailable external banks disable Audition/Select until the user switches
  to a supported local bank.
- Sampler **Record** explicitly requests microphone capture. Android may
  require permission: grant it, then tap Record again. Stop Record commits
  captured mono PCM and displays the actual waveform for trim/pitch/gain/
  release and Select. Reaching 32,768 samples automatically stops.
  Back/leave discards an unfinished take; no automatic recording on launch.
  One user PCM asset per project (import OR take); an occupied slot refuses
  recording rather than silently replacing other channels' sample.
- Physical playback/capture tests remain required; unavailable backends
  do not offer recording. Android foreground loss detaches active capture
  and continuous playback; returning to RIDDIM reopens the workspace.

## RIDDIM V2 — interactive browser WASM

- From the original interactive PocketOS browser launcher, launch RIDDIM.
  The V2 workspace opens immediately; normal browser interaction activates audio.
  If the context remains blocked, use **Retry audio** in diagnostics. Play/Stop
  and instrument audition use the bounded Web Audio provider; no bypass of the
  browser gesture policy is attempted on public cold boot.
- Sampler **Record** is an explicit browser microphone request (secure
  origin, enabled sound, supported capture API). The diagnostics show
  permission pending, recording or error; Stop records only delivered
  samples. Late grants after Stop are released. No live monitoring.
- Pause, page hide, leaving RIDDIM and reboot detach active audio; an
  interrupted take is discarded. Normal interaction retries the audio context after a host interruption.
  The original guest controls, bank keys and note/project formats are unchanged.
## Waveshare ESP32-S3-Touch-AMOLED-1.8 V1

Target: `waveshare_amoled_18`. Native 368×448 portrait, matching touch and
scanout transforms in all four logical orientations. Common SILK touch
gestures above; single contact. Native USB CONSOLE at 115200, printable
ASCII/LF/Backspace as on TAB5. No physical button navigation or desktop
function keys. Geometry and touch decoding have host regression coverage;
actual gesture, panel and touch acceptance requires the physical V1 board.
See [target README](src/platform/waveshare_amoled_18/README.md).

### FENIX native graphics demo

On desktop/RAITH, interactive WASM, Android and native Tab5, FENIX starts
with Team Dushi's rotating island. Drag horizontally to turn it manually;
tap the scene or press the shared Activate key to advance to the original
rotating crown cube, then the native RASTA / KEHMRA 2D verification, then
the island again. Each fresh launch starts at the island.
Compact Cardputer ADV and Waveshare AMOLED profiles retain the cube/2D
cycle because the island needs more graphics RAM. Cardputer Enter/Space
activates; Escape/Backspace leaves. Standard SILK Home/Back controls and
vertical gestures retain their configured meanings on all targets.
Physical hardware qualification is separate.

### Text (post-RC1 development)

Text is a fullscreen plain-text writing app: no toolbar, title bar, status bar
or formatting. The page is pure white/black with the opposite ink; the caret
uses the current theme's AccentBright. Tap to move the caret; on touch-only
targets this also opens the native QWERTY keyboard, whose Cancel button hides
it without losing text. Enter inserts a newline; Backspace erases one
character; arrows move the caret (where supported by the target keyboard).
Interior vertical swipes scroll; SILK retains the standard edge HOME/PULSE
gestures. On RAITH desktop F2/F3/F4 remain available during document input.
Escape on a hardware keyboard returns HOME unless dismissing an edit.

PULSE starts on Text's file actions: SAVE / OPEN, with NEW / SAVEAS on the
next page. Close PULSE to enter a file name, then Enter to confirm or Cancel
to leave unchanged. The system PULSE pages remain available by paging.
Names consist of 1–31 ASCII letters, digits, hyphens or underscores; files
are stored as `apps/text-<name>.txt` through the storage service. Save As
refuses an existing file or uncertain read; New and Open refuse to discard
a dirty document. Leaving for HOME keeps the draft in RAM, not on disk.
Save deliberately; reboot/power loss can lose unsaved text. V1 supports
printable ASCII/LF up to 4096 bytes; oversized or unsupported input files
are not truncated. Cardputer ADV is not enabled for this candidate because
its current native profile lacks a writable storage service and full text
keyboard mapping.
