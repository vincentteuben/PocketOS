//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - render quality cases
//

#pragma once
// Includes
#include "pocketos/render_quality.h"
#include "apps/launcher/vector_icons.h"

// Independently calculated 8x8 coverage counts, blended to RGB565 red.
TEST( Graphics_RastaCircleExactPixelsAndClip ) {
    PrimitiveFrame<5, 5> f;
    auto& g = f.graphics;
    constexpr uint16_t AXIS = 0x7800, CORNER = 0x1800;
    const uint16_t disk[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, CORNER, AXIS, CORNER, BLACK, BLACK,
        AXIS, RED, AXIS, BLACK, BLACK, CORNER, AXIS, CORNER, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

    g.fill_circle_aa( 2, 2, 1, RED );
    f.expect( disk );
    EXPECT_TRUE( g.damage().valid );
    EXPECT_EQ( g.damage().x, 1 );
    EXPECT_EQ( g.damage().y, 1 );
    EXPECT_EQ( g.damage().w, 3 );
    EXPECT_EQ( g.damage().h, 3 );
    f.reset();

    const uint16_t clipped[] = { RED, AXIS, BLACK, BLACK, BLACK, AXIS, CORNER, BLACK, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    g.fill_circle_aa( 0, 0, 1, RED );
    f.expect( clipped );
    EXPECT_EQ( g.damage().w, 2 );
    EXPECT_EQ( g.damage().h, 2 );
    g.fill_circle_aa( -100, 0, 1, RED );
    g.fill_circle_aa( 2, 2, -1, RED );
    f.expect( clipped );
    EXPECT_EQ( pocketos::render_quality::blend64( 0x001f, 0xf800, 32 ), 0x8010u );
    EXPECT_EQ( pocketos::render_quality::blend64( 0x001f, 0x07e0, 32 ), 0x0410u );
}

TEST( Graphics_RastaRoundedTileAndLineExactPixels ) {
    PrimitiveFrame<7, 7> f;
    auto& g = f.graphics;
    constexpr uint16_t EDGE = 0xc000, CORNER = 0x2800;
    const uint16_t rounded[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, CORNER, EDGE, RED,
        EDGE, CORNER, BLACK, BLACK, EDGE, RED, RED, RED, EDGE, BLACK, BLACK, RED, RED, RED, RED, RED, BLACK,
        BLACK, EDGE, RED, RED, RED, EDGE, BLACK, BLACK, CORNER, EDGE, RED, EDGE, CORNER, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK };

    g.round_rect_aa( 1, 1, 5, 5, 2, RED );
    f.expect( rounded );
    EXPECT_EQ( g.damage().x, 1 );
    EXPECT_EQ( g.damage().w, 5 );
    EXPECT_EQ( g.damage().h, 5 );
    f.reset();

    constexpr uint16_t CAP = 0xe000;
    const uint16_t stroke[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, CAP, RED, CAP, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

    g.line_aa( 1, 2, 3, 2, RED );
    f.expect( stroke );
    EXPECT_EQ( g.damage().x, 1 );
    EXPECT_EQ( g.damage().y, 2 );
    EXPECT_EQ( g.damage().w, 3 );
    EXPECT_EQ( g.damage().h, 1 );
    f.reset();
    g.line_aa( 3, 2, 1, 2, RED );
    f.expect( stroke );
}

TEST( Graphics_RastaAxisAlignedStrokeCapsClippingAndPoint ) {
    // Red channel: interior 31, 58/64 cap rounds to 28, 52/64 disk to 25.
    // These are independently counted from the 8x8 subpixel grid.
    PrimitiveFrame<5, 5> f;
    auto& g = f.graphics;
    constexpr uint16_t CAP = 0xe000, POINT = 0xc800;
    const uint16_t vertical[] = { BLACK, BLACK, RED, BLACK, BLACK, BLACK, BLACK, RED, BLACK, BLACK, BLACK,
        BLACK, CAP, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

    g.line_aa( 2, 2, 2, -1, RED );
    f.expect( vertical );
    EXPECT_EQ( g.damage().x, 2 );
    EXPECT_EQ( g.damage().y, 0 );
    EXPECT_EQ( g.damage().w, 1 );
    EXPECT_EQ( g.damage().h, 3 );
    f.reset();

    const uint16_t horizontal[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
        BLACK, CAP, RED, RED, RED, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    g.line_aa( 1, 2, 6, 2, RED );
    f.expect( horizontal );
    EXPECT_EQ( g.damage().x, 1 );
    EXPECT_EQ( g.damage().w, 4 );
    f.reset();

    const uint16_t point[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
        BLACK, POINT, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    g.line_aa( 2, 2, 2, 2, RED );
    f.expect( point );
    EXPECT_EQ( g.damage().w, 1 );
    EXPECT_EQ( g.damage().h, 1 );
}

TEST( Graphics_SmoothPolicyPreservesCompactPrimitives ) {
    PrimitiveFrame<48, 32> a, b;
    a.graphics.ui_round_rect( 1, 1, 16, 16, 4, BLUE );
    b.graphics.round_rect( 1, 1, 16, 16, 4, BLUE, true );
    a.graphics.ui_fill_circle( 30, 10, 6, GREEN );
    b.graphics.fill_circle( 30, 10, 6, GREEN );
    a.graphics.ui_line( 10, 18, 26, 27, RED );
    b.graphics.line( 10, 18, 26, 27, RED );

    for ( size_t i = 0; i < sizeof a.storage / sizeof *a.storage; ++i )
        EXPECT_EQ( a.storage[i], b.storage[i] );

    EXPECT_FALSE( pocketos::render_quality::ui_enabled( 319, 480 ) );
    EXPECT_TRUE( pocketos::render_quality::ui_enabled( 800, 480 ) );
    EXPECT_TRUE( pocketos::render_quality::ui_enabled( 1600, 960 ) );
}

TEST( Graphics_KehmraAdaptiveCurveIndependentEndpoints ) {
    using namespace pocketos::render_quality;
    Point ends[8]{};
    unsigned n = 0;
    const auto emit = [&]( Point a, Point b ) {
        if ( n ) {
            EXPECT_EQ( a.x, ends[n - 1].x );
            EXPECT_EQ( a.y, ends[n - 1].y );
        }
        if ( n < 8 ) ends[n++] = b;
    };

    quadratic( { 0, 0 }, { 1, 1 }, { 2, 0 }, emit );

    // Hand-calculated Bernstein endpoints at t=1/4,1/2,3/4,1.
    EXPECT_EQ( n, 4u );
    EXPECT_EQ( ends[0].x, 0.5f );
    EXPECT_EQ( ends[0].y, 0.375f );
    EXPECT_EQ( ends[1].x, 1.0f );
    EXPECT_EQ( ends[1].y, 0.5f );
    EXPECT_EQ( ends[2].x, 1.5f );
    EXPECT_EQ( ends[2].y, 0.375f );
    EXPECT_EQ( ends[3].x, 2.0f );
    EXPECT_EQ( ends[3].y, 0.0f );
    n = 0;
    cubic( { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, emit );
    EXPECT_EQ( n, 1u );
    EXPECT_EQ( ends[0].x, 3.0f );
    EXPECT_FALSE( flat( { 0, 0 }, { 1, 0 }, { 2, 0 } ) ); // finite chord, not infinite line
    n = 0;
    cubic( { 0, 0 }, { 0, 10000 }, { 10000, 10000 }, { 10000, 0 }, [&]( Point, Point ) { ++n; } );
    EXPECT_TRUE( n > 16 && n <= ( 1u << max_curve_depth ) );
}

TEST( Graphics_KehmraIconMaskCacheAndEdges ) {
    pocketos_launcher_icons::Raster mask;
    bool hit = false;

    EXPECT_TRUE( mask.render( "TIME", 62, &hit ) );
    EXPECT_FALSE( hit );

    unsigned empty = 0, partial = 0, solid = 0;
    uint8_t expected[62 * 62 / 2];

    for ( size_t i = 0; i < sizeof expected; ++i ) {
        expected[i] = mask.pixels[i];
        for ( unsigned shift : { 0u, 4u } ) {
            const unsigned v = ( mask.pixels[i] >> shift ) & 15u;
            if ( !v )
                ++empty;
            else if ( v == 15 )
                ++solid;
            else
                ++partial;
        }
    }

    EXPECT_TRUE( empty > 0 && partial > 0 && solid > 0 );
    EXPECT_TRUE( mask.render( "TIME", 62, &hit ) );
    EXPECT_TRUE( hit );
    EXPECT_TRUE( mask.render( "THEME", 62, &hit ) );
    EXPECT_FALSE( hit );
    EXPECT_TRUE( mask.render( "TIME", 62, &hit ) );
    EXPECT_FALSE( hit );

    for ( size_t i = 0; i < sizeof expected; ++i )
        EXPECT_EQ( mask.pixels[i], expected[i] );

    EXPECT_FALSE( mask.render( "TIME", pocketos_launcher_icons::max_size + 1 ) );
}

// Integration properties of the generated catalogue; raster rules themselves
// are verified by the independent exact fixtures above.
TEST( Graphics_ExtractedLauncherCatalogueRendersEverySymbol ) {
    using namespace pocketos_launcher_icons;
    Raster raster;
    constexpr size_t count = sizeof( paths ) / sizeof( paths[0] );

    EXPECT_EQ( count, 36u );

    for ( const int size : { 24, 31, 40 } ) {
        uint32_t signatures[count]{};
        size_t ordinal = 0;

        for ( const auto& entry : paths ) {
            EXPECT_TRUE( raster.render( entry.id, size ) );

            bool solid = false, partial = false, border_clear = true;
            uint32_t signature = 2166136261u;

            for ( int y = 0; y < size; ++y )
                for ( int x = 0; x < size; ++x ) {
                    const int i = y * size + x;
                    const unsigned alpha = ( raster.pixels[i / 2] >> ( ( i & 1 ) ? 0 : 4 ) ) & 15u;

                    solid |= alpha == 15;
                    partial |= alpha > 0 && alpha < 15;

                    if ( ( x == 0 || x == size - 1 || y == 0 || y == size - 1 ) && alpha )
                        border_clear = false;

                    signature = ( signature ^ alpha ) * 16777619u;
                }

            EXPECT_TRUE( solid && partial && border_clear );

            for ( size_t i = 0; i < ordinal; ++i )
                EXPECT_TRUE( signatures[i] != signature );

            signatures[ordinal++] = signature;
        }
    }
}

#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
TEST( Graphics_UnchangedFrontSceneSkipsAlternatingPageWithoutTouchingPixels ) {
    using namespace pocketos;
    constexpr int W = 3, H = 2, N = W * H;
    uint16_t a[] = { 0xA55A, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, 0x5AA5 };
    uint16_t b[] = { 0xA55A, BLUE, BLUE, BLUE, BLUE, BLUE, BLUE, 0x5AA5 };
    const uint16_t key[] = { 17, 42 }, changed[] = { 17, 43 };
    const uint16_t original[] = { RED, BLACK, BLACK, BLACK, BLACK, GREEN };
    const uint16_t untouched[] = { BLUE, BLUE, BLUE, BLUE, BLUE, BLUE };
    const uint16_t next[] = { RED, BLACK, BLACK, BLACK, WHITE, GREEN };
    Graphics g;

    g.attach( a + 1, N, W, H );
    g.begin_frame();
    g.clear( BLACK );
    g.pixel( 0, 0, RED );
    g.pixel( 2, 1, GREEN );
    g.remember_region( 0, 0, W, H, key, sizeof( key ) );
    g.attach_next( b + 1, N );
    g.begin_frame();

    uint16_t old[2]{};
    EXPECT_TRUE( g.clear_retaining_prefix( 0, 0, W, H, BLACK, key, sizeof( key ), sizeof( key[0] ), old ) );
    EXPECT_EQ( old[0], 17 );
    EXPECT_EQ( old[1], 42 );
    EXPECT_FALSE( g.damage().valid );
    EXPECT_TRUE(
        graphics_test::matches_rgb565( static_cast<const Graphics&>( g ).pixels(), N, W, H, W, original ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, N, W, H, W, untouched ) );
    g.remember_region( 0, 0, W, H, key, sizeof( key ) ); // no false back-page claim
    g.begin_frame();
    EXPECT_FALSE(
        g.clear_retaining_prefix( 0, 0, W, H, BLACK, changed, sizeof( changed ), sizeof( key[0] ), old ) );
    g.pixel( 1, 1, WHITE ); // real edit restores read-only front first
    EXPECT_TRUE( g.damage().valid );
    EXPECT_EQ( g.damage().x, 1 );
    EXPECT_EQ( g.damage().y, 1 );
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, N, W, H, W, next ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, N, W, H, W, original ) );
    EXPECT_EQ( a[0], 0xA55A );
    EXPECT_EQ( b[0], 0xA55A );
    EXPECT_EQ( a[N + 1], 0x5AA5 );
    EXPECT_EQ( b[N + 1], 0x5AA5 );
}

TEST( Graphics_RetainedOpaqueRegionAlternatesPagesAndRejectsDamage ) {
    using namespace pocketos;
    constexpr int W = 5, H = 4, N = W * H;
    uint16_t a[N + 2]{}, b[N + 2]{};

    a[0] = b[0] = 0xA55A;
    a[N + 1] = b[N + 1] = 0x5AA5;

    const uint16_t key[] = { 17, 42 }, changed[] = { 17, 43 };
    const uint16_t expected[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, RED, GREEN, BLUE, BLACK, BLACK,
        WHITE, 0x1234, RED, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    Graphics g;

    g.attach( a + 1, N, W, H );

    auto draw = [&] {
        g.clear( BLACK );
        g.pixel( 1, 1, RED );
        g.pixel( 2, 1, GREEN );
        g.pixel( 3, 1, BLUE );
        g.pixel( 1, 2, WHITE );
        g.pixel( 2, 2, 0x1234 );
        g.pixel( 3, 2, RED );
        g.remember_region( 1, 1, 3, 2, key, sizeof( key ) );
        g.pixel( 0, 0, GREEN ); // overlays outside the opaque region are fine
        EXPECT_TRUE( g.present_pixels() != nullptr ); // presentation does not mutate it
    };
    draw();
    g.attach_next( b + 1, N );
    EXPECT_FALSE( g.clear_retaining( 1, 1, 3, 2, BLACK, key, sizeof( key ) ) );
    draw();
    g.attach_next( a + 1, N );
    EXPECT_FALSE( g.clear_retaining( 1, 1, 3, 2, BLACK, changed, sizeof( changed ) ) );
    EXPECT_TRUE( g.clear_retaining( 1, 1, 3, 2, BLACK, key, sizeof( key ) ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, N, W, H, W, expected ) );
    EXPECT_EQ( b[1], GREEN ); // active front unchanged
    EXPECT_EQ( g.damage().w, W );
    EXPECT_EQ( g.damage().h, H );
    g.pixel( 2, 2, BLUE ); // overlay intersects the region
    g.attach_next( b + 1, N );
    EXPECT_TRUE( g.clear_retaining( 1, 1, 3, 2, BLACK, key, sizeof( key ) ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, N, W, H, W, expected ) );
    g.attach_next( a + 1, N );
    EXPECT_FALSE( g.clear_retaining( 1, 1, 3, 2, BLACK, key, sizeof( key ) ) );
    draw();
    g.pixels()[0] = WHITE; // mutable access cannot promise retention
    EXPECT_FALSE( g.clear_retaining( 1, 1, 3, 2, BLACK, key, sizeof( key ) ) );
    draw();
    g.attach( a + 1, N, W, H ); // explicit attach/orientation invalidates
    EXPECT_FALSE( g.clear_retaining( 1, 1, 3, 2, BLACK, key, sizeof( key ) ) );
    EXPECT_EQ( a[0], 0xA55A );
    EXPECT_EQ( b[0], 0xA55A );
    EXPECT_EQ( a[N + 1], 0x5AA5 );
    EXPECT_EQ( b[N + 1], 0x5AA5 );
}

TEST( GUI_FlatGraphRunsMatchSegmentedRaster ) {
    using namespace pocketos;
    TestPlatformState st;
    auto os = make_os( st );
    constexpr int W = 90, H = 72, N = W * H;
    uint16_t actual[N]{}, reference[N]{};
    auto& g = os->state_->graphics;
    const float values[] = { 0.0f, 1.0f, 1.0f, 1.0f, 0.5f, 0.5f, 0.0f, 0.0f };
    constexpr int count = sizeof( values ) / sizeof( values[0] ), x = 3, y = 4, w = 84, h = 62;

    g.attach( actual, N, W, H );
    g.clear( BLACK );
    gui_line_graph( *os, x, y, w, h, values, count, GREEN );
    g.attach( reference, N, W, H );
    g.clear( BLACK );
    gui_panel( *os, x, y, w, h, 18, false );

    uint16_t palette[71];

    for ( int i = 0; i < 71; ++i )
        palette[i] = mix565( os->theme_color( ThemeBackgroundHigh ), GREEN, uint8_t( i ) );

    // Independent segmentation intentionally does not merge equal runs.
    for ( int i = 1; i < count; ++i ) {
        const int x0 = x + 10 + ( i - 1 ) * ( w - 20 ) / ( count - 1 ),
                  x1 = x + 10 + i * ( w - 20 ) / ( count - 1 );
        const int y0 = y + h - 10 - int( values[i - 1] * ( h - 20 ) ),
                  y1 = y + h - 10 - int( values[i] * ( h - 20 ) );

        g.graph_gradient( x0, y0, x1, y1, y + h - 9, palette );
        g.line( x0, y0, x1, y1, GREEN );
    }

    EXPECT_TRUE( graphics_test::matches_rgb565( actual, N, W, H, W, reference ) );
}
#endif

#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
TEST( Graphics_GraphDeltaSharedEndpointExactPixels ) {
    using namespace pocketos;
    PrimitiveFrame<5, 6> f;
    auto& g = f.graphics;

    // The second segment's gradient overwrites the first segment's line at
    // (2,3), while the second line covers (3,3). Clear only the vanished crest.
    const uint16_t old_frame[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLUE, BLUE, BLUE, BLACK, BLACK,
        BLUE, BLUE, BLUE, BLACK, BLACK, BLUE, BLUE, BLUE, BLACK, BLACK, GREEN, GREEN, GREEN, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK };
    const uint16_t next_frame[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLUE, BLUE, BLUE, BLACK, BLACK,
        BLUE, GREEN, BLUE, BLACK, BLACK, BLUE, RED, GREEN, BLACK, BLACK, GREEN, BLUE, GREEN, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK };

    memcpy( g.pixels(), old_frame, sizeof( old_frame ) );
    g.begin_frame();

    const uint16_t a[] = { 0, 0, 0 }, b[] = { 0, 2, 0 };
    uint16_t palette[71]{};

    palette[35] = RED;
    g.update_graph_delta( 1, 3, 4, a, b, 3, BLUE, GREEN, palette );
    f.expect( next_frame );
    EXPECT_EQ( g.graph_delta_updates(), 1u );
    EXPECT_EQ( g.graph_delta_pixels(), 4u );
    EXPECT_EQ( g.damage().x, 2 );
    EXPECT_EQ( g.damage().y, 2 );
    EXPECT_EQ( g.damage().w, 2 );
    EXPECT_EQ( g.damage().h, 3 );
    g.begin_frame();
    g.update_graph_delta( 1, 3, 4, b, b, 3, BLUE, GREEN, palette );
    EXPECT_FALSE( g.damage().valid );
    EXPECT_EQ( g.graph_delta_updates(), 1u );
    g.update_graph_delta( 1, 3, 4, b, a, 3, BLUE, GREEN, palette );
    f.expect( old_frame );
    EXPECT_EQ( g.graph_delta_pixels(), 8u );
}

TEST( GUI_GraphDeltaNativePagesMatchCompleteRaster ) {
    using namespace pocketos;
    TestPlatformState sa, sb;
    auto os = make_os( sa ), ref = make_os( sb );
    constexpr int W = 720, H = 1280, x = 18, y = 194, w = W - 36, h = H - 214, count = 48;
    const size_t n = size_t( W ) * H;
    std::vector<uint16_t> a( n + 2 ), b( n + 2 ), full( n );

    a.front() = b.front() = 0xA55A;
    a.back() = b.back() = 0x5AA5;

    auto& g = os->state_->graphics;
    auto& rg = ref->state_->graphics;
    float values[count];

    for ( int i = 0; i < count; ++i )
        values[i] = i % 5 == 0 ? .15f : i % 3 == 0 ? .81f : 1.f;

    auto complete = [&]( PocketOS& target ) {
        gui_page( target, "VIDEO", "DRIVER" );
        gui_line_graph( target, x, y, w, h, values, count, GREEN );
    };
    g.attach( a.data() + 1, n, W, H );
    complete( *os );
    gui_remember_line_graph( *os, x, y, w, h, values, count, GREEN );
    g.attach_next( b.data() + 1, n );
    EXPECT_FALSE( gui_retain_line_graph( *os, x, y, w, h, values, count, GREEN ) );
    complete( *os );
    gui_remember_line_graph( *os, x, y, w, h, values, count, GREEN );

    const auto old_b = b;

    // Only one sample changes: far fewer pixels than a complete graph.
    values[22] = .91f;
    g.attach_next( a.data() + 1, n );
    EXPECT_TRUE( gui_retain_line_graph( *os, x, y, w, h, values, count, GREEN ) );
    gui_page_header( *os, "VIDEO", "DRIVER" );
    rg.attach( full.data(), n, W, H );
    complete( *ref );
    EXPECT_TRUE( graphics_test::matches_rgb565( a.data() + 1, n, W, H, W, full.data(), n ) );
    EXPECT_TRUE( b == old_b );
    EXPECT_EQ( g.graph_delta_updates(), 1u );
    EXPECT_TRUE( g.graph_delta_pixels() > 0u );
    EXPECT_TRUE( g.graph_delta_pixels() < n / 10 );

    // Rotate a rolling history by one position, mix steep/flat segments.
    for ( int pass = 0; pass < 5; ++pass ) {
        for ( int i = 0; i < count - 1; ++i )
            values[i] = values[i + 1];

        values[count - 1] = pass % 2 == 0 ? 0.f : .97f;

        auto& next = pass % 2 == 0 ? b : a;
        auto& front = pass % 2 == 0 ? a : b;
        const auto immutable = front;

        g.attach_next( next.data() + 1, n );
        EXPECT_TRUE( gui_retain_line_graph( *os, x, y, w, h, values, count, GREEN ) );
        gui_page_header( *os, "VIDEO", "DRIVER" );
        rg.attach( full.data(), n, W, H );
        complete( *ref );
        EXPECT_TRUE( graphics_test::matches_rgb565( next.data() + 1, n, W, H, W, full.data(), n ) );
        EXPECT_TRUE( front == immutable );
    }

    EXPECT_EQ( g.graph_delta_updates(), 6u );

    // Anything over the graph (including a modal/toast) forces full redraw.
    g.fill_rect( x + 30, y + 30, 10, 10, RED );
    EXPECT_FALSE( gui_retain_line_graph( *os, x, y, w, h, values, count, GREEN ) );
    EXPECT_EQ( a.front(), 0xA55A );
    EXPECT_EQ( b.front(), 0xA55A );
    EXPECT_EQ( a.back(), 0x5AA5 );
    EXPECT_EQ( b.back(), 0x5AA5 );
}
#endif
