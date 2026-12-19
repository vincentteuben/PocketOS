# RIDDIM V2 — Step 1: contracts and architecture

Design approved by Vincent Teuben on 2026-12-18; this revision proposes the
technical realization. This is the contract/architecture milestone only.
It does not replace the existing playable RIDDIM app, implement PocketGUI
components, synth DSP, GM playback, recording, storage/export or claim target
acceptance. The original PocketOS crown asset remains canonical.

## Product scope and priorities

| Screen | V2 acceptance target |
| --- | --- |
| Main workspace / tracker | Functional: white/blue/gray theme; three separate red SYNTH, yellow INSTRUMENT, green SAMPLE buttons; channel instrument assignment, vertical tracker, BPM, play/stop, record, pattern selection, live playhead. |
| Synth | Functional: sine/triangle/saw/square/noise, low-pass cutoff/resonance, amplitude ADSR, audition, select/apply, live visual curves. |
| Instrument Bank | Functional: select named bank and instrument, 16 GM families / 128 melodic programs, audition and assign; discover backend availability honestly. |
| Sampler | Functional: load WAV, record where capture is supported, start/end trim, one-shot/loop, pitch/gain/release, audition, select/apply. |
| Keyboard Entry | Functional: dock under tracker, note entry, octave, velocity, length, release, delete, physical keys, live note recording. |
| Mixer | Functional: channel gain/pan/mute/solo/level, master gain/stereo meter, horizontally accessible strips, live adjustment. |
| Song Arrangement | Functional: Pattern Bank, Order List, repeat counts, reorder/duplicate/delete references, create patterns, play complete song. |
| Project & Share | **Visual shell only** for this milestone's eventual facelift acceptance (Vincent's explicit priority). New/Open/Save/Share, editable project/WAV/MIDI export are not required to work in V2 first delivery. Do not remove legacy storage behavior or present disabled actions as successful. |

The approved flow: create/select a sound, enter tracker notes, listen/edit,
mix, arrange patterns. The three source buttons open a new-instrument flow;
tapping a channel header opens its existing instrument editor; ADD CHANNEL
opens the same source picker. Proposed navigation: compact explicit Mixer and
Song controls on the workspace, preserving shell semantics; position and
keyboard shortcuts will be decided with UI integration and CONTROLS.md.
Back/cancel must not commit an unfinished instrument. Select/apply is atomic.
The reference renders in Vincent's design conversation define layout/color
direction; placeholder values, sketch crowns and displayed knobs are not
hardware evidence. Use the actual original crown SVG at implementation.

