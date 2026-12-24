//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - time display
//

// Includes
#include "apps/time/display.h"
#include "graphics_fixture.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>
#include <cstring>
#include <utility>

static std::vector<uint16_t> frame( int w, int h, const char* t, bool dark ) {
    std::vector<uint16_t> pixels( size_t( w ) * h, dark ? 0 : 0xffff );
    pocketos_time::render( w, h, t, [&]( int x, int y, int n, unsigned a ) {
        assert( x >= 0 && y >= 0 && x + n <= w && y < h && n > 0 && a > 0 && a <= 255 );
        for ( int k = 0; k < n; ++k )
            pixels[size_t( y ) * w + x + k] = pocketos_time::color( dark, a );
    } );
    return pixels;
}

// An independently specified tiny fallback clock: four rectangular dashes
// and two colon dots. At 11x3, horizontal fit is 90% (9.9 pixels), and the
// dashes cover two of four vertical samples. The fractional edge coverage
// gives the RGB565 values below; the two colon dots use the pinned outline.
// Every background pixel is part of the oracle, in both themes.
static void test_fallback_frame() {
    constexpr uint16_t B = 0x0000, W = 0xffff;
    constexpr uint16_t expected_dark[] = { B, B, B, B, B, 0x7bcf, B, B, B, B, B, 0x39c7, 0x630c, B, 0x7bcf,
        0x2104, B, 0x2104, 0x7bcf, B, 0x630c, 0x39c7, B, B, B, B, B, 0x7bcf, B, B, B, B, B };
    constexpr uint16_t expected_light[] = { W, W, W, W, W, 0x8430, W, W, W, W, W, 0xc638, 0x9cf3, W, 0x8430,
        0xdefb, W, 0xdefb, 0x8430, W, 0x9cf3, 0xc638, W, W, W, W, W, 0x8430, W, W, W, W, W };
    const auto dark = frame( 11, 3, "--:--", true );
    const auto light = frame( 11, 3, "24:99", false );

    assert( graphics_test::matches_rgb565( dark.data(), dark.size(), 11, 3, 11, expected_dark ) );
    assert( graphics_test::matches_rgb565( light.data(), light.size(), 11, 3, 11, expected_light ) );
}

// The plain definition of the clock face, as the reference for the indexed
// renderer: every sample scans the whole outline, and every pixel of a span
// adds its own coverage. It is slow and it is the same picture, so the two
// must agree on every pixel of every glyph.
static std::vector<uint16_t> reference_frame( int w, int h, const char* text, bool dark ) {
    using namespace pocketos_time;
    using namespace pocketos_clock_font;
    std::vector<uint16_t> pixels( size_t( w ) * h, dark ? 0 : 0xffff );
    const Layout l = layout( w, h, text );

    for ( const auto& shape : l.shapes ) {
        const float origin = l.x + shape.x * l.scale;
        int left = int( origin + shape.box.left * l.scale ),
            right = int( origin + shape.box.right * l.scale + 1 );
        int top = int( l.y + shape.box.top * l.scale ), bottom = int( l.y + shape.box.bottom * l.scale + 1 );

        if ( left < 0 ) left = 0;
        if ( top < 0 ) top = 0;
        if ( right > w ) right = w;
        if ( bottom > h ) bottom = h;

        const auto g = glyphs[shape.index];

        for ( int y = top; y < bottom; ++y ) {
            std::vector<unsigned> alpha( size_t( w ), 0 );

            for ( int sy = 0; sy < 4; ++sy ) {
                Span spans[max_spans];
                int count = 0;

                for ( int offset = -weight; offset <= weight; offset += weight ) {
                    const float yy = ( y + ( sy + 0.5f ) / 4 - l.y ) / l.scale + offset - shape.y;
                    std::vector<std::pair<float, int>> hits;

                    for ( unsigned j = 1; j < g.count; ++j ) {
                        const auto a = points[g.first + j - 1], b = points[g.first + j];
                        if ( b.move || a.y == b.y ) continue;
                        if ( !( ( a.y <= yy && b.y > yy ) || ( b.y <= yy && a.y > yy ) ) ) continue;
                        hits.push_back(
                            { a.x + ( yy - a.y ) * ( b.x - a.x ) / ( b.y - a.y ), b.y > a.y ? 1 : -1 } );
                    }

                    std::stable_sort( hits.begin(), hits.end(),
                        []( const auto& p, const auto& q ) { return p.first < q.first; } );

                    int winding = 0;

                    for ( size_t k = 0; k + 1 < hits.size(); ++k ) {
                        winding += hits[k].second;
                        if ( winding )
                            insert_span( spans, count,
                                { origin + ( hits[k].first - weight ) * l.scale,
                                    origin + ( hits[k + 1].first + weight ) * l.scale } );
                    }
                }

                for ( int j = 0; j < count; ++j )
                    for ( int x = left; x < right; ++x ) {
                        const float a = spans[j].left > x ? spans[j].left : float( x );
                        const float b = spans[j].right < x + 1 ? spans[j].right : float( x + 1 );
                        if ( b > a ) alpha[size_t( x )] += unsigned( ( b - a ) * 255 + 0.5f );
                    }
            }

            for ( int x = left; x < right; ++x ) {
                const unsigned a = ( alpha[size_t( x )] + 2 ) / 4;
                if ( a ) pixels[size_t( y ) * w + x] = color( dark, a > 255 ? 255 : a );
            }
        }
    }

    return pixels;
}

