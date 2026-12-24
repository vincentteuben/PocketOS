//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - song
//

#pragma once
// Includes
#include "bank.h"

namespace riddim {
// Bounded arrangement of up to sixteen bars. Each references a bank pattern.
// The song is a separate, versioned record; existing bank files stay intact.
struct Song {
    static constexpr unsigned max_bars = 16;
    static constexpr size_t bytes = 26;
    static constexpr size_t max_frames = Synth::max_frames * max_bars;
    uint8_t length = 4;
    uint8_t slots[max_bars] = { 0, 0, 0, 0 };

    bool valid() const {
        if ( !length || length > max_bars ) return false;

        for ( auto p : slots )
            if ( p >= Bank::count ) return false;

        return true;
    }

    size_t frames( const Bank& bank ) const {
        if ( !valid() ) return 0;

        size_t total = 0;

        for ( unsigned i = 0; i < length; ++i ) {
            const auto n = Synth::frames_for( bank.patterns[slots[i]].bpm );
            if ( !n ) return 0;
            total += n;
        }

        return total;
    }

    bool render( const Bank& bank, Synth& synth, int16_t* output, size_t capacity ) const {
        const auto n = frames( bank );
        if ( !output || !n || capacity < n ) return false;

        size_t offset = 0;

        for ( unsigned i = 0; i < length; ++i ) {
            const auto& pattern = bank.patterns[slots[i]];
            const auto bar = Synth::frames_for( pattern.bpm );

            if ( !synth.render( pattern, output + offset, capacity - offset ) ) return false;
            offset += bar;
        }

        return offset == n;
    }

    bool encode( uint8_t* out, size_t n ) const {
        if ( !out || n != bytes || !valid() ) return false;
        out[0] = 'R';
        out[1] = 'D';
        out[2] = 'M';
        out[3] = 'S';
        out[4] = 1;
        out[5] = length;

        for ( unsigned i = 0; i < max_bars; ++i )
            out[6 + i] = slots[i];

        const auto h = Bank::hash( out, 22 );

        for ( unsigned i = 0; i < 4; ++i )
            out[22 + i] = uint8_t( h >> ( 8 * i ) );

        return true;
    }

    bool decode( const uint8_t* in, size_t n ) {
        if ( !in || n != bytes || in[0] != 'R' || in[1] != 'D' || in[2] != 'M' || in[3] != 'S' || in[4] != 1 )
            return false;

        const auto h = Bank::hash( in, 22 );

        for ( unsigned i = 0; i < 4; ++i )
            if ( in[22 + i] != uint8_t( h >> ( 8 * i ) ) ) return false;

        Song s;
        s.length = in[5];

        for ( unsigned i = 0; i < max_bars; ++i )
            s.slots[i] = in[6 + i];

        if ( !s.valid() ) return false;
        *this = s;
        return true;
    }
};
}
