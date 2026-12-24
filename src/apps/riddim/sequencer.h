//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - sequencer
//

#pragma once
// Includes
#include <stdint.h>

namespace riddim {
// Headless transport; one step is a sixteenth note. No GUI or platform clock.
// Tempo is fixed during playback for this initial implementation.
class Sequencer {
public:
    static constexpr unsigned tracks = 8;
    static constexpr unsigned steps = 16;

    bool configure( uint32_t sample_rate, unsigned bpm ) {
        if ( sample_rate < 8000 || sample_rate > 192000 || bpm < 60 || bpm > 200 ) return false;
        threshold_ = uint64_t( sample_rate ) * 60;
        increment_ = bpm * 4;
        reset();
        return true;
    }

    void reset() {
        phase_ = 0;
        step_ = 0;
        first_ = true;
    }

    bool set( unsigned track, unsigned step, bool enabled ) {
        if ( track >= tracks || step >= steps ) return false;

        const uint16_t bit = uint16_t( 1u << step );

        if ( enabled )
            pattern_[track] |= bit;
        else
            pattern_[track] &= uint16_t( ~bit );

        return true;
    }

    // Call once per output frame; returns a bit mask of triggered tracks.
    // Configure and edit on the render thread or while stopped.
    uint8_t tick() {
        if ( !threshold_ ) return 0;

        if ( first_ ) {
            first_ = false;
            return mask();
        }

        phase_ += increment_;
        if ( phase_ < threshold_ ) return 0;
        phase_ -= threshold_;
        step_ = ( step_ + 1 ) % steps;
        return mask();
    }

    unsigned step() const { return step_; }

private:

    uint8_t mask() const {
        uint8_t result = 0;

        for ( unsigned t = 0; t < tracks; ++t )
            if ( pattern_[t] & ( 1u << step_ ) ) result |= uint8_t( 1u << t );

        return result;
    }

    uint16_t pattern_[tracks] = {};
    uint64_t threshold_ = 0, phase_ = 0;
    uint32_t increment_ = 0;
    unsigned step_ = 0;
    bool first_ = true;
};
}
