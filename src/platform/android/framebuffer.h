//
//   ###  #   # ####  ####   ###  ##### ####
//  #   # ##  # #   # #   # #   #   #   #   #
//  ##### # # # #   # ####  #   #   #   #   #
//  #   # #  ## #   # #  #  #   #   #   #   #
//  #   # #   # ####  #   #  ###  ##### ####
//
//  PocketOS - android - framebuffer
//

#pragma once
// Includes
#include <cstddef>
#include <cstdint>

namespace pocketos_android {
// Android RGB565 native windows may have padded rows. Keep this helper
// independent of JNI/NDK so the copy can also be tested on desktop.
inline bool copy_rgb565(
    uint16_t* dst, int width, int height, int dst_stride, const uint16_t* src, int src_stride ) {
    if ( !dst || !src || width <= 0 || height <= 0 || dst_stride < width || src_stride < width ) return false;

    for ( int y = 0; y < height; ++y ) {
        auto* out = dst + static_cast<std::size_t>( y ) * dst_stride;
        const auto* in = src + static_cast<std::size_t>( y ) * src_stride;

        for ( int x = 0; x < width; ++x )
            out[x] = in[x];
    }

    return true;
}
}
