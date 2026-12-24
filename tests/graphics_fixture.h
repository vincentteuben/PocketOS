//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - graphics fixture
//

#pragma once

// Includes
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace graphics_test {

// The expected image is tightly packed row-major RGB565. The actual buffer
// may have a larger row stride. Actual capacity is in uint16_t pixels, not bytes.
inline bool matches_rgb565( const uint16_t* actual, size_t actual_count, int width, int height, int stride,
    const uint16_t* expected, size_t expected_count ) {
    if ( !actual || !expected || width <= 0 || height <= 0 || stride < width ) {
        std::fprintf( stderr, "RGB565 fixture: invalid buffer or dimensions\n" );
        return false;
    }

    const size_t w = static_cast<size_t>( width );
    const size_t h = static_cast<size_t>( height );
    const size_t s = static_cast<size_t>( stride );

    if ( h > std::numeric_limits<size_t>::max() / w ||
        h - 1 > ( std::numeric_limits<size_t>::max() - w ) / s || expected_count != w * h ||
        actual_count < ( h - 1 ) * s + w ) {
        std::fprintf( stderr, "RGB565 fixture: incorrect pixel count\n" );
        return false;
    }

    for ( size_t y = 0; y < h; ++y ) {
        for ( size_t x = 0; x < w; ++x ) {
            const uint16_t a = actual[y * s + x];
            const uint16_t e = expected[y * w + x];

            if ( a != e ) {
                std::fprintf( stderr, "RGB565 mismatch at (%zu,%zu): expected 0x%04X, got 0x%04X\n", x, y,
                    static_cast<unsigned>( e ), static_cast<unsigned>( a ) );
                return false;
            }
        }
    }

    return true;
}

template <size_t N>
bool matches_rgb565( const uint16_t* actual, size_t actual_count, int width, int height, int stride,
    const uint16_t ( &expected )[N] ) {
    return matches_rgb565( actual, actual_count, width, height, stride, expected, N );
}

} // namespace graphics_test
