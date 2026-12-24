# Audio

**Status:** Implemented, target-dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/4fc27a97f209f231f355785defb20fee5df6c1d3/Audio.h) · [Index](CONTRACTS.md) · [Current operation coverage](CONTRACT_COVERAGE.md#audio)

## Contract

PCM16 signed, interleaved stereo, 44,100 Hz. `available()`, `write(samples, frames)`, `clear()`, `set_volume(percent)`. Counts are frames, not samples; write may be partial and is nonblocking.

## PocketOS support

OS AUDIO service: mute, volume 0–100, tone (`hz`, `ms`); app `beep(hz, duration_ms)`. Platform supports optional one-shot PCM16, looping PCM and queued replacement at next loop boundary; rates/channels are explicit and may differ from the contract. RIDDIM includes sequencer, instruments, mixer, keyboard, pattern bank and song arranger on supported targets. RAITH Linux/Windows use SDL3; legacy SDL2 supports tone/clip; WASM audio requires user activation; Android uses AudioTrack with JNI copy, pause/surface-loss handling and no background playback. Native Tab5 exposes tone/volume and 16 kHz bounded Peripheral PCM blocks; no canonical nonblocking 44.1 kHz Audio write/available queue. Legacy targets remain provider-dependent. Do not equate clip transport with unrestricted contract streaming; no guaranteed gap-free playback. See [RIDDIM](riddim.md).

## Source

- [src/pocketos/peripheral.h](../src/pocketos/peripheral.h)
- [src/platform/tab5_native/main/extended.hpp](../src/platform/tab5_native/main/extended.hpp)
- [src/services/audio.cpp](../src/services/audio.cpp)
- [src/platform/raith_null/main.cpp](../src/platform/raith_null/main.cpp)
- [src/platform/android/native_entry.cpp](../src/platform/android/native_entry.cpp)
- [src/platform/android/README.md](../src/platform/android/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).

## Native app PCM pull extension (RIDDIM V2)

RAITH NULL and hosted Linux/Windows share an optional append-only native platform PCM pull function: 44100 Hz stereo PCM16, up to 256 frames per callback. The existing RAITH audio pump supplies the callback on its own update path and retains a bounded pending block on partial writes. Detachment is synchronous; queued device frames can drain. Existing clip/tone methods and the external application ABI remain unchanged. Other targets retain the preview route; raw microphone capture, device GM/MIDI and physical latency/underrun qualification are not established. See [RIDDIM](riddim.md).


### Extended native providers

Android adds nonblocking AudioTrack pull output; legacy SDL2 adds a
bounded queue, stereo at 44.1 kHz. RAITH desktop remains the existing
pull adapter. The new native callback `audio_capture_pcm_s16` receives
borrowed mono PCM16 and actual sample rate, starts only on explicit
request, and synchronously detaches with a null receiver. Android
AudioRecord and RAITH desktop SDL3 open capture explicitly; SDL2 forwards
its already-open meter input only while recording. No new external
app ABI or canonical Audio/Microphone header changes. Browser/embedded
targets do not have a qualified RIDDIM provider in this milestone.

### Interactive browser WASM provider

The interactive guest uses the same native app PCM callbacks, with a
single-threaded guest pump and a bounded frame request from the host.
Web Audio schedules 1024-frame stereo PCM blocks at 44.1 kHz, with at most
six nodes and 120 ms lookahead; no block is regenerated on a failed write.
A dedicated host loop route supports draft auditions and legacy clip
replacement at the loop boundary. An explicit Sampler Record request
uses getUserMedia, silent ScriptProcessor capture, bounded FIFO and
16 kHz mono conversion; stop fences asynchronous permission results.
No hard real-time guarantees or physical browser audio qualification.
The accepted FOUNTAIN target and canonical contracts are unchanged.