Generic PocketGUI work is separate: [Knob #24](https://github.com/vincentteuben/PocketOS/issues/24),
[WaveformView #25](https://github.com/vincentteuben/PocketOS/issues/25),
[PianoKeyboard #26](https://github.com/vincentteuben/PocketOS/issues/26),
[LevelMeter #27](https://github.com/vincentteuben/PocketOS/issues/27), and
[DataGrid #28](https://github.com/vincentteuben/PocketOS/issues/28).
[Instrument sources / GM #22](https://github.com/vincentteuben/PocketOS/issues/22).
UI components consume values/events, never own musical state or call DSP
or hardware drivers.

## Existing implementation audit (base 283d5f339a17c9f809f2cd55fef19cbf9dae1421)

- [sequencer.h](../src/apps/riddim/sequencer.h) uses an 8-track, 16-step bitmask
  and a sample-phase accumulator, fixed 60–200 BPM.
- [synth.h](../src/apps/riddim/synth.h) renders a 16 kHz mono bar, with eight
  percussion/synth voices and an extra fixed melody lane. [bank.h](../src/apps/riddim/bank.h)
  holds 16 patterns with per-pattern tempo, mixer and patches; its v1/v2/v3
  formats are bounded. [song.h](../src/apps/riddim/song.h) references up to 16
  bars, renders the entire arrangement and persists a separate v1 record.
- [riddim.cpp](../src/apps/riddim/riddim.cpp) includes an app-specific knob,
  keyboard, piano-roll and mixer; GUI timing uses millis for its preview
  playhead. The PCM clip buffers and whole-song render are not a proven
  independent realtime stream.
- [platform.h](../src/pocketos/platform.h) provides optional one-shot PCM,
  repeating clip and queued clip replacement. The canonical
  [Audio contract](Audio.md) already describes nonblocking stereo PCM16 frames
  at 44.1 kHz. The current OS platform ABI is not the same as a streaming
  implementation of that contract. [Microphone](Microphone.md) documents
  level-only app support, not general PCM capture.

Keep those files/APIs, legacy storage formats and existing acceptance tests
unchanged in step 1. No PocketOS-Contracts, RAITH, ATUM, ports, control mapping
or hardware ABI change is authorized by this milestone. Migration/adapters
are separate, reviewed work: legacy patterns carry distinct tempo/patch/mix
settings and a separate melody lane; a V2 song has one BPM and per-channel
instrument/mix. Do not silently flatten or overwrite V1 files; an eventual
importer must report mappings or unsupported differences explicitly.

## Dependency and thread boundaries

```text
PocketGUI views + controllers (own edit selection / transient UI)
      | Song edits on control thread       | bounded transport/live commands
      v                                    v
Song / SongView ---- validate & copy ---> Player (owned immutable snapshots)
  Channel -> Instrument -> Sample                  |
  Pattern -> Event(channel, tick)                  v
  OrderEntry -> Pattern + repeats        sample-clock Sequencer
                                              | exact voice tokens
                                 +------------+-----------+
                                 v            v           v
                              Synth     Bank runtime    Sampler
                                 +------------+-----------+
                                              v
                               channel mix -> master -> PCM16 stereo
                                              |
                               PocketOS Audio stream adapter
                                              |
                                   existing target drivers
```

Bank providers dispatch either local PCM or bounded timestamped external
events. The latter is not automatically part of the local PCM mix. Capture,
WAV decoding, resource resolution, GM discovery and storage run outside
the render thread. A portable stream adapter is a prerequisite; never
substitute unrelated hardware or call raw SDL/ESP/I2S APIs in RIDDIM.

## Public C++ contract

Canonical headers: [contracts.h](../src/apps/riddim/v2/contracts.h) and
[validation.h](../src/apps/riddim/v2/validation.h). C++17, no platform
headers, no heap requirement for these value types, no exceptions required.
Namespace `riddim::v2` deliberately coexists with V1.

| Contract | Responsibility |
| --- | --- |
| SongView | Read-only value-copy enumeration of metadata, channels, instruments, samples, patterns, pattern events and order entries. |
| Song | Mutable control-thread interface; creation, updates, deletion, pattern cells, order list. |
| Channel | Stable channel ID, name, exactly one instrument ID, gain/pan/mute/solo. |
| Instrument | Tagged persistent Synth/Bank/Sample description; only active payload is meaningful. |
| Sample | Stable resource key, source rate/channel/frame metadata, no raw PCM ownership. |
| Pattern / Event | Global reusable pattern containing channel-addressed tick events. |
| OrderEntry | Reference to existing pattern + total plays (not a copy of notes). |
| InstrumentRuntime | Per-channel prepared backend; voice-token note-on/off, release, panic, local PCM or external events. |
| Player | Validated model snapshot handoff, bounded commands, live note input, recording events, sample-frame render, transport and meters. |

Stable nonzero, strongly typed 32-bit IDs are not enumeration indices.
Fresh IDs on add; do not reuse deleted IDs within a song (fail Capacity
on exhaustion). Input IDs on add are zero, returned IDs are separate;
update retains identity. DataGrid row/column index maps to tick/channel
ID at the controller boundary. Two channels may share an instrument
description, but have independent runtimes/voices.

Song queries return copies. No returned references or borrowed native
pointers. Fixed UTF-8 byte strings have NUL terminators, no truncation;
controller verifies valid UTF-8 for display and the storage layer must
validate untrusted encoding. ResourceKey is a logical identifier, never
a device-specific path or address. Resource resolution and ownership are
explicit and outside these model contracts. Resource and bank dependencies
must have appropriate redistribution rights. No specific bank selected.

C++ struct layout is **not** a persistence format or ABI. The eventual
.riddim container/version, asset packaging and MIDI/WAV export are deferred.
MIDI export cannot preserve local synth patches or WAV samples as sound.
No project, record or export feature is reported working by these headers.

### Editing invariants and failures

- `Result::Ok` means the synchronous model edit was accepted, not that any
  audio or external device played. `Invalid` for invalid value or input
  argument; `NotFound` for absent valid ID or position; `Capacity` for
  exhausted profile/IDs; `InUse` for referenced deletes; `Unsupported` for
  unimplemented capability; `Unavailable` for missing resource/device;
  `Busy` for full handoff queue or unsafe current state. On failure retain
  prior model and output arguments.
- All instrument, sample, channel and pattern references must exist.
  Reject removal of an instrument used by a channel, sample used by a
  sample-instrument, channel with events, or pattern used in order list.
  Reject updates that invalidate existing references (e.g. trim bounds
  after shrinking sample metadata, or events beyond resized pattern).
- Empty songs and patterns are valid. Playback of an empty order list or
  missing pattern is not. `insertOrder` accepts indices in [0,count];
  `moveOrder(from,to)` uses the final index after removal, both less than
  current count. Repeat 1..255 counts total plays. Duplicating an order
  entry copies only the reference and repeat count. Pattern edits update
  every occurrence once the snapshot is applied.
- Events sorted by tick then numeric channel ID; one event per (channel,
  tick). `putEvent` replaces that cell atomically. Multiple sustained
  notes can overlap; V2 tracker displays one event per cell, not a
  simultaneous same-channel chord editor. Live input may be polyphonic.
- `validateSong` checks profile limits, IDs, ranges, ordering, duplicates
  and referential integrity; `orderTicks` checks referenced patterns and
  accumulates repetition duration. These functions are control-thread
  only; they do not prove an audio provider can resolve assets or run.

### Musical units (step 1 design decisions)

- Constant song tempo: integer **20–400 BPM**; default UI song 150 BPM.
  96 ticks per quarter note (PPQN); 24 ticks per sixteenth step. Default
  pattern 16 steps (4/4 bar); configurable 1..256 steps. No tempo map
  or swing control in initial V2 contract. Tracker rows are zero-based;
  pattern display numbers need not equal persistent IDs.
- Note pitch MIDI 0..127; note velocity 1..127. C-4 = MIDI 60.
  A note has positive duration in ticks, max 256 steps. It can extend
  beyond a pattern boundary. Explicit Release cell releases gated
  voices on that channel, not other channels; all unused release
  fields zero. Delete is no event, not Release. OneShot sampler ignores
  ordinary note release; panic always stops local playback.
- ADSR times unsigned milliseconds, sustain 0..1000 permille. Cutoff
  20..20000 Hz; runtime clamps to stable range below Nyquist at actual
  sample rate, preserving stored value. Resonance 0..1000 normalized
  control, not a promise of topology/Q. All five oscillator types.
- Bank ID logical key, MIDI bank MSB/LSB and program 0..127. Display
  001..128; percussion flag selects backend percussion mapping.
  Hardware capability and GM preset availability are not assumed.
- Sample trim is source-frame interval [start,end), nonempty, never
  byte offsets; UI ms derived from original rate. Source mono/stereo,
  8k..192k Hz; initial root note 60, pitch offset -48..+48 semitones;
  gain -96..+12 dB in hundredths of dB; release milliseconds.
- Channel gain -96..+12 dB in hundredths, pan -1000..+1000, mute
  and solo independent. Mute wins; when any solo is set only unmuted
  solo channels pass. Master independent gain/mute. Mono downmix if a
  port requires it happens after stereo mixing in target adapter.

## Sequencer and realtime player

`frameAtTick` floors the exact absolute rational position
`tick * sample_rate * 60 / (bpm * 96)`. Do not round each step/bar and add
those rounded lengths. Integer quotient/remainder prevents overflow and
cumulative drift. Audio frame = one stereo sample pair, not bytes or two
frames. Sample rates 8k..192k accepted by model; 44.1 kHz stereo is canonical
output and actual format negotiation is adapter work.

- Pattern playback loops; PlaySong follows global OrderList once, then
  releases gated voices and enters Finishing while local tails drain to a
  configurable cap. Stop/panic cancels playback and cuts local voices;
  external panic messages must have a reserved non-droppable dispatch
  path or the backend cannot be qualified. Stopped renders silence except
  intentional live audition. No whole-song or whole-bar PCM allocation.
- Advance a single frame cursor; split render blocks on scheduled events,
  release first, then note starts at the same frame in channel ID order.
  Note duration releases the exact runtime voice token, not another note
  of the same pitch. Pattern repeats and adjacent order entries carry
  ongoing voices/tails unless explicitly released; no artificial bar fades.
  Voice pool exhaustion uses deterministic bounded voice stealing (oldest
  active voice, tie-break by token); retire old token so pending off is safe.
- `Player::prepare` allocates (outside render) all bounded buffers, voice
  pools and queues. `publish` copies/validates the stable SongView into
  owned storage on the control thread, not borrowed pointers; strictly
  increasing generation IDs. Apply at a pattern boundary, or before next
  start when stopped. Busy means no slot; caller retries/coalesces off RT.
  Apply tempo changes prospectively at the boundary, starting a new
  rational timing epoch at its exact frame. Preserve surviving unchanged
  channels/voices; release/cut replaced/removed runtime resources before
  reuse. If a playing pattern/entry was deleted, stop safely and report it.
- `setChannelMix` / `setMasterMix` are ordered bounded control commands
  applied at next block boundary, including already-pending snapshot.
  Caller edits the Song first and handles Busy retry; a subsequently
  published model must include those edits. This avoids waiting a bar for
  a fader update. Other edits use the snapshot boundary. Auditioning a
  draft not yet committed needs a separate prepared audition runtime.
- Single control producer and render consumer; publish immutable snapshots
  through a bounded SPSC handoff; old storage reclaimed only after consumer
  acknowledgement. Transport state/meter snapshots coherent copies, not
  unsynchronized data races. Request success means accepted for processing;
  error state and actual transport snapshot reflect asynchronous outcomes.
  No allocation/free, locking, blocking I/O, WAV decoding, GUI rendering,
  clock polling or provider discovery in render; control thread handles
  those before publishing. Use bounded prepare failures, not heap retry on RT.
- LiveNote input IDs are distinct nonzero caller tokens until released; map
  to internal unique VoiceId for correct note-off, even overlapping same
  pitch or keyboard cancellation. External event runtime enqueues to
  bounded timestamped dispatch, never blocks in render. Availability,
  latency/jitter, clock sync and panic behavior are backend-specific
  acceptance requirements; external instruments without captured audio
  cannot promise local pan/volume, meters or WAV rendering.
- RecordOn arms note capture while pattern/song plays. Quantize note-on
  to the current pattern's preceding sixteenth tick; quantize duration up
  to at least one step (cap at model max). Stamp against sample cursor,
  not UI milliseconds. Completed note events reach control thread through
  bounded recorded queue; never mutate Song on RT. Colliding cells replace
  under V2 rule; overlapping live voice tracking remains independent.
  Queue overflow increments observable record_dropped; warn user, never
  claim all input captured. Focus loss and stop must release live tokens.
  Sampler RECORD means audio capture, separate from Main REC MIDI/note
  capture; unsupported capture disables RECORD with reason.
- Local instrument runtimes overwrite bounded stereo Q1.30 scratch frames
  (nominal +/- full scale); mixer accumulates with signed 64-bit headroom,
  applies gain/pan/mute/solo, then master and saturation to interleaved
  PCM16. Report per-channel and stereo master peak dBFS (centidBFS, floor
  -96 dBFS) and clip flags before saturation. Unavailable meter is distinct
  from silence. GUI LevelMeter owns peak display/hold, not actual DSP.
  Adapt output to canonical Audio available/write partial-frame semantics;
  ring/callback buffering must be nonblocking and measured.

### Resource profile and scope

Initial proposed Limits: 8 channels, 16 instruments, 16 samples, 16 patterns,
256 events per pattern, 64 order entries. EngineLimits: 256 frames/block,
8 voices/channel, 64 command and 64 recorded-note slots, 5s tail cap.
These are portable reference defaults, not minimum device guarantees.
Use tighter product profiles where necessary and expose capacity failure.
Sample storage/streaming, snapshots and voice/runtime budgets must be
measured per target before cutover. Allocate two model snapshots (or
equivalent bounded storage), bounded commands/records and scratch blocks;
do not materialize arrangements into multi-megabyte buffers. No default
GM bank or sample RAM budget is promised. Existing external resources
and the actual audio stream/capture adapter need qualification.

## Ordered implementation milestones (after step 1)

1. Step 1: these contracts, validation and architecture. No replacement of V1.
2. PocketGUI: Knob, WaveformView, PianoKeyboard, LevelMeter, DataGrid, with
   target-independent render/input tests. Reuse existing primitives.
3. Song implementation with bounded storage, scheduler, synth, GM/provider
   adapter, WAV source/trim/loop, capture adapter, mixer and Player. First
   establish real continuous PCM path; review changes to platform contracts
   separately if needed. No invented provider capabilities.
4. Implement seven functional screens and Project & Share visual shell,
   using responsive layout and documented keyboard/gesture mappings.
   Validate on desktop first, then Tab5, Cardputer, WASM and other targets
   individually; maintain legacy behavior until each cutover is accepted.
5. Qualification: exact tick/frame tests at arbitrary sample rates and BPM,
   cross-pattern sustain, no stuck notes, simultaneous voices, queue full
   behavior, deterministic rendering, filter/ADSR stability, sample bounds
   and resampling, mixer clipping/pan/solo, repeated pattern edits, live
   record, unsupported-capability feedback, no GUI stall coupling and
   measured memory/CPU/underrun tests. Human listening and actual target
   input/visual acceptance separate from CI. The earlier 60-minute
   underrun-free gate remains; no physical success inferred from CI.

Step 1 executable acceptance: run `sh tests/riddim.sh`. It discovers the
new `tests/riddim_v2_contracts.cpp` fixture and all five legacy tests.
The fixture tests validation, typed IDs, both-version include compatibility,
reference integrity, unique cells, bounds, order accumulation and exact
sample-frame arithmetic. It does not instantiate a production Song, Player,
audio provider, or GUI component; those require subsequent implementation
and TDD. All remaining technical defaults are reviewable design decisions,
not claims of implementation.

### Dushi integration follow-up (candidate)

Team Dushi's PR #23 is the DSP source for the V2 `SynthRuntime`; the
ported implementation satisfies the existing runtime interface without
altering the contract. The first shared PocketGUI component is the Knob
(issue #24). The legacy app hosts the synth editor and a bounded-render
audition bridge until the production Song/Player and streaming sink exist.
See [riddim.md](riddim.md) for precise limitations. This does not constitute
the remaining PocketGUI milestone or the complete V2 screen migration.

## Native integration milestone (2026-12-19)

The opt-in native workspace realizes the control-thread model with
`SongStore` (8 channels, 16 instruments, 4 sample metadata slots, 8 patterns,
128 events per pattern, 32 order entries). The workspace uses the approved
widgets; the source actions add or edit the corresponding Instrument type.
One generated sample and one file import are exposed in this UI. The local
bank has eight original synth patches; it is not General MIDI.

`SampleRuntime` implements local PCM16 playback with stereo, pitch/rate
conversion, trim and one-shot/loop semantics. `PreviewRenderer` resolves
local providers, schedules exact frame boundaries and distinct voice IDs,
and renders channel / master mix and measured peaks. The preview adapter
is synchronous, 16 kHz stereo, at most four seconds and 1024 scheduled
events per render. The clip is repeated by the existing PocketOS loop API;
pattern rendering warms a cycle before emitting a fixed clip. It is not
the contract's continuous `Player`, and the GUI does not claim streaming,
completion, live note audition, real-time parameter edits or capture.
The production Player, persistence/resource provider interfaces, GM/hardware
provider and full-length transport described above remain follow-up work.
No change to the original V2 public contracts or the V1 file format.
See [RIDDIM](riddim.md) for user-facing behavior and acceptance limits.


## Continuous local Player / project codec milestone (2026-12-19)

`ContinuousPlayer` implements the existing Player interface for the bounded
local profile (8 channels, 8 patterns, 128 events per pattern, 32 order
entries; up to 8 voices per channel). Two control-prepared snapshots own
tracks/events/order; immutable sample assets remain caller-owned until
snapshot retirement. Publish uses atomic ownership/acknowledgement; the
audio thread never allocates, performs I/O, discovers providers or waits
on the producer. Queue and telemetry use lock-free 32-bit words. Mix
updates apply at block boundaries; unchanged runtime/voice state is copied
by stable channel/instrument identity when a pending snapshot activates at
a pattern boundary. Replaced voices are cut. Sample clock drives note
off, release-before-note dispatch, rational pattern timing, recording,
finite arrangement and bounded tails. The current native adapter invokes
the pull callback from RAITH's existing audio pump; scheduling is separate
from UI event logic but actual underrun/jitter must be measured on devices.

The append-only native `PocketOSPlatform::audio_stream_pcm_s16` callback,
forwarded by PocketOSAppContext, is optional (44100 Hz stereo PCM16, max
256 frames/call). Null callback detaches synchronously. It is not a change
to the external app binary ABI or the canonical PocketOS-Contracts Audio
header. The existing RAITH host/null audio pumps implement it; fallback
targets still use PreviewRenderer. Actual cross-platform stream support,
hardware MIDI/GM and raw microphone capture remain follow-up adapters.

RV2P v1 stores the bounded SongStore's semantic fields and stable IDs,
next-ID counters and one optional embedded PCM16 import. CRC32 and strict
bounds/reference validation precede scratch-to-live commit; file write
atomicity, multiple project slots, arbitrary assets and interchange are
not claimed. The original C++ Song and Player contracts and V1 formats
are unchanged.
