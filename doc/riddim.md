# RIDDIM — PocketOS Music Sequencer

Approved project name: RIDDIM (2026-12-14). SID: audio engine; Eline: interaction design; Lotti: design guardrails and review; Uncle Bob: TDD and architecture. A playable groovebox, not an audio diagnostic.

## Product scope
8 tracks, 16 steps per pattern, 16 patterns, 60–200 BPM, swing, synthesized percussion/bass/lead, volume/mute/solo, live pattern switching, persistent songs. Views: PATTERN, SYNTH, MIXER, SONG, LIVE. Touch, mouse and keyboard; compact Cardputer layout. Dark PocketOS palette with red percussion, gold bass, green melodies and cyan chiptune accents; preserve the crown and shell identity. Original demo compositions: BABYLON (90 BPM), SILICON REBELLION (128), UNDERGROUND (138), WORLD DOMINATION (150).

## Current main audit
`src/apps/audio/audio.cpp` is an audio diagnostic/control screen; `src/services/audio.cpp` dispatches a single tone command through `platform.audio_tone`; `src/drivers/audio.cpp` exposes readiness and levels. These paths alone do not establish PCM streaming or polyphonic sample-accurate playback. Vincent confirmed that the original sequencer no longer exists; build RIDDIM anew. Investigate existing instrument playback. `src/pocketos/platform.h` already exposes nonblocking `audio_play_pcm_s16`; `tests/hosted_pcm.cpp` covers SDL PCM conversion and playback, but continuous streaming is not yet qualified. Preserve existing AUDIO app and behavior.

## Milestones
1. First Beat: investigate existing instrument playback, verify continuous PCM capability and build a 16-step audible Windows loop. If necessary propose a portable PCM contract extension; do not pretend tone commands are polyphonic PCM.
2. Eight-track interactive pattern editor and headless scheduler tests.
3. Synth and mixer, sample-clock timing independent of GUI; no target APIs in application code.
4. Responsive PocketGUI integration, RASTA pixels and KEHMRA only where useful; protect existing shell gestures.
5. Song editor and storage roundtrip.
6. TAB5, Cardputer and WASM qualification with measured resource budgets.
7. Live mode and original demo songs.

## Acceptance gates
Deterministic sample-clock scheduling, simultaneous voices, live edits, bar-boundary pattern switching, identical storage roundtrip, GUI stall isolation, 60-minute underrun-free playback on qualified targets, and target-specific human listening checks. Windows first; no hardware target is declared qualified without evidence. No claim of implementation or green CI from this document.

## First Beat preview implementation
Windows opt-in: RIDDIM launcher app, editable 8x16 grid, tempo adjustment and one-bar PCM audition. Two static mono buffers preserve the borrowed PCM lifetime on the current hosted adapter (replacement occurs on the Core thread). The existing platform hook is one-shot playback, not live streaming; edits apply on the next preview. Synth is deterministic fixed-point PCM with eight synthesized voices and level/mute/solo model. No claim of live looping, stop, independent audio thread, song persistence, other targets or human listening acceptance. Headless CI covers scheduler and synth. Windows build/listening still requires qualification.

## Mixer preview
PATTERN/MIXER view toggle; per-track 0–100% gain, mute and solo controls. Edits take effect on the next one-bar audition (not during the already queued clip). Hosted smoke exercises the actual mixer event callbacks and verifies all-muted PCM is silent. The existing clip transport remains unchanged.

## Repeating clip transport
Windows LOOP/STOP repeats the current rendered bar at the hosted source cursor, with no GUI-triggered retrigger. PREVIEW switches back to one-shot playback. Leaving RIDDIM stops the loop source; already queued device frames may drain. Edits take effect on the next start or preview. The hosted pump still runs on the Core thread: no independent audio callback, no guarantee against GUI stalls or underruns, no live boundary-synchronized edits. Optional appended platform hook leaves unsupported targets unchanged. Smoke tests cover source wrap, stop and exit.

## Pattern bank and storage
16 independently editable patterns, P01 initially populated and P02–P16 empty. Use previous/next, SAVE and LOAD. Explicit saves use a versioned 458-byte little-endian format with checksum and bounds validation; failed loads preserve current edits. Loading is explicit (no autosave, no automatic overwrite). Windows smoke checks the actual app storage path and rendered PCM roundtrip; headless tests check the codec. Switching a pattern does not change an already running loop until restarted. Song arrangement and live boundary switching remain open.

## Live queued edits
During LOOP, pattern selection, pads, gain/mute/solo, tempo and successful bank loads render a replacement bar into scratch storage. The optional hosted queue hook copies it into one of two bounded adapter-owned buffers; the latest successful request replaces earlier pending edits. The audio source switches only at a bar boundary, retaining the fractional source cursor for the same sample rate and channel count. STOP and one-shot playback cancel pending edits. This is source-boundary switching, not proof of glitch-free device playback: the Core-thread pump still needs underrun and GUI-stall qualification. Each edit renders a bar synchronously; CPU cost and drag behavior need profiling. Hosted smoke verifies pending pointer stability, boundary activation and cancellation.

