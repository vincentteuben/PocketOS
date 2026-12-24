//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim scheduler
//

// Includes
#include "../src/apps/riddim/sequencer.h"
#include <cassert>
#include <cstdio>

int main() {
    riddim::Sequencer s;
    assert( s.tick() == 0 );
    assert( !s.configure( 0, 120 ) );
    assert( !s.configure( 48000, 201 ) );
    assert( s.configure( 48000, 120 ) );
    assert( !s.set( 8, 0, true ) );
    assert( !s.set( 0, 16, true ) );

    for ( unsigned i = 0; i < 16; ++i )
        assert( s.set( 0, i, true ) );

    assert( s.set( 7, 0, true ) );

    for ( unsigned i = 0; i < 192000; ++i ) {
        const auto m = s.tick();
        assert( m == ( i % 96000 == 0 ? 129 : i % 6000 == 0 ? 1 : 0 ) );
    }

    assert( s.set( 7, 0, false ) );
    assert( s.configure( 44100, 137 ) );

    unsigned events = 0;

    for ( unsigned i = 0; i < 441000; ++i ) {
        if ( s.tick() ) {
            const unsigned expected = (unsigned)( ( uint64_t( events ) * 44100 * 60 + 547 ) / 548 );
            assert( i == expected );
            ++events;
        }
    }

    assert( events == 92 );
    s.reset();
    assert( s.tick() == 1 && s.step() == 0 );
    std::puts( "RIDDIM scheduler PASS" );
}
