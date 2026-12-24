//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim song
//

// Includes
#include "../src/apps/riddim/song.h"
#include <vector>
#include <array>
#include <cassert>
#include <cstdio>
int main() {
    using namespace riddim;
    Bank b;
    Song a;
    Synth synth;

    a.length = 3;
    a.slots[0] = 0;
    a.slots[1] = 1;
    a.slots[2] = 0;
    b.patterns[1].bpm = 120;

    const auto n = Synth::frames_for( 150 ), m = Synth::frames_for( 120 );
    assert( a.frames( b ) == 2 * n + m );

    std::vector<int16_t> pcm( 2 * n + m ), bar( n );
    assert( !a.render( b, synth, pcm.data(), pcm.size() - 1 ) );
    assert( a.render( b, synth, pcm.data(), pcm.size() ) );
    assert( synth.render( b.patterns[0], bar.data(), bar.size() ) );

    for ( size_t i = 0; i < n; ++i ) {
        assert( pcm[i] == bar[i] );
        assert( pcm[n + m + i] == bar[i] );
    }

    for ( size_t i = n; i < n + m; ++i )
        assert( pcm[i] == 0 );

    std::array<uint8_t, Song::bytes> bytes{}, again{};
    assert( a.encode( bytes.data(), bytes.size() ) );

    Song c;
    assert( c.decode( bytes.data(), bytes.size() ) );
    assert( c.encode( again.data(), again.size() ) && bytes == again );
    bytes[6] ^= 1;
    assert( !c.decode( bytes.data(), bytes.size() ) );
    c.length = 0;
    assert( !c.frames( b ) );
    c.length = 16;
    c.slots[15] = 16;
    assert( !c.valid() );
    std::puts( "RIDDIM song PASS" );
}
