//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - color
//

#pragma once
// Includes
#include <stdint.h>

namespace pocketos {
// Integer RGB565 interpolation, preserving the original Silk rounding.
inline uint16_t mix565( uint16_t a, uint16_t b, uint8_t n ) {
    const int ar = ( a >> 11 ) & 31, ag = ( a >> 5 ) & 63, ab = a & 31;
    const int br = ( b >> 11 ) & 31, bg = ( b >> 5 ) & 63, bb = b & 31;

    return (uint16_t)( ( ( ( ar * ( 255 - n ) + br * n ) / 255 ) << 11 ) |
        ( ( ( ag * ( 255 - n ) + bg * n ) / 255 ) << 5 ) | ( ( ab * ( 255 - n ) + bb * n ) / 255 ) );
}
} // namespace pocketos
