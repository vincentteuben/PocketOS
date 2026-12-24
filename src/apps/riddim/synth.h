//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - synth
//

#pragma once
// Includes
#include "sequencer.h"
#include <stddef.h>
#include <stdint.h>

namespace riddim {
// Loaded values need not be multiples of 25; always stay in range.
constexpr uint8_t cycle_percent( uint8_t value, uint8_t minimum ) {
    if ( value < minimum || value >= 200 ) return minimum;
    return uint8_t( value > 175 ? 200 : value + 25 );
}

struct Pattern {
    uint16_t pads[8] = { 0x1111, 0x1010, 0x4444, 0x8080, 0xEEEE, 0x1041, 0x0000, 0x8000 };
    uint8_t level[8] = { 85, 65, 48, 42, 60, 45, 35, 35 };
    uint8_t muted = 0;
    uint8_t solo = 0;
    unsigned bpm = 150;
    uint8_t pitch[8] = { 100, 100, 100, 100, 100, 100, 100, 100 };
    uint8_t decay[8] = { 100, 100, 100, 100, 100, 100, 100, 100 };
    // 0=original voice, 1=triangle, 2=square, 3=saw, 4=noise.
    uint8_t wave[8] = {};
    uint8_t melody[16] = {}; // MIDI note, zero means rest
    uint8_t melody_wave = 1;
};

class Synth {
public:
    static constexpr uint32_t rate = 16000;
    static constexpr size_t max_frames = rate * 4;

    static size_t frames_for( unsigned bpm ) {
        return bpm >= 60 && bpm <= 200 ? ( size_t( rate ) * 240 + bpm - 1 ) / bpm : 0;
    }

    // Linear headroom for ordinary signals; smooth bounded knee for hot mixes.
    static int32_t master( int32_t sample ) {
        const int32_t sign = sample < 0 ? -1 : 1;
        int32_t magnitude = ( sample < 0 ? -sample : sample ) * 3 / 4;
        constexpr int32_t knee = 18000, room = 10000;

        if ( magnitude > knee ) {
            const int32_t excess = magnitude - knee;
            magnitude = knee + int32_t( int64_t( room ) * excess / ( room + excess ) );
        }

        return sign * magnitude;
    }

    // Render one bar into caller-owned mono S16. No heap, platform or GUI clock.
    bool render( const Pattern& p, int16_t* out, size_t capacity ) {
        const size_t n = frames_for( p.bpm );
        if ( !out || !n || capacity < n || !seq_.configure( rate, p.bpm ) ) return false;

        for ( unsigned t = 0; t < 8; ++t ) {
            voice_[t] = Voice{};
            tails_[t] = Voice{};
            tail_age_[t] = 64;

            for ( unsigned s = 0; s < 16; ++s )
                seq_.set( t, s, ( p.pads[t] & ( 1u << s ) ) != 0 );
        }

        noise_ = 0x12345678u;

        uint32_t melody_phase = 0, melody_inc = 0;
        unsigned last_step = 16;
        size_t note_age = 0;
        const size_t gate = uint64_t( rate ) * 60 / ( p.bpm * 4 ) * 85 / 100;

        // A4 phase increment, semitone ratios in Q16; no floating point dependency.
        constexpr uint32_t ratios[] = {
            65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715 };

        for ( size_t i = 0; i < n; ++i ) {
            const uint8_t mask = seq_.tick();
            int32_t mix = 0;

            for ( unsigned t = 0; t < 8; ++t ) {
                if ( mask & ( 1u << t ) ) {
                    // Crossfade the previous voice tail when a new hit retriggers.
                    tails_[t] = voice_[t];
                    tail_age_[t] = 0;
                    voice_[t] = Voice{ 0, 0, true };
                }

                int32_t sample = next( voice_[t], t, p );

                if ( tail_age_[t] < 64 ) {
                    sample += next( tails_[t], t, p ) * int32_t( 64 - tail_age_[t] ) / 64;
                    ++tail_age_[t];
                }

                if ( !( p.muted & ( 1u << t ) ) && ( !p.solo || ( p.solo & ( 1u << t ) ) ) ) {
                    const unsigned gain = p.level[t] > 100 ? 100 : p.level[t];
                    mix += sample * int32_t( gain ) / 100;
                }
            }

            const unsigned step = seq_.step();

            if ( step != last_step ) {
                last_step = step;
                note_age = 0;
                melody_phase = 0;
                melody_inc = 0;

                const unsigned note = p.melody[step];

                if ( note >= 36 && note <= 96 ) {
                    const int semitones = int( note ) - 69;
                    const int octave = semitones >= 0 ? semitones / 12 : ( semitones - 11 ) / 12;
                    const unsigned semitone = unsigned( semitones - octave * 12 );
                    uint64_t inc = ( uint64_t( 118111601 ) * ratios[semitone] ) >> 16;

                    inc = octave >= 0 ? inc << octave : inc >> ( -octave );
                    melody_inc = static_cast<uint32_t>( inc );
                }
            }

            if ( melody_inc && note_age < gate ) {
                melody_phase += melody_inc;

                const int32_t ramp = int32_t( melody_phase >> 16 ) - 32768;
                const int32_t tri = ( ramp < 0 ? -ramp : ramp ) * 2 - 32768;
                const int32_t wave = p.melody_wave == 2 ? ( ramp < 0 ? -32768 : 32767 )
                    : p.melody_wave == 3                ? ramp
                                                        : tri;
                const size_t tail = gate - note_age;
                const size_t env = note_age < 96 ? note_age : tail < 96 ? tail : 96;

                mix += ( wave / 6 ) * static_cast<int32_t>( env ) / 96;
            }

            ++note_age;

            // Exact zero endpoints prevent a step discontinuity across bars.
            constexpr size_t fade = 96;
            const size_t edge = i < n - 1 - i ? i : n - 1 - i;

            if ( edge < fade ) mix = mix * int32_t( edge ) / int32_t( fade );
            out[i] = static_cast<int16_t>( master( mix ) );
        }

        return true;
    }

private:

