//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - interactive - audio pump
//

#pragma once
// Includes
#include <stddef.h>
#include <stdint.h>

// Main-thread-only WASM adapter. The browser requests bounded chunks;
// RIDDIM advances only for requested frames, with one retained failed write.
namespace pocketos_web {
using Render = void ( * )( void*, int16_t*, size_t );
using Receive = void ( * )( void*, const int16_t*, size_t, uint32_t );

struct AudioPump {
    static constexpr unsigned chunk = 1024, block = 256;
    Render render = nullptr;
    void* render_user = nullptr;
    Receive receive = nullptr;
    void* receive_user = nullptr;
    int16_t output[chunk * 2]{}, input[512]{};
    bool pending = false;

    template <class Start> bool stream( Render callback, void* user, Start start ) {
        if ( !start( callback != nullptr ) ) return false;
        render = callback;
        render_user = callback ? user : nullptr;
        pending = false;
        return true;
    }

    template <class Start> bool capture( Receive callback, void* user, Start start ) {
        if ( !start( callback != nullptr ) ) return false;
        receive = callback;
        receive_user = callback ? user : nullptr;
        return true;
    }

    template <class Room, class Write, class Read> void pump( Room room, Write write, Read read ) {
        if ( render )
            for ( unsigned j = 0; j < 5; ++j ) {
                if ( room() < int( chunk ) ) break;

                if ( !pending ) {
                    for ( unsigned n = 0; n < chunk; n += block )
                        render( render_user, output + n * 2, block );
                    pending = true;
                }

                if ( !write( output, chunk ) ) break;
                pending = false;
            }
        if ( receive )
            for ( unsigned j = 0; j < 8; ++j ) {
                const int n = read( input, sizeof input / sizeof *input );
                if ( n <= 0 || n > int( sizeof input / sizeof *input ) ) break;
                receive( receive_user, input, size_t( n ), 16000 );
            }
    }
};
}
