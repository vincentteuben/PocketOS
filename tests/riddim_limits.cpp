//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim limits
//

// Includes
#include "../src/apps/riddim/song.h"
#include <cassert>
#include <cstdio>
#include <vector>
int main() {
    using namespace riddim;

    for ( unsigned min : { 25u, 50u } ) {
        for ( unsigned v = 0; v <= 255; ++v ) {
            const unsigned next = cycle_percent( uint8_t( v ), uint8_t( min ) );
            assert( next >= min && next <= 200 );

            if ( v >= min && v < 200 )
                assert( next > v );
            else
                assert( next == min );
        }
    }

    assert( cycle_percent( 199, 50 ) == 200 && cycle_percent( 200, 50 ) == 50 );

    Bank b;
    Song song;
    Synth synth;

    song.length = 16;

    for ( unsigned i = 0; i < 16; ++i ) {
        song.slots[i] = uint8_t( i );
        b.patterns[i].bpm = 60;
        b.patterns[i].pads[0] = uint16_t( 1u << i );
    }

    assert( song.frames( b ) == Song::max_frames );

    std::vector<int16_t> pcm( Song::max_frames + 1, 12345 );
    assert( !song.render( b, synth, pcm.data(), Song::max_frames - 1 ) );
    assert( pcm.front() == 12345 && pcm.back() == 12345 );
    assert( song.render( b, synth, pcm.data(), Song::max_frames ) );
    assert( pcm.back() == 12345 );

    for ( unsigned i = 0; i < 16; ++i ) {
        bool sound = false;

        for ( size_t j = 0; j < Synth::max_frames; ++j )
            sound |= pcm[i * Synth::max_frames + j] != 0;

        assert( sound );
    }

    b.patterns[15].bpm = 0;
    assert( !song.frames( b ) && !song.render( b, synth, pcm.data(), pcm.size() ) );
    std::puts( "RIDDIM limits PASS" );
}
