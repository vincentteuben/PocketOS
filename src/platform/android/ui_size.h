//
//   ###  #   # ####  ####   ###  ##### ####
//  #   # ##  # #   # #   # #   #   #   #   #
//  ##### # # # #   # ####  #   #   #   #   #
//  #   # #  ## #   # #  #  #   #   #   #   #
//  #   # #   # ####  #   #  ###  ##### ####
//
//  PocketOS - android - ui size
//

#pragma once
// Includes
#include <cstdint>
namespace pocketos_android {
struct UiSize {
    int width, height;
};

// Keep the Android view aspect ratio; use the Tab5's 720px short edge
// as the logical UI density. Android scales the surface to the native view.
constexpr UiSize ui_size( int w, int h ) {
    if ( w <= 0 || h <= 0 ) return { 0, 0 };

    const int short_edge = w < h ? w : h;
    if ( short_edge <= 720 ) return { w, h };
    return { static_cast<int>( ( int64_t( w ) * 720 + short_edge / 2 ) / short_edge ),
        static_cast<int>( ( int64_t( h ) * 720 + short_edge / 2 ) / short_edge ) };
}
}