static void test_indexed_outline_matches_reference() {
    // Together these times draw all twelve glyphs. The sizes run from a
    // watch face to the Tab5 panel, where one glyph spans several chunks
    // of the coverage buffer in neither, one or both directions.
    const int sizes[][2] = {
        { 11, 3 }, { 64, 32 }, { 135, 240 }, { 368, 448 }, { 800, 480 }, { 720, 1280 }, { 1920, 240 } };
    const char* times[] = { "01:23", "04:56", "17:38", "19:59", "--:--" };

    for ( const auto& sz : sizes )
        for ( const auto* t : times ) {
            const auto expected = reference_frame( sz[0], sz[1], t, true );
            const auto actual = frame( sz[0], sz[1], t, true );

            assert( graphics_test::matches_rgb565(
                actual.data(), actual.size(), sz[0], sz[1], sz[0], expected.data(), expected.size() ) );
        }
}

// The index is why a sample is cheap: it may only ever offer a few edges.
// '8' has 294 edges; without the index every one is tested for every sample.
static void test_edge_index_work_limit() {
    using namespace pocketos_time;

    for ( int i = 0; i < 12; ++i ) {
        const EdgeIndex outline( i );
        assert( outline.first[0] == 0 && outline.first[bands] == edge_index_entries( i ) );
        assert( outline.first[bands] <= max_edge_index_entries );

        for ( int b = 0; b < bands; ++b ) {
            assert( outline.first[b] <= outline.first[b + 1] );
            assert( outline.first[b + 1] - outline.first[b] <= 24 );

            // Outline order inside a band keeps equal crossings in their old order.
            for ( int k = outline.first[b] + 1; k < outline.first[b + 1]; ++k )
                assert( outline.edges[k - 1] < outline.edges[k] );
        }
    }

    assert( sizeof( EdgeIndex ) <= 1280 );
}

int main() {
    using namespace pocketos_time;
    test_fallback_frame();
    test_indexed_outline_matches_reference();
    test_edge_index_work_limit();
    assert( color( true, 128 ) == 0x8410 && color( false, 128 ) == 0x7bef );
    assert( valid_time( "00:00" ) && valid_time( "23:59" ) && valid_time( "12:48" ) );
    assert( !valid_time( nullptr ) && !valid_time( "" ) && !valid_time( "1" ) && !valid_time( "12:48:00" ) );
    assert( !valid_time( "24:00" ) && !valid_time( "12:60" ) && !valid_time( "1x:11" ) );
    assert( color( false, 0 ) == 0xffff && color( true, 0 ) == 0 && color( false, 255 ) == 0 &&
        color( true, 255 ) == 0xffff );

    const int sizes[][2] = { { 64, 32 }, { 128, 64 }, { 240, 135 }, { 320, 240 }, { 368, 448 }, { 448, 368 },
        { 720, 1280 }, { 800, 480 }, { 1280, 720 }, { 1920, 1080 }, { 2560, 1440 }, { 1920, 240 } };
    const char* times[] = { "00:00", "01:11", "07:37", "12:48", "23:59" };

    for ( const auto& sz : sizes ) {
        const int w = sz[0], h = sz[1];
        for ( const auto* t : times ) {
            const auto black = frame( w, h, t, true );
            const auto white = frame( w, h, t, false );
            int minx = w, miny = h, maxx = -1, maxy = -1;
            unsigned opaque = 0, partial = 0;

            for ( int y = 0; y < h; ++y )
                for ( int x = 0; x < w; ++x ) {
                    const auto p = black[size_t( y ) * w + x];
                    assert( uint16_t( p ^ 0xffff ) == white[size_t( y ) * w + x] );
                    if ( !p ) continue;

                    if ( p == 0xffff )
                        ++opaque;
                    else
                        ++partial;

                    if ( x < minx ) minx = x;
                    if ( x > maxx ) maxx = x;
                    if ( y < miny ) miny = y;
                    if ( y > maxy ) maxy = y;
                }

            assert( opaque && partial && minx > 0 && miny > 0 && maxx < w - 1 && maxy < h - 1 );
            assert( minx - ( w - 1 - maxx ) <= 2 && ( w - 1 - maxx ) - minx <= 2 );
            assert( miny - ( h - 1 - maxy ) <= 2 && ( h - 1 - maxy ) - miny <= 2 );

            const int ink_w = maxx - minx + 1, ink_h = maxy - miny + 1;

            // Ultra-wide profiles are height-limited; all others fill 90%.
            assert( ink_w <= w * 0.92f + 2 && ink_h <= h * 0.92f + 2 );
            assert( ink_w >= w * 0.88f - 2 || ink_h >= h * 0.88f - 2 );
        }
    }

    assert( frame( 368, 448, "12:48", true ) != frame( 368, 448, "12:49", true ) );
    assert( frame( 368, 448, "--:--", true ) == frame( 368, 448, "24:99", true ) );
    std::puts(
        "Time display: themes, ink centering, fitting, 12 resolutions, minute changes, reference parity and edge index PASS" );
}
