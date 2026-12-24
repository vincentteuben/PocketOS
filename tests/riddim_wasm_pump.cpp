//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim wasm pump
//

// Includes
#include "../src/platform/atum/interactive/audio_pump.h"
#include <cassert>
#include <cstdio>
using pocketos_web::AudioPump;

struct State {
    unsigned rendered = 0, received = 0;
};

void render( void* u, int16_t* p, size_t frames ) {
    auto& s = *static_cast<State*>( u );
    assert( frames <= 256 );

    for ( size_t i = 0; i < frames * 2; ++i )
        p[i] = int16_t( s.rendered + 1 );

    s.rendered += unsigned( frames );
}

void capture( void* u, const int16_t* p, size_t frames, uint32_t rate ) {
    assert( rate == 16000 && p[0] == 42 );
    static_cast<State*>( u )->received += unsigned( frames );
}

int main() {
    AudioPump p;
    State s;
    unsigned room = 0, writes = 0, reads = 0;
    bool accept = false;
    const auto start = []( bool ) { return true; };

    assert( p.stream( render, &s, start ) );
    assert( p.capture( capture, &s, start ) );

    auto pump = [&] {
        p.pump( [&] { return int( room ); },
            [&]( const int16_t* data, size_t n ) {
                assert( n == 1024 && data[0] == 1 && data[512] == 257 );
                ++writes;

                if ( accept ) {
                    room = 0;
                    return true;
                }

                return false;
            },
            [&]( int16_t* input, size_t n ) {
                assert( n == 512 );
                if ( reads++ ) return 0;
                input[0] = 42;
                return 1;
            } );
    };
    pump();
    assert( s.rendered == 0 && s.received == 1 );
    room = 1024;
    pump();
    assert( s.rendered == 1024 && writes == 1 && p.pending );
    accept = true;
    pump();
    assert( s.rendered == 1024 && writes == 2 && !p.pending );
    assert( p.stream( nullptr, nullptr, start ) && p.capture( nullptr, nullptr, start ) );
    room = 1024;
    pump();
    assert( s.rendered == 1024 && writes == 2 && s.received == 1 );
    puts( "WASM guest PCM pump PASS" );
}
