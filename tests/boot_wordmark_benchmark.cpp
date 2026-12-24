//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - boot wordmark benchmark
//

// Includes
#include "core/boot_logo_filter.h"
#include <chrono>
#include <vector>
#include <cstdio>
#include <cstdlib>
using namespace pocketos;

// Reference is the prior Linux implementation, kept outside the production source.
static void reference(
    Graphics& graphics, const boot_logo::Slice& slice, int left, int top, int dw, int dh ) {
    int sw = slice.right - slice.left, sh = boot_logo::HEIGHT;
    static uint8_t decoded[boot_logo::WIDTH * boot_logo::HEIGHT];
    size_t pos = 0, count = size_t( sw ) * sh;

    for ( size_t i = 0; i < slice.run_count && pos < count; ++i ) {
        auto run = slice.runs[i];
        for ( int j = 0; j < ( run >> 4 ) && pos < count; ++j )
            decoded[pos++] = run & 15;
    }

    int x0 = clamp_int( left, 0, graphics.width() ), x1 = clamp_int( left + dw, 0, graphics.width() );
    int y0 = clamp_int( top, 0, graphics.height() ), y1 = clamp_int( top + dh, 0, graphics.height() );

    for ( int y = y0; y < y1; ++y ) {
        int fy = clamp_int( ( ( y - top ) * 256 + 128 ) * sh / dh - 128, 0, ( sh - 1 ) * 256 );
        int ay = fy / 256, by = clamp_int( ay + 1, 0, sh - 1 );

        for ( int x = x0; x < x1; ++x ) {
            int fx = clamp_int( ( ( x - left ) * 256 + 128 ) * sw / dw - 128, 0, ( sw - 1 ) * 256 );
            int ax = fx / 256, bx = clamp_int( ax + 1, 0, sw - 1 );
            const uint8_t a = decoded[ay * sw + ax], b = decoded[ay * sw + bx], c = decoded[by * sw + ax],
                          d = decoded[by * sw + bx];

            if ( !( a | b | c | d ) ) continue;

            const auto* colors = boot_logo::PALETTE;
            const uint16_t bg = graphics.pixels()[size_t( y ) * graphics.stride() + x];
            const uint16_t upper = mix565( a ? colors[a] : bg, b ? colors[b] : bg, uint8_t( fx % 256 ) );
            const uint16_t lower = mix565( c ? colors[c] : bg, d ? colors[d] : bg, uint8_t( fx % 256 ) );

            graphics.pixel( x, y, mix565( upper, lower, uint8_t( fy % 256 ) ) );
        }
    }
}

int main() {
    for ( int scale : { 125, 250 } ) {
        const int W = scale == 125 ? 800 : 1600, H = scale == 125 ? 480 : 960;
        std::vector<uint16_t> old( W * H ), now( W * H );
        Graphics g, h;

        g.attach( old.data(), old.size(), W, H );
        h.attach( now.data(), now.size(), W, H );

        const auto draw = [&]( Graphics& dst, bool filtered, int repeats ) {
            const auto start = std::chrono::steady_clock::now();

            for ( int i = 0; i < repeats; ++i ) {
                dst.clear( 0xf81f );
                dst.begin_frame();

                for ( auto& sl : boot_logo::SLICES ) {
                    int left = sl.left * scale / 100 - 5;
                    const int top = 20, dw = ( ( sl.right - sl.left ) * scale + 50 ) / 100,
                              dh = ( boot_logo::HEIGHT * scale + 50 ) / 100;

                    if ( filtered ) {
                        if ( !boot_logo::draw_filtered( dst, sl.runs, sl.run_count, sl.right - sl.left,
                                 boot_logo::HEIGHT, left, top, dw, dh, boot_logo::PALETTE ) )
                            abort();
                    } else
                        reference( dst, sl, left, top, dw, dh );
                }
            }

            return std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - start )
                       .count() /
                repeats;
        };
        draw( g, false, 1 );
        draw( h, true, 1 );

        if ( old != now ) {
            printf( "PARITY FAIL %d\n", scale );
            return 1;
        }

        const double a = draw( g, false, 150 ), b = draw( h, true, 150 );
        printf( "%dx%d parity PASS, reference %.3f ms / new %.3f ms (%.2fx)\n", W, H, a, b, a / b );
    }
}
