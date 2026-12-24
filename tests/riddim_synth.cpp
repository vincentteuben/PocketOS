//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim synth
//

// Includes
#include "../src/apps/riddim/synth.h"
#include <array>
#include <cassert>
#include <cstdio>
int main() {
    using namespace riddim;
    Synth s;
    Pattern p;
    std::array<int16_t, Synth::max_frames> a{}, b{};
    const auto n = Synth::frames_for( p.bpm );

    assert( n == 25600 );
    assert( Synth::frames_for( 60 ) == 64000 && Synth::frames_for( 200 ) == 19200 );
    assert( !s.render( p, a.data(), n - 1 ) );
    assert( s.render( p, a.data(), a.size() ) );
    assert( s.render( p, b.data(), b.size() ) && a == b );

    bool nonzero = false;

    for ( size_t i = 0; i < n; ++i )
        nonzero |= a[i] != 0;

    assert( nonzero );
    p.muted = 255;
    assert( s.render( p, b.data(), b.size() ) );

    for ( size_t i = 0; i < n; ++i )
        assert( b[i] == 0 );

    p.muted = 0;
    p.solo = 1;
    assert( s.render( p, b.data(), b.size() ) && a != b );
    p.solo = 0;

    for ( unsigned t = 0; t < 8; ++t )
        p.level[t] = 0;

    assert( s.render( p, b.data(), b.size() ) );

    for ( size_t i = 0; i < n; ++i )
        assert( b[i] == 0 );

    p.level[0] = 100;
    assert( s.render( p, a.data(), a.size() ) );
    p.level[0] = 50;
    assert( s.render( p, b.data(), b.size() ) );

    for ( size_t i = 0; i < n; ++i )
        assert( b[i] >= a[i] / 2 - 1 && b[i] <= a[i] / 2 + 1 );

    p.level[0] = 100;
    assert( s.render( p, a.data(), a.size() ) );
    p.pitch[0] = 150;
    assert( s.render( p, b.data(), b.size() ) && a != b );
    p.pitch[0] = 100;
    p.decay[0] = 50;
    assert( s.render( p, b.data(), b.size() ) && a != b );
    p.decay[0] = 100;
    p.wave[0] = 2;
    assert( s.render( p, b.data(), b.size() ) && a != b );

    Pattern melody;

    for ( auto& pad : melody.pads )
        pad = 0;

    melody.melody[0] = 60;
    melody.melody[4] = 67;
    assert( s.render( melody, a.data(), a.size() ) );
    assert( s.render( melody, b.data(), b.size() ) && a == b );

    bool tone = false;

    for ( size_t i = 0; i < 1600; ++i )
        tone |= a[i] != 0;

    assert( tone );

    for ( size_t i = 1600; i < 6400; ++i )
        assert( a[i] == 0 );

    melody.melody_wave = 3;
    assert( s.render( melody, b.data(), b.size() ) && a != b );

    Pattern hot;

    for ( unsigned t = 0; t < 8; ++t ) {
        hot.pads[t] = 0xffff;
        hot.level[t] = 100;
        hot.decay[t] = 200;
        hot.wave[t] = 2;
    }

    for ( auto& note : hot.melody )
        note = 60;

    hot.melody_wave = 2;
    assert( s.render( hot, a.data(), a.size() ) );
    assert( a[0] == 0 && a[n - 1] == 0 );

    for ( size_t i = 0; i < n; ++i )
        assert( a[i] >= -28000 && a[i] <= 28000 );

    assert( Synth::master( 0 ) == 0 );
    assert( Synth::master( 50000 ) == -Synth::master( -50000 ) );
    assert( Synth::master( 50000 ) > Synth::master( 30000 ) );
    p.bpm = 201;
    assert( !s.render( p, b.data(), b.size() ) );
    std::puts( "RIDDIM synth PASS" );
}
