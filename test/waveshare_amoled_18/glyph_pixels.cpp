//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - waveshare amoled 18 - glyph pixels
//

// Build twice: caches OFF and ON. Compare exact RGB565 output and damage.
// Includes
#include "pocketos/internal.h"
#include <cassert>
#include <cstdio>
#include <vector>

namespace {
constexpr int cw = 18, ch = 32, columns = 16, rows = 6;
uint8_t atlas_a[cw * ch * columns * rows], atlas_b[sizeof atlas_a];
uint8_t advances[columns * rows];
const PocketOSSurface sa{ PocketOSSurfaceFormat::Mask8Bpp, cw* columns, ch* rows, sizeof atlas_a, atlas_a };
const PocketOSSurface sb{ PocketOSSurfaceFormat::Mask8Bpp, cw* columns, ch* rows, sizeof atlas_b, atlas_b };
const PocketOSFont fa{ 32, 127, columns, rows, cw, ch, advances, &sa };
const PocketOSFont fb{ 32, 127, columns, rows, cw, ch, advances, &sb };
}


PocketOSTextStyle pocket_os_text_style( PocketOSTextSize s ) {
    return { s == PocketOSTextSize::Small ? &fb : &fa, 1 };
}

int main() {
    for ( size_t i = 0; i < sizeof atlas_a; ++i ) {
        atlas_a[i] = uint8_t( ( i * 47 + i / 13 * 19 ) % 256 );
        atlas_b[i] = uint8_t( ( i * 23 + i / 11 * 41 ) % 256 );
    }

    for ( unsigned i = 0; i < sizeof advances; ++i )
        advances[i] = uint8_t( 9 + i % 9 );

    constexpr int width = 368, height = 104;
    std::vector<uint16_t> pixels( width * height );
    pocketos::Graphics g;

    g.attach( pixels.data(), pixels.size(), width, height );

    for ( int repeat = 0; repeat < 3; ++repeat ) {
        for ( int h : { 12, 16, 24, 32, 40, 16 } ) {
            for ( auto size : { PocketOSTextSize::Normal, PocketOSTextSize::Small } ) {
                g.clear( repeat == 0 ? 0xffff : 0x295a );
                g.begin_frame();

                // Repeated glyphs, clipped pixels, cache collisions, different
                // fonts, foreground/background colors and heights beyond cache.
                g.text_at_height( -3, -2, size, h, 0x1234, "Core Video Input Apps" );
                g.text_at_height( 2, h, size, h, 0xabcd, "Core Video Input Apps" );
                g.text_at_height( 10, 2 * h, size, h, 0x0ff0, "A!a?z\nPocketOS" );

                const auto d = g.damage();
                assert( d.valid );

                const int meta[] = { d.x, d.y, d.w, d.h, int( d.valid ) };
                assert( fwrite( meta, sizeof( int ), 5, stdout ) == 5 );
                assert( fwrite( pixels.data(), sizeof( uint16_t ), pixels.size(), stdout ) == pixels.size() );
            }
        }
    }
}
