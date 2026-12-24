//
//   #### ####   ###  ####  #   # #####  ####  ####
//  #     #   # #   # #   # #   #   #   #     #
//  #  ## ####  ##### ####  #####   #   #      ###
//  #   # #  #  #   # #     #   #   #   #         #
//   #### #   # #   # #     #   # #####  #### ####
//
//  PocketOS - graphics - rgb565 span
//

#pragma once
// Includes
#include <stddef.h>
#include <stdint.h>

namespace pocketos_graphics {
// Native-endian RGB565 pattern writer. A short scalar prefix/tail permits
// odd pixel counts and odd row strides; memcpy avoids aliasing violations.
inline void fill_rgb565_pattern( uint16_t* dst, size_t count, uint16_t a, uint16_t b ) {
    if ( count == 0 ) return;

    if ( reinterpret_cast<uintptr_t>( dst ) & 3u ) {
        *dst++ = a;
        --count;

        const uint16_t t = a;
        a = b;
        b = t;
    }

    const uint16_t pair[2] = { a, b };
    uint32_t word;

    __builtin_memcpy( &word, pair, sizeof( word ) );

    auto* out = static_cast<uint16_t*>( __builtin_assume_aligned( dst, 4 ) );

    // A sky or a long span is mostly this loop: four pairs in one step.
    for ( ; count >= 8; count -= 8, out += 8 ) {
        __builtin_memcpy( out, &word, sizeof( word ) );
        __builtin_memcpy( out + 2, &word, sizeof( word ) );
        __builtin_memcpy( out + 4, &word, sizeof( word ) );
        __builtin_memcpy( out + 6, &word, sizeof( word ) );
    }

    for ( ; count >= 2; count -= 2, out += 2 )
        __builtin_memcpy( out, &word, sizeof( word ) );

    if ( count ) *out = a;
}
}
