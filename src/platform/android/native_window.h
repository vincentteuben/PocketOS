//
//   ###  #   # ####  ####   ###  ##### ####
//  #   # ##  # #   # #   # #   #   #   #   #
//  ##### # # # #   # ####  #   #   #   #   #
//  #   # #  ## #   # #  #  #   #   #   #   #
//  #   # #   # ####  #   #  ###  ##### ####
//
//  PocketOS - android - native window
//

#pragma once
// Includes
#include <android/native_window.h>
#include "framebuffer.h"

namespace pocketos_android {
// The working ATUM-Ports Android Spectacle path uses RGBA8888 surfaces.
// PocketOS remains RGB565; conversion is exclusively at the host boundary.
inline bool present( ANativeWindow* window, const uint16_t* pixels, int width, int height, int stride ) {
    if ( !window || !pixels || width <= 0 || height <= 0 || stride < width ) return false;

    if ( ANativeWindow_getWidth( window ) != width || ANativeWindow_getHeight( window ) != height ||
        ANativeWindow_getFormat( window ) != WINDOW_FORMAT_RGBA_8888 ) {
        if ( ANativeWindow_setBuffersGeometry( window, width, height, WINDOW_FORMAT_RGBA_8888 ) != 0 )
            return false;
    }

    ANativeWindow_Buffer buffer{};
    if ( ANativeWindow_lock( window, &buffer, nullptr ) != 0 ) return false;

    const bool valid = buffer.bits && buffer.format == WINDOW_FORMAT_RGBA_8888 && buffer.width == width &&
        buffer.height == height && buffer.stride >= width;

    if ( valid ) {
        for ( int y = 0; y < height; ++y ) {
            auto* out = static_cast<uint8_t*>( buffer.bits ) + size_t( y ) * buffer.stride * 4;
            const auto* row = pixels + size_t( y ) * stride;

            for ( int x = 0; x < width; ++x ) {
                unsigned p = row[x], r = p >> 11, g = ( p >> 5 ) & 63, b = p & 31;
                *out++ = static_cast<uint8_t>( ( r << 3 ) | ( r >> 2 ) );
                *out++ = static_cast<uint8_t>( ( g << 2 ) | ( g >> 4 ) );
                *out++ = static_cast<uint8_t>( ( b << 3 ) | ( b >> 2 ) );
                *out++ = 255;
            }
        }
    }

    const int posted = ANativeWindow_unlockAndPost( window );
    return valid && posted == 0;
}
}