    struct Voice {
        uint32_t phase = 0, age = 0;
        bool active = false;
    };

    Voice voice_[8] = {}, tails_[8] = {};
    unsigned tail_age_[8] = {};
    Sequencer seq_;
    uint32_t noise_ = 1;

    int32_t noise() {
        noise_ ^= noise_ << 13;
        noise_ ^= noise_ >> 17;
        noise_ ^= noise_ << 5;
        return int32_t( noise_ & 65535u ) - 32768;
    }

    int32_t next( Voice& v, unsigned t, const Pattern& p ) {
        constexpr unsigned lengths[8] = { 2400, 1600, 480, 2000, 1700, 2200, 1400, 3000 };
        constexpr unsigned pitches[8] = { 55, 180, 800, 400, 110, 440, 660, 220 };
        const unsigned decay = p.decay[t] < 25 ? 25 : p.decay[t] > 200 ? 200 : p.decay[t];
        const unsigned length = lengths[t] * decay / 100;

        if ( !v.active || v.age >= length ) {
            v.active = false;
            return 0;
        }

        const unsigned pitch = p.pitch[t] < 50 ? 50 : p.pitch[t] > 200 ? 200 : p.pitch[t];
        unsigned hz = pitches[t] * pitch / 100;

        if ( t == 0 ) hz += 90 * ( length - v.age ) / length;
        if ( t == 7 ) hz += 300 * v.age / length;
        v.phase += uint32_t( ( uint64_t( hz ) << 32 ) / rate );

        const int32_t ramp = int32_t( v.phase >> 16 ) - 32768;
        const int32_t triangle = ( ramp < 0 ? -ramp : ramp ) * 2 - 32768;
        const int32_t square = ramp < 0 ? -32768 : 32767;
        int32_t wave = triangle;

        if ( t == 1 ) wave = ( noise() * 3 + triangle ) / 4;
        if ( t == 2 || t == 3 ) wave = noise();
        if ( t == 4 ) wave = ( square + triangle ) / 2;
        if ( t == 5 || t == 7 ) wave = ramp;
        if ( t == 6 ) wave = square;

        switch ( p.wave[t] ) {
        case 1:
            wave = triangle;
            break;
        case 2:
            wave = square;
            break;
        case 3:
            wave = ramp;
            break;
        case 4:
            wave = noise();
            break;
        default:
            break;
        }

        const int32_t envelope = int32_t( length - v.age );
        const int32_t attack = v.age < 64 ? int32_t( v.age ) : 64;

        ++v.age;
        return ( wave / 8 ) * envelope / int32_t( length ) * attack / 64;
    }
};
}
