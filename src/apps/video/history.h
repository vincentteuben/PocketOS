//
//  #   # ##### ####  #####  ###
//  #   #   #   #   # #     #   #
//  #   #   #   #   # ####  #   #
//   # #    #   #   # #     #   #
//    #   ##### ####  #####  ###
//
//  PocketOS - video - history
//

#pragma once
// Includes
#include <stdint.h>

namespace pocketos_app {
// Fixed history kept in the VIDEO app's private memory. A real sample at
// millis()==0 must not be mistaken for an uninitialized timestamp.
struct VideoHistory {
    static constexpr int size = 48;
    float samples[size] = {};
    uint32_t last_ms = 0;
    int head = 0;
    bool started = false;

    void sample( uint32_t now, float frame_ms ) {
        if ( started && now - last_ms < 250u ) return;
        last_ms = now;
        started = true;
        samples[head] = frame_ms;
        head = ( head + 1 ) % size;
    }

    float at( int i ) const { return samples[( head + i ) % size]; }
};
} // namespace pocketos_app