## Instrument editor
SYNTH view adds per-track pitch (50–200%), decay (25–200%) and waveform (AUTO/triangle/square/saw/noise). Taps cycle values in bounded increments; AUTO preserves the original instrument sound. Edits use the existing next-bar queue. Bank format v2 is 842 bytes, reads v1 (458 bytes) with default instrument settings, and writes v2 only. Headless regression covers changed PCM and legacy migration; Windows smoke checks a synth control changes preview samples. No claim of full ADSR, filter, keyboard note entry or physical listening acceptance.

## Song arranger
SONG view: arrange 1–16 bars referencing P01–P16, tap a slot to cycle its pattern. PLAY SONG renders a bounded mono snapshot and loops the complete arrangement; STOP releases its source. Pattern and arrangement edits during song playback affect the next start, not the snapshot. Explicit separate SAVE SONG / LOAD SONG use a checked 26-byte record; save the bank separately. Maximum song PCM storage is 2,048,000 bytes on the Windows-only app. Rendering is synchronous, each bar has its own tempo and rounded length. No independent realtime callback, seamless cross-bar envelope, live song replacement or physical audio acceptance claimed.

## Local acceptance and bounds recovery
Run `sh tests/riddim.sh` with g++ (or CXX) and UBSan, no platform SDK. On 2026-12-14 all four original headless tests from a6765ab passed locally using files verified against GitHub blob hashes; the updated synth header and new limits test also passed locally, together with the original four tests. Limits coverage includes all byte-valued pitch/decay inputs, 16 bars at 60 BPM (1,024,000 samples), an undersized buffer, an untouched end guard and invalid tempo. UI pitch/decay stepping now clamps to 200 before wrapping to its minimum. GitHub Actions for a6765ab reported nine failures in 3–4 seconds with absent steps/logs; infrastructure failure is suspected but not proven. No hosted GUI or device acceptance inferred from the headless results.

## Windows first physical feedback (2026-12-14)
Vincent reported audible RIDDIM output on a physical Windows PC and supplied a photo showing the launched pattern editor. The original standard PocketGUI buttons clipped their normal-size labels (PRE…, LO…, SYN…, SON…, MIX…). First app-local UX repair: compact Small text, dark workstation surface beneath the Silk title bar, stronger track contrast, clearer four-step group separation and selected button states. No global theme or audio changes; existing touch coordinates are preserved. Windows acceptance now captures pattern and mixer PPM screenshots for the build artifact. The new appearance still requires visual confirmation on the physical PC; no screenshot or test pass claimed from code alone.

## Fullscreen workstation
RIDDIM now opts into PocketOS' existing fullscreen app flag. Silk titlebar is hidden only in RIDDIM, with a compact local RIDDIM heading and HOME button. Controls and touch hit areas move up 48 pixels, expanding the eight-track grid by six pixels per row at 800×480; SONG also gains vertical space. HOME uses normal launcher navigation and the app exit hook stops loop playback. Existing configurable Silk swipe gestures remain untouched. This does not maximize the host RAITH window or change the global theme. Hosted smoke checks the fullscreen flag, upper-left background, shifted input and HOME/loop cleanup; CI and visual acceptance remain separate.

## SYNTH V1 (Team Dushi, 2026-12-18)
Requested by Vincent from the SYNTH V1 sketch and the `Instrument` contract (noteOn/noteOff/allNotesOff). `src/apps/riddim/instrument.h` holds that contract; `src/apps/riddim/synth_v1.h` implements it as a four-voice subtractive synth at 16 kHz mono: oscillator (SINE, TRI, band-limited SAW and SQUARE, NOISE) → resonant 12 dB low-pass (zero-delay state-variable filter, cutoff 40 Hz–7 kHz, Q up to 10) → ADSR amplifier (2 ms–2 s segments, sustain level), with velocity, same-note retrigger, voice stealing and smooth saturation. No heap, platform or GUI clock; deterministic for a given event order.

The SYNTH V1 tab (row two, right of KEYS at 800×480; also shown from 480 px wide) opens an app-local editor following the sketch: five drawn oscillator choices, CUTOFF/RESONANCE dials with the low-pass response curve, ADSR shape with four dials. Tap a dial to step 10 %, drag vertically for fine control. AUDITION renders a short four-note figure plus release into one of two 2-second buffers and plays it one-shot; it refuses while a loop is playing. Parameters live in memory only: bank and song formats, pattern playback and the KEYS audition are unchanged. Connecting the instrument to sequencer channels is a separate, explicitly scoped step.

Evidence: `tests/riddim_synth_v1.cpp` (run by `sh tests/riddim.sh`) covers silence, determinism, release to exact silence, allNotesOff/reset, polyphony bound and stealing, velocity, all oscillators, cutoff and resonance effect, clamping, attack and sustain behaviour and output bounds. A local RAITH NULL smoke (not committed) opened the tab at 800×480, captured the screen, auditioned 32,000 frames at 16 kHz and verified a different PCM after switching oscillator. No compact-layout capture, physical listening or device acceptance claimed.
