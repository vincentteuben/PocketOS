#pragma once
#include <stdint.h>

namespace riddim {
// Playable sound source. A synth, an external MIDI device or a sampler all
// implement the same contract during playback; the sequencer only sends
// musical events and does not care how the sound is produced.
class Instrument {
public:
    virtual ~Instrument() = default;
    virtual void noteOn(uint8_t note, uint8_t velocity) = 0;
    virtual void noteOff(uint8_t note) = 0;
    virtual void allNotesOff() = 0;
};
}
