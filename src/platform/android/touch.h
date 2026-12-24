//
//   ###  #   # ####  ####   ###  ##### ####
//  #   # ##  # #   # #   # #   #   #   #   #
//  ##### # # # #   # ####  #   #   #   #   #
//  #   # #  ## #   # #  #  #   #   #   #   #
//  #   # #   # ####  #   #  ###  ##### ####
//
//  PocketOS - android - touch
//

#pragma once
// Includes
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace pocketos_android {
struct TouchPoint {
    uint16_t x = 0;
    uint16_t y = 0;
};

// Full-surface scaling; the Android view must use the same bounds as
// the displayed framebuffer. Letterboxed views need an offset first.
inline bool map_touch(
    float x, float y, int view_width, int view_height, int frame_width, int frame_height, TouchPoint& out ) {
    if ( view_width <= 0 || view_height <= 0 || frame_width <= 0 || frame_height <= 0 ||
        frame_width > 65536 || frame_height > 65536 || !std::isfinite( x ) || !std::isfinite( y ) )
        return false;

    const double sx = std::clamp( static_cast<double>( x ) / view_width, 0.0, 1.0 );
    const double sy = std::clamp( static_cast<double>( y ) / view_height, 0.0, 1.0 );

    out.x = static_cast<uint16_t>( std::min( frame_width - 1, static_cast<int>( sx * frame_width ) ) );
    out.y = static_cast<uint16_t>( std::min( frame_height - 1, static_cast<int>( sy * frame_height ) ) );
    return true;
}
}
