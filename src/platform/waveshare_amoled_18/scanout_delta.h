//
//   ###  #   #  ###  #     ##### ####
//  #   # ## ## #   # #     #     #   #
//  ##### # # # #   # #     ####  #   #
//  #   # #   # #   # #     #     #   #
//  #   # #   #  ###  ##### ##### ####
//
//  PocketOS - waveshare amoled 18 - scanout delta
//

#pragma once
// Includes
#include "amoled_geometry.h"
#include "raith_wire_delta.h"

namespace waveshare18 {
// Validate target-private kernel metadata before dispatching physical DMA.
inline bool scanout_rect( const RaithPixels::WireDelta& d, int rotation, bool force_full, Rect& out ) {
    out = {};

    if ( !valid_rotation( rotation ) || d.width != width( rotation ) || d.height != height( rotation ) ||
        d.force_full != unsigned( force_full ) )
        return false;

    if ( force_full ) {
        if ( d.x0 || d.y0 || d.x1 != d.width || d.y1 != d.height ) return false;
    } else if ( !d.x1 && !d.y1 ) {
        return !d.x0 && !d.y0;
    }

    if ( d.x0 >= d.x1 || d.y0 >= d.y1 || d.x1 > d.width || d.y1 > d.height ) return false;
    out = { uint16_t( d.x0 ), uint16_t( d.y0 ), uint16_t( d.x1 - d.x0 ), uint16_t( d.y1 - d.y0 ) };
    return true;
}
}
