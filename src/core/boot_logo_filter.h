//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - boot logo filter
//

#pragma once

// Includes
#include "pocketos/internal.h"
#if defined( POCKETOS_COMPACT_BOOT_LOGO )
#include "resources/images/pocketos_boot_logo_compact_rle.h"
#else
#include "resources/images/pocketos_boot_logo_rle.h"
#endif

namespace pocketos {
namespace boot_logo {

#if defined( POCKETOS_COMPACT_BOOT_LOGO )
using namespace boot_logo_compact;
#endif

// Optional deterministic work counters; timing is deliberately not a test gate.
struct FilterWork {
    size_t decoded_pixels = 0;
    size_t destination_samples = 0;
};

inline constexpr size_t filter_scratch_bytes = 2 * WIDTH;

// The source asset is a palette-indexed RLE wordmark with transparent index
// zero. Decode only a pair of source rows, never an RGBA framebuffer.
// Keep native-size/downscaled RLE rendering and the boot animation unchanged.
inline bool draw_filtered( Graphics& graphics, const uint16_t* runs, size_t run_count, int source_width,
    int source_height, int left, int top, int draw_width, int draw_height, const uint16_t ( &colors )[16],
    FilterWork* work = nullptr ) {
    if ( work ) *work = {};

    if ( !graphics.ready() || !runs || source_width < 1 || source_width > WIDTH || source_height < 1 ||
        source_height > HEIGHT || draw_width < 1 || draw_height < 1 )
        return false;

    // Reject malformed runs before touching the destination.
    const size_t count = size_t( source_width ) * size_t( source_height );
    size_t total = 0;

    for ( size_t i = 0; i < run_count; ++i ) {
        const size_t length = runs[i] >> 4;
        if ( !length || length > count - total ) return false;
        total += length;
    }

    if ( total != count ) return false;

    const int64_t right = int64_t( left ) + draw_width;
    const int64_t bottom = int64_t( top ) + draw_height;

    if ( right <= 0 || bottom <= 0 || left >= graphics.width() || top >= graphics.height() ) return true;

    const int x0 = left > 0 ? left : 0;
    const int y0 = top > 0 ? top : 0;
    const int x1 = right < graphics.width() ? int( right ) : graphics.width();
    const int y1 = bottom < graphics.height() ? int( bottom ) : graphics.height();

    uint8_t rows[2][WIDTH];

    static_assert( sizeof rows == filter_scratch_bytes, "bounded source row cache" );

    unsigned rows_decoded = 0;
    size_t run = 0;
    unsigned remaining = 0;
    uint8_t palette_index = 0;
    const auto decode_row = [&]( uint8_t* row ) {
        ++rows_decoded;

        unsigned pos = 0;

        while ( pos < unsigned( source_width ) ) {
            if ( !remaining ) {
                const auto packed = runs[run++];
                remaining = packed >> 4;
                palette_index = packed & 15;
            }

            const unsigned width = unsigned( source_width ) - pos;
            const unsigned take = remaining < width ? remaining : width;

            for ( unsigned j = 0; j < take; ++j )
                row[pos++] = palette_index;

            remaining -= take;
        }
    };

    decode_row( rows[0] );
    if ( source_height > 1 ) decode_row( rows[1] );

    int current_row = 0;

    // Exact 8-bit centre-sampled interpolation from the Linux renderer.
    // The x-coordinate DDA avoids a division in every destination pixel.
    const uint64_t scale_x = uint64_t( source_width ) * 256u;
    const uint64_t first_x = ( uint64_t( int64_t( x0 ) - left ) * 256u + 128u ) * unsigned( source_width );
    const unsigned start_q = unsigned( first_x / unsigned( draw_width ) );
    const unsigned start_r = unsigned( first_x % unsigned( draw_width ) );
    const unsigned step_q = unsigned( scale_x / unsigned( draw_width ) );
    const unsigned step_r = unsigned( scale_x % unsigned( draw_width ) );

    int min_x = x1, min_y = y1, max_x = x0 - 1, max_y = y0 - 1;

    for ( int y = y0; y < y1; ++y ) {
        const int fy = clamp_int( int( ( uint64_t( int64_t( y ) - top ) * 256u + 128u ) *
                                      unsigned( source_height ) / unsigned( draw_height ) ) -
                128,
            0, ( source_height - 1 ) * 256 );
        const int ay = fy / 256;
        const int by = ay + 1 < source_height ? ay + 1 : ay;

        while ( current_row < ay ) {
            ++current_row;
            if ( current_row + 1 < source_height ) decode_row( rows[( current_row + 1 ) & 1] );
        }

        const uint8_t* upper_row = rows[ay & 1];
        const uint8_t* lower_row = rows[by & 1];
        auto* pixel = graphics.pixels() + size_t( y ) * graphics.stride() + x0;
        unsigned q = start_q, r = start_r;

        for ( int x = x0; x < x1; ++x, ++pixel ) {
            const int fx = clamp_int( int( q ) - 128, 0, ( source_width - 1 ) * 256 );
            q += step_q;
            r += step_r;

            if ( r >= unsigned( draw_width ) ) {
                r -= unsigned( draw_width );
                ++q;
            }

            const int ax = fx / 256;
            const int bx = ax + 1 < source_width ? ax + 1 : ax;
            const auto a = upper_row[ax], b = upper_row[bx];
            const auto c = lower_row[ax], d = lower_row[bx];

            if ( !( a | b | c | d ) ) continue;

            const uint16_t bg = *pixel;

            if ( a == b && b == c && c == d ) {
                *pixel = colors[a]; // opaque solid source interior
            } else {
                const uint8_t wx = uint8_t( fx % 256 ), wy = uint8_t( fy % 256 );
                const uint16_t upper = mix565( a ? colors[a] : bg, b ? colors[b] : bg, wx );
                const uint16_t lower = mix565( c ? colors[c] : bg, d ? colors[d] : bg, wx );

                *pixel = mix565( upper, lower, wy );
            }

            if ( x < min_x ) min_x = x;
            if ( x > max_x ) max_x = x;
            if ( y < min_y ) min_y = y;
            if ( y > max_y ) max_y = y;
        }
    }

    if ( work ) {
        work->decoded_pixels = size_t( rows_decoded ) * source_width;
        work->destination_samples = size_t( x1 - x0 ) * ( y1 - y0 );
    }

    if ( max_x >= min_x && max_y >= min_y )
        graphics.mark_damage( min_x, min_y, max_x - min_x + 1, max_y - min_y + 1 );

    return true;
}

} // namespace boot_logo
} // namespace pocketos
