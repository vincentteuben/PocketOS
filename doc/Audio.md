# Audio

**Status:** Implemented, target-dependent · [Contract header](https://github.com/vincentteuben/PocketOS-Contracts/blob/dfc745064b8c35850cfd7b109e4a51248aeea5d0/Audio.h) · [Index](CONTRACTS.md)

## Contract

PCM16 signed, interleaved stereo, 44,100 Hz. `available()`, `write(samples, frames)`, `clear()`, `set_volume(percent)`. Counts are frames, not samples; write may be partial and is nonblocking.

## PocketOS support

OS AUDIO service: mute, volume 0–100, tone (`hz`, `ms`); app `beep(hz, duration_ms)`. Platform supports optional one-shot PCM16, looping PCM and queued replacement at next loop boundary; rates/channels are explicit and may differ from the contract. RIDDIM includes sequencer, instruments, mixer, keyboard, pattern bank and song arranger on supported targets. RAITH Linux/Windows use SDL3; legacy SDL2 supports tone/clip; WASM audio requires user activation; Android uses AudioTrack with JNI copy, pause/surface-loss handling and no background playback. Tab5/Cardputer audio not established in current adapters. Do not equate clip transport with unrestricted contract streaming; no guaranteed gap-free playback. See [RIDDIM](riddim.md).

## Source

- [src/services/audio.cpp](../src/services/audio.cpp)
- [src/platform/raith_null/main.cpp](../src/platform/raith_null/main.cpp)
- [src/platform/android/native_entry.cpp](../src/platform/android/native_entry.cpp)
- [src/platform/android/README.md](../src/platform/android/README.md)

Source audit: `c729c6b`. Implementation status is not release qualification; see [CI](https://github.com/vincentteuben/PocketOS/actions).

## Native app PCM pull extension (RIDDIM V2)

RAITH NULL and hosted Linux/Windows share an optional append-only native platform PCM pull function: 44100 Hz stereo PCM16, up to 256 frames per callback. The existing RAITH audio pump supplies the callback on its own update path and retains a bounded pending block on partial writes. Detachment is synchronous; queued device frames can drain. Existing clip/tone methods and the external application ABI remain unchanged. Other targets retain the preview route; raw microphone capture, device GM/MIDI and physical latency/underrun qualification are not established. See [RIDDIM](riddim.md).

