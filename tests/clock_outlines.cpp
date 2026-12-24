//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - clock outlines
//

// Includes
#include "resources/fonts/clock_outlines.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
#include <cstring>
// The hyphen is a single rectangle in the pinned font outline. At height
// 8, its horizontal coverage is 217/255, 255/255, 14/255 across the first
// three pixels; one subscanline hits row 3 and two hit row 4. Specify the
// complete alpha mask, not a few opaque probes or a generated snapshot.
static void test_hyphen_mask( pocketos_clock_font::Cache& cache ) {
    constexpr uint8_t expected[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 54, 64, 4, 0, 0, 109, 128,
        7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    assert( pocketos_clock_font::advance( 11, 8 ) == 5 );

    const auto* mask = cache.get( 11, 8 );
    assert( mask && std::memcmp( mask, expected, sizeof expected ) == 0 );
    assert( cache.get( 0, 16 ) ); // Changing height invalidates the cached alpha.
    assert( !cache.valid[11] );
    mask = cache.get( 11, 8 );
    assert( mask && std::memcmp( mask, expected, sizeof expected ) == 0 );
}

int main() {
    using namespace pocketos_clock_font;
    static Cache cache;

    test_hyphen_mask( cache );
    assert( !cache.get( -1, 64 ) && !cache.get( 12, 64 ) && !cache.get( 0, 513 ) && !cache.get( 0, 0 ) );
    assert( supported( "06:30" ) && !supported( "abc" ) );

    for ( int h : { 64, 128, 256, 384, 512 } ) {
        for ( int i = 0; i < 12; ++i ) {
            const auto* p = cache.get( i, h );
            assert( p && cache.valid[i] );

            const int n = advance( i, h ) * h;
            unsigned opaque = 0, clear = 0, partial = 0;

            for ( int j = 0; j < n; ++j ) {
                opaque += p[j] == 255;
                clear += p[j] == 0;
                partial += p[j] > 0 && p[j] < 255;
            }

            assert( opaque && clear && partial );
            assert( cache.get( i, h ) == p );
        }
        assert( width( "06:30", h ) == 4 * advance( 0, h ) + advance( 10, h ) );
    }

    std::puts( "Clock outlines: coverage, bounds, metrics and cache PASS" );
}
