//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - damage tiles
//

#pragma once
// Includes
#include <stdint.h>

// Optional conservative damage coverage for native 1280x720 / 720x1280.
// No framebuffer or dynamic storage. Full/unsupported surfaces fall back
// to the ordinary bounding rectangle. Coordinates are clipped by Graphics.
struct PocketOSDamageTiles {
    static constexpr int Side = 32, Extent = 1280, Rows = Extent / Side;
    uint64_t row[Rows] = {};

    void mark( int x, int y, int w, int h ) {
        const int first = x / Side, last = ( x + w - 1 ) / Side;
        const uint64_t mask = ( ( uint64_t( 1 ) << ( last - first + 1 ) ) - 1 ) << first;

        for ( int ty = y / Side; ty <= ( y + h - 1 ) / Side; ++ty )
            row[ty] |= mask;
    }
};
