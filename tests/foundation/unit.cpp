//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - unit
//

// First recovery batch from PocketOS V1.1 RC1; assertions retained.
// Includes
#include "test.h"
#include "../graphics_fixture.h"
#include "../silk_input_cases.h"
#include "apps/list_state.h"
#include "apps/ipc_state.h"
#include "pocketos/internal.h"
#include "pocketos/app_file.h"
#include "abi/application.h"
#include "runtime/app_instance.h"
#include "runtime/application_abi.h"
#include "vm/vm.h"
#include "pocketos/gui.h"
#include "pocketos/display_profile.h"
#include "apps/time/display.h"
#include "pocketos/performance.h"
#include "platform/raith_null/host_png.h"
#include "platform/raith_null/audio_fill.h"
#include "apps/todo/model.h"
#include "apps/text/model.h"
#include "pocketos/calendar.h"
#include "apps/launcher/catalogue.h"
#include "apps/launcher/layout.h"
#include "platform/cardputer_adv/media.h"
#include "resources/images/crown_vector.h"
#include "silk/page_slide.h"
#include <algorithm>
#include "apps/system/layout.h"
#include "apps/registry/editor.h"
#include "apps/video/history.h"
#include "platform/tab5_native/tab5_logic.h"
#include "apps/domotica/scene_state.h"
#include <memory>
#include <string>
#include <vector>

TEST( CoreRegistry_ValueAndCapacity ) {
    using namespace pocketos;
    FixedRegistry<2> r;

    EXPECT_TRUE( r.set( "/a", PocketOSValue::integer( 7 ), 1 ) );
    EXPECT_TRUE( r.set( "/b", PocketOSValue::boolean( true ), 2 ) );
    EXPECT_FALSE( r.set( "/c", PocketOSValue::real( 3 ), 3 ) );
    EXPECT_FALSE( r.set( "/a", PocketOSValue::real( 7 ), 4 ) );
    EXPECT_EQ( r.get_int( "/a" ), 7 );
    EXPECT_EQ( r.rejected_writes(), 2u );
    EXPECT_TRUE( r.get_bool( "/b" ) );
    EXPECT_EQ( r.size(), 2u );
    EXPECT_STREQ( r.nth( 0 )->path, "/a" );
    EXPECT_TRUE( registry_hash( "abc" ) != 0 );
    EXPECT_TRUE( value_equal( PocketOSValue::integer( 1 ), PocketOSValue::integer( 1 ) ) );
    EXPECT_FALSE( value_equal( PocketOSValue::integer( 1 ), PocketOSValue::integer( 2 ) ) );
}


namespace {
constexpr uint16_t BLACK = 0x0000, WHITE = 0xFFFF, RED = 0xF800, GREEN = 0x07E0, BLUE = 0x001F;

// A fresh, tightly packed framebuffer with guard words on both sides. A full
// matrix (including untouched pixels) is the independent expected result.
template <int W, int H> struct PrimitiveFrame {
    uint16_t storage[W * H + 2]{};
    pocketos::Graphics graphics;

    PrimitiveFrame() {
        storage[0] = 0xA55A;
        storage[W * H + 1] = 0x5AA5;
        graphics.attach( storage + 1, W * H, W, H );
        EXPECT_TRUE( graphics.ready() );
        graphics.begin_frame();
    }

    void expect( const uint16_t ( &expected )[W * H] ) {
        EXPECT_TRUE( graphics_test::matches_rgb565( storage + 1, W * H, W, H, W, expected ) );
        EXPECT_EQ( storage[0], 0xA55A );
        EXPECT_EQ( storage[W * H + 1], 0x5AA5 );
    }

    void reset() {
        graphics.clear( BLACK );
        graphics.begin_frame();
    }
};
}


TEST( Graphics_ScanoutPagesDeferPreservationAndProtectFront ) {
    using namespace pocketos;

    // Small independent asymmetric frames. No writes into active scanout.
    uint16_t a[] = { 0xA55A, RED, GREEN, BLUE, WHITE, 0x1234, BLACK, 0x5AA5 };
    uint16_t b[] = { 0xA55A, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, 0x5AA5 };
    tab5::ScanoutPages pages;

    EXPECT_FALSE( pages.init( a + 1, a + 1 ) );
    EXPECT_TRUE( pages.init( a + 1, b + 1 ) );
    EXPECT_TRUE( pages.front() == a + 1 );
    EXPECT_TRUE( pages.writable() == b + 1 );

    Graphics g;
    g.attach( b + 1, 6, 3, 2 );
    g.clear( BLUE );
    EXPECT_FALSE( pages.submit( a + 1 ) );
    EXPECT_TRUE( pages.submit( b + 1 ) );
    EXPECT_TRUE( pages.writable() == nullptr );
    EXPECT_FALSE( pages.submit( b + 1 ) );
    EXPECT_TRUE( pages.complete() );
    EXPECT_FALSE( pages.complete() );
    g.attach_next( pages.writable(), 6 );

    // Const reads see the current scene, without modifying the new page.
    const uint16_t blue[] = { BLUE, BLUE, BLUE, BLUE, BLUE, BLUE };
    EXPECT_TRUE(
        graphics_test::matches_rgb565( static_cast<const Graphics&>( g ).pixels(), 6, 3, 2, 3, blue ) );

    const uint16_t original[] = { RED, GREEN, BLUE, WHITE, 0x1234, BLACK };
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, 6, 3, 2, 3, original ) );
    g.begin_frame();
    g.pixel( 1, 1, RED );

    const uint16_t partial[] = { BLUE, BLUE, BLUE, BLUE, RED, BLUE };
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, 6, 3, 2, 3, partial ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, 6, 3, 2, 3, blue ) );
    EXPECT_EQ( g.damage().x, 1 );
    EXPECT_EQ( g.damage().y, 1 );
    EXPECT_EQ( g.damage().w, 1 );
    EXPECT_EQ( g.damage().h, 1 );
    EXPECT_TRUE( pages.submit( a + 1 ) );
    EXPECT_TRUE( pages.complete() );
    g.attach_next( pages.writable(), 6 );
    g.begin_frame();
    g.clear( GREEN );

    const uint16_t green[] = { GREEN, GREEN, GREEN, GREEN, GREEN, GREEN };
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, 6, 3, 2, 3, green ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, 6, 3, 2, 3, partial ) );
    EXPECT_TRUE( pages.submit( b + 1 ) );
    pages.fault();
    EXPECT_FALSE( pages.complete() );
    EXPECT_TRUE( pages.writable() == nullptr );
    EXPECT_EQ( a[0], 0xA55A );
    EXPECT_EQ( a[7], 0x5AA5 );
    EXPECT_EQ( b[0], 0xA55A );
    EXPECT_EQ( b[7], 0x5AA5 );
}

TEST( Graphics_HomeSlidePreservesRGB565InPlaceAndOnUnpreservedPages ) {
    using namespace pocketos;
    constexpr uint16_t BG = 0x9ca6;
    uint16_t a[] = { 0xA55A, RED, GREEN, BLUE, WHITE, 0x1234, BLACK, 0xffe0, 0x07ff, 0xf81f, 0x2345, 0x4567,
        0x89ab, 0x5AA5 };
    uint16_t b[] = { 0xA55A, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x5AA5 };
    const uint16_t original[] = {
        RED, GREEN, BLUE, WHITE, 0x1234, BLACK, 0xffe0, 0x07ff, 0xf81f, 0x2345, 0x4567, 0x89ab };
    const uint16_t one[] = {
        WHITE, 0x1234, BLACK, 0xffe0, 0x07ff, 0xf81f, 0x2345, 0x4567, 0x89ab, BG, BG, BG };
    const uint16_t two[] = { 0xffe0, 0x07ff, 0xf81f, 0x2345, 0x4567, 0x89ab, BG, BG, BG, BG, BG, BG };
    const uint16_t three[] = { 0x2345, 0x4567, 0x89ab, BG, BG, BG, BG, BG, BG, BG, BG, BG };
    const uint16_t blank[] = { BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG };
    Graphics g;

    g.attach( a + 1, 12, 3, 4 );
    g.attach_next( b + 1, 12 );
    g.begin_frame();
    g.slide_up( 0, BG );
    EXPECT_FALSE( g.damage().valid );
    EXPECT_TRUE(
        graphics_test::matches_rgb565( static_cast<const Graphics&>( g ).pixels(), 12, 3, 4, 3, original ) );
    g.slide_up( 1, BG );
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, 12, 3, 4, 3, original ) ); // front not touched
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, 12, 3, 4, 3, one ) );
    EXPECT_EQ( g.damage().x, 0 );
    EXPECT_EQ( g.damage().y, 0 );
    EXPECT_EQ( g.damage().w, 3 );
    EXPECT_EQ( g.damage().h, 4 );
    g.attach_next( a + 1, 12 );
    g.begin_frame();
    g.slide_up( 1, BG );
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, 12, 3, 4, 3, one ) ); // new front fenced too
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, 12, 3, 4, 3, two ) );
    g.begin_frame();
    g.slide_up( 1, BG ); // same writable page; overlapping row copy
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, 12, 3, 4, 3, three ) );
    g.slide_up( 99, BG );
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, 12, 3, 4, 3, blank ) );
    EXPECT_EQ( a[0], 0xA55A );
    EXPECT_EQ( a[13], 0x5AA5 );
    EXPECT_EQ( b[0], 0xA55A );
    EXPECT_EQ( b[13], 0x5AA5 );
}

TEST( Graphics_CoveredLayerWritesNothingAndIsReplacedWhole ) {
    using namespace pocketos;
    constexpr int W = 8, H = 8, N = W * H;
    uint16_t a[N + 2], b[N + 2];

    for ( auto& pixel : a )
        pixel = RED;

    for ( auto& pixel : b )
        pixel = GREEN;

    a[0] = a[N + 1] = b[0] = b[N + 1] = 0xA55A;

    uint16_t red[N], green[N];

    for ( auto& pixel : red )
        pixel = RED;

    for ( auto& pixel : green )
        pixel = GREEN;

    // Every family of drawing calls, each of which paints when not covered.
    static const uint16_t art[] = { BLUE, BLUE, BLUE, BLUE };
    static const uint8_t mask[] = { 0xff };
    static const PocketOSSurface art_surface{ PocketOSSurfaceFormat::RGB565, 2, 2, sizeof art, art };
    static const PocketOSSurface mask_surface{ PocketOSSurfaceFormat::Mask1Bpp, 2, 2, sizeof mask, mask };
    static const PocketOSImage picture{ PocketOSImageType::RGB565, &art_surface };
    static const PocketOSImage stencil{ PocketOSImageType::Mask, &mask_surface };
    static uint16_t palette[71];

    for ( auto& color : palette )
        color = BLUE;

    using Draw = void ( * )( Graphics& );
    const Draw draws[] = { []( Graphics& g ) { g.clear( BLUE ); },
        []( Graphics& g ) { g.pixel( 1, 1, BLUE ); }, []( Graphics& g ) { g.line( 0, 0, 7, 5, BLUE ); },
        []( Graphics& g ) { g.graph_gradient( 1, 0, 3, 0, 6, palette ); },
        []( Graphics& g ) { g.rect( 1, 1, 4, 4, BLUE ); },
        []( Graphics& g ) { g.fill_rect( 1, 1, 4, 4, BLUE ); },
        []( Graphics& g ) { g.fill_rect( 0, 0, W, H, BLUE ); },
        []( Graphics& g ) { g.round_rect( 0, 0, 8, 8, 2, BLUE, true ); },
        []( Graphics& g ) { g.round_rect( 0, 0, 8, 8, 2, BLUE, false ); },
        []( Graphics& g ) { g.circle( 4, 4, 2, BLUE ); },
        []( Graphics& g ) { g.fill_circle( 4, 4, 2, BLUE ); },
        []( Graphics& g ) { g.round_rect_aa( 0, 0, 8, 8, 2, BLUE ); },
        []( Graphics& g ) { g.fill_circle_aa( 4, 4, 2, BLUE ); },
        []( Graphics& g ) { g.line_aa( 0, 0, 7, 5, BLUE ); },
        []( Graphics& g ) { g.triangle( 0, 0, 6, 1, 3, 6, BLUE ); },
        []( Graphics& g ) { g.fill_triangle( 0, 0, 6, 1, 3, 6, BLUE ); },
        []( Graphics& g ) { g.text_at_height( 0, 0, PocketOSTextSize::Small, 8, BLUE, "W" ); },
        []( Graphics& g ) {
            g.text( *pocket_os_text_style( PocketOSTextSize::Small ).font, 0, -4, 1, BLUE, "W" );
        },
        []( Graphics& g ) { g.image( picture, 1, 1, 1, BLUE ); },
        []( Graphics& g ) { g.image( stencil, 1, 1, 1, BLUE ); },
        []( Graphics& g ) { g.image_scaled( picture, 0, 0, 5, 5, BLUE ); },
        []( Graphics& g ) { g.image_colorkey( picture, 0, 0, 5, 5, BLACK ); },
        []( Graphics& g ) { g.slide_up( 1, BLUE ); }, []( Graphics& g ) { g.fade_to( BLUE, 128 ); } };

    for ( const auto draw : draws ) {
        Graphics g;
        g.attach( a + 1, N, W, H );
        g.begin_frame();
        g.cover();
        g.cover();
        EXPECT_TRUE( g.covered() );
        EXPECT_EQ( g.width(), W );
        EXPECT_EQ( g.height(), H );
        draw( g );
        EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, N, W, H, W, red ) );
        g.uncover();
        EXPECT_FALSE( g.covered() );
        draw( g ); // the same call does paint without the cover
        EXPECT_FALSE( std::equal( red, red + N, a + 1 ) );
        std::fill( a + 1, a + 1 + N, RED );
    }

    // Two pages: the displayed one is neither written nor copied in, because
    // the caller of uncover() replaces the frame. Without cover() a partial
    // draw does copy it.
    Graphics g;
    g.attach( a + 1, N, W, H );
    g.begin_frame();
    g.attach_next( b + 1, N );
    g.begin_frame();
    g.cover();
    g.fill_rect( 0, 0, 3, 3, BLUE );
    g.uncover();
    g.fill_rect( 0, 0, W / 2, H, WHITE );
    g.fill_rect( W / 2, 0, W - W / 2, H, BLACK );

    uint16_t halves[N];

    for ( int i = 0; i < N; ++i )
        halves[i] = i % W < W / 2 ? WHITE : BLACK;

    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, N, W, H, W, halves ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( a + 1, N, W, H, W, red ) );
    EXPECT_EQ( g.damage().w, W );
    EXPECT_EQ( g.damage().h, H );
    std::fill( b + 1, b + 1 + N, GREEN );
    g.attach( a + 1, N, W, H );
    g.attach_next( b + 1, N );
    g.begin_frame();
    g.cover();
    g.uncover();
    g.pixel( 0, 0, GREEN );
    EXPECT_TRUE( graphics_test::matches_rgb565( b + 1, N, W, H, W, green ) );

    // A new surface ends the cover. A canvas without one stays without.
    g.cover();
    g.attach( a + 1, N, W, H );
    EXPECT_FALSE( g.covered() );
    EXPECT_TRUE( g.ready() );

    Graphics empty;
    empty.cover();
    EXPECT_FALSE( empty.covered() );
    empty.uncover();
    EXPECT_FALSE( empty.ready() );
    EXPECT_EQ( a[0], 0xA55A );
    EXPECT_EQ( a[N + 1], 0xA55A );
    EXPECT_EQ( b[0], 0xA55A );
    EXPECT_EQ( b[N + 1], 0xA55A );
}

TEST( Graphics_StripedGraphExactGradientAndDamage ) {
    PrimitiveFrame<4, 6> f;
    auto& g = f.graphics;
    uint16_t palette[71];

    for ( int i = 0; i < 71; ++i )
        palette[i] = uint16_t( i );

    g.graph_gradient( 1, 0, 3, 0, 6, palette );

    const uint16_t flat[] = {
        0, 0, 0, 0, 0, 50, 50, 50, 0, 0, 0, 0, 0, 30, 30, 30, 0, 0, 0, 0, 0, 10, 10, 10 };
    f.expect( flat );
    EXPECT_EQ( g.damage().x, 1 );
    EXPECT_EQ( g.damage().y, 1 );
    EXPECT_EQ( g.damage().w, 3 );
    EXPECT_EQ( g.damage().h, 5 );
    f.reset();
    g.graph_gradient( 0, 0, 2, 2, 6, palette );

    const uint16_t slope[] = {
        0, 0, 0, 0, 50, 0, 0, 0, 0, 46, 0, 0, 30, 0, 42, 0, 0, 23, 0, 0, 10, 0, 14, 0 };
    f.expect( slope );
    EXPECT_EQ( g.damage().x, 0 );
    EXPECT_EQ( g.damage().y, 1 );
    EXPECT_EQ( g.damage().w, 3 );
    EXPECT_EQ( g.damage().h, 5 );
    f.reset();
    g.graph_gradient( -1, -1, 1, 1, 4, palette );

    const uint16_t clipped[] = { 0, 0, 0, 0, 42, 0, 0, 0, 0, 35, 0, 0, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    f.expect( clipped );
    EXPECT_EQ( g.damage().x, 0 );
    EXPECT_EQ( g.damage().y, 1 );
    EXPECT_EQ( g.damage().w, 2 );
    EXPECT_EQ( g.damage().h, 3 );
}

TEST( Graphics_StripedGraphMatchesIndependentLegacyRasterAtTab5Size ) {
    // All 48 samples, including saturated and rising/falling history.
    constexpr int W = 720, H = 1280, N = 48;
    std::vector<uint16_t> actual( W * H, 0x1234 ), expected( actual );
    pocketos::Graphics g;

    g.attach( actual.data(), actual.size(), W, H );

    uint16_t palette[71];

    for ( unsigned i = 0; i < 71; ++i )
        palette[i] = pocketos::mix565( 0x9d73, GREEN, uint8_t( i ) );

    for ( int sample = 1; sample < N; ++sample ) {
        const int x0 = 28 + ( sample - 1 ) * 664 / ( N - 1 ), x1 = 28 + sample * 664 / ( N - 1 );
        const int y0 = 204 + ( ( sample - 1 ) % 7 == 0 ? 1038 : ( ( sample - 1 ) % 5 ) * 179 );
        const int y1 = 204 + ( sample % 7 == 0 ? 1038 : ( sample % 5 ) * 179 );
        const int floor = 1250;

        g.graph_gradient( x0, y0, x1, y1, floor, palette );

        for ( int x = x0; x <= x1; ++x ) {
            const int curve = int( y0 + ( y1 - y0 ) * ( ( x - x0 ) / float( x1 - x0 ) ) );
            for ( int y = curve + 1; y < floor; y += 2 ) {
                const auto amount = uint8_t( 70.0f * ( floor - y ) / ( floor - curve + 1 ) );
                expected[size_t( y ) * W + x] = pocketos::mix565( 0x9d73, GREEN, amount );
            }
        }
    }

    EXPECT_TRUE( graphics_test::matches_rgb565(
        actual.data(), actual.size(), W, H, W, expected.data(), expected.size() ) );
}

TEST( Graphics_PixelAndLinesPreserveUntouchedPixels ) {
    PrimitiveFrame<4, 4> f;
    auto& g = f.graphics;
    constexpr uint16_t INK = 0x1234;
    const uint16_t pixel_expected[] = { BLACK, BLACK, BLACK, BLACK, BLACK, INK, BLACK, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

    g.pixel( 1, 1, INK );
    f.expect( pixel_expected );
    f.reset();

    const uint16_t horizontal_expected[] = { WHITE, WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    g.line( 0, 0, 3, 0, WHITE );
    f.expect( horizontal_expected );
    f.reset();

    const uint16_t vertical_clipped_expected[] = { BLACK, BLACK, BLACK, GREEN, BLACK, BLACK, BLACK, GREEN,
        BLACK, BLACK, BLACK, GREEN, BLACK, BLACK, BLACK, BLACK };
    g.line( 3, -1, 3, 2, GREEN );
    f.expect( vertical_clipped_expected );
    f.reset();

    const uint16_t diagonal_expected[] = { BLACK, BLACK, BLACK, RED, BLACK, BLACK, RED, BLACK, BLACK, RED,
        BLACK, BLACK, RED, BLACK, BLACK, BLACK };
    g.line( 0, 3, 3, 0, RED );
    f.expect( diagonal_expected );
    EXPECT_TRUE( g.damage().valid );
}

TEST( Graphics_OutlineRectanglePreservesInteriorAndExterior ) {
    PrimitiveFrame<4, 4> f;
    const uint16_t expected[] = { BLUE, BLUE, BLUE, BLACK, BLUE, BLACK, BLUE, BLACK, BLUE, BLUE, BLUE, BLACK,
        BLACK, BLACK, BLACK, BLACK };

    f.graphics.rect( 0, 0, 3, 3, BLUE );
    f.expect( expected );
}

TEST( Graphics_ClearFillsEntireSurfaceWithoutTouchingGuards ) {
    PrimitiveFrame<3, 3> f;
    constexpr uint16_t INK = 0x1234;
    const uint16_t fill[] = { INK, INK, INK, INK, INK, INK, INK, INK, INK };

    f.graphics.clear( INK );
    f.expect( fill );

    const uint16_t cleared[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    f.graphics.clear( BLACK );
    f.expect( cleared );
}

TEST( Graphics_FillRectClipsAndPreservesUntouchedPixels ) {
    PrimitiveFrame<3, 3> f;
    auto& g = f.graphics;

    // Testnators' 3x3 framebuffer example, including the untouched pixels.
    const uint16_t expected[] = { BLACK, BLACK, BLACK, BLACK, WHITE, WHITE, BLACK, WHITE, WHITE };

    g.clear( BLACK );
    g.fill_rect( 1, 1, 2, 2, WHITE );
    f.expect( expected );
    f.reset();

    const uint16_t clipped[] = { RED, RED, BLACK, RED, RED, BLACK, BLACK, BLACK, BLACK };
    g.fill_rect( -1, -1, 3, 3, RED );
    f.expect( clipped );
    g.begin_frame();
    g.fill_rect( 3, 0, 2, 2, GREEN );
    g.fill_rect( 0, 0, 0, 2, GREEN );
    g.fill_rect( 0, 0, 2, -1, GREEN );
    g.pixel( -1, 0, GREEN );
    g.pixel( 3, 0, GREEN );
    EXPECT_FALSE( g.damage().valid );
    f.expect( clipped );
}

TEST( Graphics_FillsEverySpanLengthAtBothAlignments ) {
    using namespace pocketos;

    // A fill writes two pixels per store and four stores per step once the
    // address is on a four-byte boundary. Every span from 0 to 27 pixels at
    // every offset, in a row that starts on such a boundary and in one that
    // starts two bytes after it: the span holds the ink, every other pixel
    // keeps its own value, and the guard words on both sides survive. The
    // ink has two different bytes, so clear() takes the same path.
    constexpr int N = 27;
    constexpr uint16_t FRONT = 0xA55A, BACK = 0x5AA5, INK = 0x1234;
    alignas( 4 ) uint16_t memory[N + 4];

    for ( int shift = 1; shift <= 2; ++shift )
        for ( int x = 0; x <= N; ++x )
            for ( int w = 0; x + w <= N; ++w ) {
                uint16_t* row = memory + shift;
                row[-1] = FRONT;
                row[N] = BACK;

                for ( int i = 0; i < N; ++i )
                    row[i] = uint16_t( 0x0841 * ( i + 1 ) );

                Graphics g;
                g.attach( row, N, N, 1 );
                g.begin_frame();
                g.fill_rect( x, 0, w, 1, INK );

                bool same = row[-1] == FRONT && row[N] == BACK && g.damage().valid == ( w > 0 );

                for ( int i = 0; i < N && same; ++i )
                    same = row[i] == ( ( i >= x && i < x + w ) ? INK : uint16_t( 0x0841 * ( i + 1 ) ) );

                if ( !same ) {
                    std::fprintf( stderr, "fill_rect: shift %d, span of %d at %d\n", shift, w, x );
                    EXPECT_TRUE( same );
                    return;
                }
            }

    for ( int shift = 1; shift <= 2; ++shift )
        for ( int size = 1; size <= N; ++size ) {
            uint16_t* row = memory + shift;
            row[-1] = FRONT;
            row[size] = BACK;

            for ( int i = 0; i < size; ++i )
                row[i] = uint16_t( 0x0841 * ( i + 1 ) );

            Graphics g;
            g.attach( row, size, size, 1 );
            g.begin_frame();
            g.clear( INK );

            bool same = row[-1] == FRONT && row[size] == BACK;

            for ( int i = 0; i < size && same; ++i )
                same = row[i] == INK;

            if ( !same ) {
                std::fprintf( stderr, "clear: shift %d, frame of %d\n", shift, size );
                EXPECT_TRUE( same );
                return;
            }
        }
}

TEST( Graphics_CircleAndFillCircleHaveExactRasterFootprints ) {
    PrimitiveFrame<7, 7> f;
    auto& g = f.graphics;
    const uint16_t outline[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, GREEN,
        BLACK, BLACK, BLACK, BLACK, BLACK, GREEN, BLACK, GREEN, BLACK, BLACK, BLACK, GREEN, BLACK, BLACK,
        BLACK, GREEN, BLACK, BLACK, BLACK, GREEN, BLACK, GREEN, BLACK, BLACK, BLACK, BLACK, BLACK, GREEN,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

    g.circle( 3, 3, 2, GREEN );
    f.expect( outline );
    f.reset();

    const uint16_t filled[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, GREEN,
        BLACK, BLACK, BLACK, BLACK, BLACK, GREEN, GREEN, GREEN, BLACK, BLACK, BLACK, GREEN, GREEN, GREEN,
        GREEN, GREEN, BLACK, BLACK, BLACK, GREEN, GREEN, GREEN, BLACK, BLACK, BLACK, BLACK, BLACK, GREEN,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    g.fill_circle( 3, 3, 2, GREEN );
    f.expect( filled );
}

TEST( Graphics_TriangleAndFillTriangleHaveExactScanlines ) {
    PrimitiveFrame<5, 5> f;
    auto& g = f.graphics;
    const uint16_t outline[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE, WHITE, BLACK,
        WHITE, BLACK, WHITE, BLACK, BLACK, WHITE, WHITE, BLACK, BLACK, BLACK, WHITE, BLACK, BLACK, BLACK };

    g.triangle( 1, 1, 4, 1, 1, 4, WHITE );
    f.expect( outline );
    f.reset();

    const uint16_t filled[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE, WHITE, BLACK,
        WHITE, WHITE, WHITE, BLACK, BLACK, WHITE, WHITE, BLACK, BLACK, BLACK, WHITE, BLACK, BLACK, BLACK };
    g.fill_triangle( 1, 1, 4, 1, 1, 4, WHITE );
    f.expect( filled );
}

TEST( Graphics_RoundedRectanglePreservesCorners ) {
    PrimitiveFrame<5, 5> f;
    auto& g = f.graphics;
    const uint16_t outline[] = { BLACK, BLUE, BLUE, BLUE, BLACK, BLUE, BLACK, BLACK, BLACK, BLUE, BLUE, BLACK,
        BLACK, BLACK, BLUE, BLUE, BLACK, BLACK, BLACK, BLUE, BLACK, BLUE, BLUE, BLUE, BLACK };

    g.round_rect( 0, 0, 5, 5, 1, BLUE, false );
    f.expect( outline );
    f.reset();

    const uint16_t filled[] = { BLACK, BLUE, BLUE, BLUE, BLACK, BLUE, BLUE, BLUE, BLUE, BLUE, BLUE, BLUE,
        BLUE, BLUE, BLUE, BLUE, BLUE, BLUE, BLUE, BLUE, BLACK, BLUE, BLUE, BLUE, BLACK };
    g.round_rect( 0, 0, 5, 5, 1, BLUE, true );
    f.expect( filled );
}

TEST( Graphics_RGB565Image ) {
    using namespace pocketos;
    PrimitiveFrame<4, 4> f;
    auto& g = f.graphics;
    const uint16_t pixels[] = { RED, GREEN, BLUE, WHITE };
    const PocketOSSurface surface{ PocketOSSurfaceFormat::RGB565, 2, 2, sizeof( pixels ), pixels };
    const PocketOSImage image{ PocketOSImageType::RGB565, &surface };
    const uint16_t expected[] = { BLACK, BLACK, BLACK, BLACK, BLACK, RED, GREEN, BLACK, BLACK, BLUE, WHITE,
        BLACK, BLACK, BLACK, BLACK, BLACK };

    g.image( image, 1, 1, 1, 0 );
    f.expect( expected );
    f.reset();

    const uint16_t clipped[] = { WHITE, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK };
    g.image( image, -1, -1, 1, 0 );
    f.expect( clipped );
    f.reset();

    const uint16_t scaled[] = {
        RED, RED, GREEN, GREEN, RED, RED, GREEN, GREEN, BLUE, BLUE, WHITE, WHITE, BLUE, BLUE, WHITE, WHITE };
    g.image( image, 0, 0, 2, 0 );
    f.expect( scaled );
    f.reset();

    const uint16_t scaled_odd[] = { BLACK, BLACK, BLACK, BLACK, BLACK, RED, RED, GREEN, BLACK, RED, RED,
        GREEN, BLACK, BLUE, BLUE, WHITE };
    g.image_scaled( image, 1, 1, 3, 3, 0 );
    f.expect( scaled_odd );
    f.reset();

    const uint16_t flipped_keyed[] = { BLACK, BLACK, BLACK, BLACK, BLACK, GREEN, BLACK, BLACK, BLACK, WHITE,
        BLUE, BLACK, BLACK, BLACK, BLACK, BLACK };
    g.image_colorkey( image, 1, 1, 2, 2, RED, true, false, 0 );
    f.expect( flipped_keyed );
}

TEST( Graphics_RejectsInvalidPackedMasksWithoutDamage ) {
    using namespace pocketos;
    const PocketOSSurfaceFormat formats[] = { PocketOSSurfaceFormat::Mask1Bpp,
        PocketOSSurfaceFormat::Mask2Bpp, PocketOSSurfaceFormat::Mask4Bpp, PocketOSSurfaceFormat::Mask8Bpp };

    for ( const auto format : formats ) {
        const size_t bytes = ( 9u * static_cast<unsigned>( format ) + 7u ) / 8u;

        // A 3x3 mask crosses byte and row boundaries. Last byte is required
        // even when only a single packed sample occupies it.
        const std::vector<uint8_t> data( bytes, 0xFF );
        const PocketOSSurface valid{ format, 3, 3, bytes, data.data() };
        const std::vector<uint8_t> truncated( bytes - 1, 0xFF );
        const uint8_t dummy = 0xFF;
        const PocketOSSurface invalid[] = {
            { format, 3, 3, bytes - 1, truncated.empty() ? &dummy : truncated.data() },
            { format, 0, 3, bytes, data.data() }, { format, 3, 0, bytes, data.data() },
            { static_cast<PocketOSSurfaceFormat>( 3 ), 3, 3, bytes, data.data() },
            { format, 3, 3, bytes, nullptr }, { format, 65535, 65535, 1, &dummy } };
        PrimitiveFrame<8, 8> f;
        auto& g = f.graphics;
        const uint16_t unchanged[8 * 8] = {};

        for ( const auto& surface : invalid ) {
            g.begin_frame();

            const PocketOSImage image{ PocketOSImageType::Mask, &surface };
            g.image( image, 0, 0, 1, 0xFFFF );
            g.image( image, -1, -1, 2, 0xFFFF );
            g.image_scaled( image, 0, 0, 7, 7, 0xFFFF );
            g.image_scaled( image, -2, -2, 7, 7, 0xFFFF );

            const uint8_t advance[] = { 3 };
            const PocketOSFont font{ 'A', 'A', 1, 1, 3, 3, advance, &surface };

            g.text( font, 0, 0, 1, 0xFFFF, "A" );
            EXPECT_FALSE( g.damage().valid );
            f.expect( unchanged );
        }

        const PocketOSImage good{ PocketOSImageType::Mask, &valid };
        const uint16_t native[] = { WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, BLACK, BLACK, WHITE, WHITE,
            WHITE, BLACK, BLACK, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, BLACK, BLACK,
            BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
            BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
            BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

        g.image( good, 0, 0, 1, WHITE );
        f.expect( native );

        const uint16_t native_and_scaled[] = { WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, BLACK, BLACK, WHITE,
            WHITE, WHITE, BLACK, BLACK, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, BLACK,
            BLACK, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, WHITE, WHITE,
            WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE, WHITE, WHITE, BLACK, BLACK, BLACK,
            WHITE, WHITE, WHITE, WHITE, WHITE, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE, WHITE, WHITE };
        g.image_scaled( good, 3, 3, 5, 5, WHITE );
        f.expect( native_and_scaled );
    }
}

TEST( FontRenderer_Supports1Bpp2Bpp4BppAnd8Bpp ) {
    using namespace pocketos;
    const PocketOSSurfaceFormat formats[] = { PocketOSSurfaceFormat::Mask1Bpp,
        PocketOSSurfaceFormat::Mask2Bpp, PocketOSSurfaceFormat::Mask4Bpp, PocketOSSurfaceFormat::Mask8Bpp };

    // Same 2x2 diagonal glyph, independently packed in each source format.
    const uint8_t pixels[][4] = { { 0x90 }, { 0xC3 }, { 0xF0, 0x0F }, { 0xFF, 0, 0, 0xFF } };
    const size_t byte_counts[] = { 1, 1, 2, 4 };
    const uint8_t advance[] = { 2 };
    const uint16_t expected[] = { BLACK, BLACK, BLACK, BLACK, BLACK, WHITE, BLACK, BLACK, BLACK, BLACK, WHITE,
        BLACK, BLACK, BLACK, BLACK, BLACK };

    for ( int i = 0; i < 4; ++i ) {
        PrimitiveFrame<4, 4> f;
        const PocketOSSurface atlas{ formats[i], 2, 2, byte_counts[i], pixels[i] };
        const PocketOSFont font{ 'A', 'A', 1, 1, 2, 2, advance, &atlas };

        f.graphics.text( font, 1, 1, 1, WHITE, "A" );
        f.expect( expected );
    }
}

TEST( FontRenderer_BlendsIntermediate2BppCoverage ) {
    using namespace pocketos;
    PrimitiveFrame<6, 3> f;
    const uint8_t pixels[] = { 0x1B }; // samples: 00, 01, 10, 11
    const uint8_t advance[] = { 4 };
    const PocketOSSurface atlas{ PocketOSSurfaceFormat::Mask2Bpp, 4, 1, sizeof( pixels ), pixels };
    const PocketOSFont font{ 'A', 'A', 1, 1, 4, 1, advance, &atlas };

    // 1/3 and 2/3 white: RGB565 channels (10,21,10) and (20,42,20).
    // Literal RGB565 expectations deliberately do not call production mix565.
    constexpr uint16_t THIRD = 0x52AA, TWO_THIRDS = 0xA554;
    const uint16_t expected[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, THIRD, TWO_THIRDS,
        WHITE, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

    f.graphics.text( font, 1, 1, 1, WHITE, "A" );
    f.expect( expected );
    f.reset();

    const uint16_t clipped[] = { BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, THIRD, TWO_THIRDS, WHITE, BLACK,
        BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
    f.graphics.text( font, -1, 1, 1, WHITE, "A" );
    f.expect( clipped );
}

TEST( HostedPNG_HeaderEncodesNativeGeometry ) {
    const std::vector<uint8_t> m = { 0, 0, 3, 32, 0, 0, 1, 224, 8, 2, 0, 0, 0 };
    const std::vector<uint8_t> l = { 0, 0, 5, 0, 0, 0, 2, 208, 8, 2, 0, 0, 0 };
    const std::vector<uint8_t> portrait = { 0, 0, 2, 208, 0, 0, 5, 0, 8, 2, 0, 0, 0 };
    const std::vector<uint8_t> wide = { 1, 2, 3, 4, 0, 1, 2, 3, 8, 2, 0, 0, 0 };

    EXPECT_TRUE( host_png::rgb8_ihdr( 800, 480 ) == m );
    EXPECT_TRUE( host_png::rgb8_ihdr( 1280, 720 ) == l );
    EXPECT_TRUE( host_png::rgb8_ihdr( 720, 1280 ) == portrait );
    EXPECT_TRUE( host_png::rgb8_ihdr( 0x01020304, 0x00010203 ) == wide );
}

TEST( HostedPNG_StoredBlocksPreservePayloadAndChecksums ) {
    const uint8_t crc_input[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    EXPECT_EQ(
        host_png::crc_update( 0xffffffffu, crc_input, sizeof( crc_input ) ) ^ 0xffffffffu, 0xcbf43926u );
    for ( const size_t count :
        { size_t( 0 ), size_t( 1 ), size_t( 65535 ), size_t( 65536 ), size_t( 131070 ), size_t( 131071 ) } ) {
        std::vector<uint8_t> raw( count );
        for ( size_t i = 0; i < count; ++i )
            raw[i] = static_cast<uint8_t>( i * 31u + 7u );
        const auto encoded = host_png::zlib_store( raw );
        const size_t blocks = count ? ( count + 65534 ) / 65535 : 1;
        EXPECT_EQ( encoded.size(), 2 + 5 * blocks + count + 4 );
        if ( encoded.size() != 2 + 5 * blocks + count + 4 ) continue;
        EXPECT_EQ( encoded[0], 0x78 );
        EXPECT_EQ( encoded[1], 0x01 );
        size_t pos = 2, offset = 0;
        for ( size_t block = 0; block < blocks; ++block ) {
            const size_t n = count - offset > 65535 ? 65535 : count - offset;
            EXPECT_EQ( encoded[pos], block + 1 == blocks ? 1 : 0 );
            const unsigned length = unsigned( encoded[pos + 1] ) | ( unsigned( encoded[pos + 2] ) << 8 );
            const unsigned inverse = unsigned( encoded[pos + 3] ) | ( unsigned( encoded[pos + 4] ) << 8 );
            EXPECT_EQ( length, n );
            EXPECT_EQ( length ^ inverse, 65535u );
            pos += 5;
            EXPECT_TRUE(
                memcmp( encoded.data() + pos, raw.empty() ? encoded.data() : raw.data() + offset, n ) == 0 );
            pos += n;
            offset += n;
        }
        // Independent Adler formula: B is a weighted sum, not a running sum of A.
        uint64_t a = 1, b = raw.size();
        for ( size_t i = 0; i < raw.size(); ++i ) {
            a += raw[i];
            b += uint64_t( raw.size() - i ) * raw[i];
        }
        const uint32_t expected = ( uint32_t( b % 65521u ) << 16 ) | uint32_t( a % 65521u );
        const uint32_t actual = ( uint32_t( encoded[pos] ) << 24 ) | ( uint32_t( encoded[pos + 1] ) << 16 ) |
            ( uint32_t( encoded[pos + 2] ) << 8 ) | uint32_t( encoded[pos + 3] );
        EXPECT_EQ( actual, expected );
    }
}


namespace {
// Scalar reference for the RGB565 interpolation contract. Do not use the
// production blend helper in a renderer oracle: a shared defect would pass.
uint16_t reference_blend_rgb565( uint16_t background, uint16_t ink, unsigned alpha ) {
    auto channel = [&]( unsigned shift, unsigned mask ) {
        const unsigned a = ( background >> shift ) & mask;
        const unsigned b = ( ink >> shift ) & mask;
        return ( ( a * ( 255 - alpha ) + b * alpha ) / 255 ) << shift;
    };
    return uint16_t( channel( 11, 31 ) | channel( 5, 63 ) | channel( 0, 31 ) );
}

// Native-scale reference for real, immutable 2bpp font assets. Expected
// pixels come from the packed source atlas, never the framebuffer or renderer.
void reference_native_font(
    uint16_t* expected, int width, int height, const PocketOSFont& font, const char* text ) {
    const auto* atlas = static_cast<const uint8_t*>( font.atlas->data );
    int origin_x = 0;

    for ( ; *text; ++text ) {
        const int index = *text - font.char_start;
        const int atlas_x = ( index % font.atlas_columns ) * font.cell_width;
        const int atlas_y = ( index / font.atlas_columns ) * font.cell_height;

        for ( int y = 0; y < font.cell_height && y < height; ++y ) {
            for ( int x = 0; x < font.cell_width && origin_x + x < width; ++x ) {
                const size_t p = size_t( atlas_y + y ) * font.atlas->width + atlas_x + x;
                const unsigned alpha = ( ( atlas[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3u ) * 85u;
                auto& target = expected[size_t( y ) * width + origin_x + x];

                target = reference_blend_rgb565( target, WHITE, alpha );
            }
        }

        origin_x += font.advances[index];
    }
}
}


TEST( FontRenderer_ProfileDownsamplingMatchesIndependentCoverage ) {
    using namespace pocketos;

    // Independently integrate coverage on an integer subpixel grid instead
    // of repeating the renderer's overlap-weight calculation.
    const int profiles[][2] = { { 64, 64 }, { 240, 135 }, { 800, 480 }, { 1280, 720 } };
    const char glyphs[] = { 'I', 'W', '/', 'A' };
    constexpr uint16_t background = 0x1234, ink = 0xFFFF;

    for ( const auto& profile : profiles ) {
        const int sw = profile[0], sh = profile[1];
        const auto size = PocketOSTextSize::Normal;
        const auto& font = pocket_os_system_font( size );
        const int h = display_tokens( sw, sh ).normal_font;
        const int w = ( font.cell_width * h + font.cell_height - 1 ) / font.cell_height;

        EXPECT_TRUE( h < font.cell_height );
        EXPECT_EQ( font.atlas->format == PocketOSSurfaceFormat::Mask2Bpp, true );

        const auto* atlas = static_cast<const uint8_t*>( font.atlas->data );
        std::vector<uint16_t> fb( static_cast<size_t>( sw ) * sh, background );
        Graphics g;

        g.attach( fb.data(), fb.size(), sw, sh );

        bool differs_from_nearest = false;

        for ( const char ch : glyphs ) {
            const int index = ch - font.char_start;
            const int sx = ( index % font.atlas_columns ) * font.cell_width;
            const int sy = ( index / font.atlas_columns ) * font.cell_height;
            auto sample = [&]( int x, int y ) {
                const size_t p = static_cast<size_t>( sy + y ) * font.atlas->width + sx + x;
                return unsigned( ( atlas[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3u ) * 85u;
            };
            const char text[] = { ch, 0 };

            for ( const int ox : { 2, -2 } ) {
                g.begin_frame();
                g.clear( background );
                g.text( ox, 2, size, ink, text );

                std::vector<uint16_t> expected( fb.size(), background );

                for ( int dy = 0; dy < h; ++dy )
                    for ( int dx = 0; dx < w; ++dx ) {
                        const int px = ox + dx, py = 2 + dy;
                        if ( px < 0 || px >= sw || py >= sh ) continue;

                        unsigned sum = 0;

                        for ( int v = 0; v < font.cell_height; ++v )
                            for ( int u = 0; u < font.cell_width; ++u )
                                sum += sample(
                                    ( dx * font.cell_width + u ) / w, ( dy * font.cell_height + v ) / h );

                        const unsigned area = unsigned( font.cell_width ) * font.cell_height;
                        const auto alpha = static_cast<uint8_t>( ( sum + area / 2 ) / area );
                        const auto nearest = static_cast<uint8_t>(
                            sample( dx * font.cell_width / w, dy * font.cell_height / h ) );
                        const uint16_t pixel = reference_blend_rgb565( background, ink, alpha );
                        const uint16_t old = reference_blend_rgb565( background, ink, nearest );

                        differs_from_nearest |= pixel != old;
                        expected[static_cast<size_t>( py ) * sw + px] = pixel;
                    }

                EXPECT_TRUE( graphics_test::matches_rgb565(
                    fb.data(), fb.size(), sw, sh, sw, expected.data(), expected.size() ) );
            }
        }

        EXPECT_TRUE( differs_from_nearest );
    }
}

TEST( Resources_SystemFontInkHasConsistentRightSidebearing ) {
    using namespace pocketos;
    const PocketOSTextSize sizes[] = { PocketOSTextSize::Small, PocketOSTextSize::Normal };

    for ( const auto size : sizes ) {
        const auto& font = pocket_os_system_font( size );
        const int gap = size == PocketOSTextSize::Small ? 1 : 2;
        const auto* pixels = static_cast<const uint8_t*>( font.atlas->data );

        for ( int ch = font.char_start; ch <= font.char_end; ++ch ) {
            const int index = ch - font.char_start;
            const int cx = ( index % font.atlas_columns ) * font.cell_width;
            const int cy = ( index / font.atlas_columns ) * font.cell_height;
            int right = -1;

            for ( int y = 0; y < font.cell_height; ++y )
                for ( int x = 0; x < font.cell_width; ++x ) {
                    const size_t p = static_cast<size_t>( cy + y ) * font.atlas->width + cx + x;
                    const int alpha = ( pixels[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3;
                    if ( alpha && x > right ) right = x;
                }

            if ( right >= 0 ) EXPECT_EQ( int( font.advances[index] ), right + 1 + gap );
        }

        EXPECT_EQ( int( font.advances[' ' - font.char_start] ), gap == 1 ? 5 : 9 );

        // Verify real raster output, not merely the advance metadata.
        uint16_t fb[96 * 40] = {};
        Graphics g;

        g.attach( fb, 96 * 40, 96, 40 );
        g.text( font, 0, 0, 1, 0xFFFF, "II" );

        uint16_t expected[96 * 40] = {};
        reference_native_font( expected, 96, 40, font, "II" );
        EXPECT_TRUE( graphics_test::matches_rgb565( fb, 96 * 40, 96, 40, 96, expected ) );

        const int advance = font.advances['I' - font.char_start];
        bool left = false, right = false;

        for ( int y = 0; y < 40; ++y ) {
            for ( int x = 0; x < advance - gap; ++x )
                left |= fb[y * 96 + x] != 0;

            for ( int x = advance - gap; x < advance; ++x )
                EXPECT_EQ( fb[y * 96 + x], 0 );

            for ( int x = advance; x < 2 * advance - gap; ++x )
                right |= fb[y * 96 + x] != 0;
        }

        EXPECT_TRUE( left && right );
        EXPECT_EQ( g.text_width( font, "II", 1 ), 2 * advance );
        EXPECT_EQ( g.text_width( font, "I\nII", 1 ), 2 * advance );
    }
}

TEST( ApplicationABI_RejectsTruncatedAndUnsupportedVersions ) {
    PocketOSApplicationAbi abi{};
    EXPECT_EQ( pocketos_application_abi_validate( nullptr ), POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ( pocketos_application_abi_validate( &abi ), POCKETOS_ABI_INVALID_ARGUMENT );
    abi.struct_size = sizeof( abi );
    abi.version = POCKETOS_APP_ABI_VERSION + 1;
    EXPECT_EQ( pocketos_application_abi_validate( &abi ), POCKETOS_ABI_UNSUPPORTED_VERSION );
}

static bool runtime_tick( PocketOSAppInstance&, PocketOSApplicationAbi& ) {
    return true;
}

TEST( ApplicationRuntime_ValidatesBackendBounds ) {
    const char package[] = "POS1\nEND\n";
    PocketOSAppInstance app{};

    app.backend = PocketOSAppBackend::PosPackage;
    app.definition = package;
    app.definition_size = sizeof( package ) - 1;
    app.tick = runtime_tick;
    EXPECT_TRUE( pocket_os_runtime_valid( app ) );
    app.definition_size = 769;
    EXPECT_FALSE( pocket_os_runtime_valid( app ) );
    app.struct_size = 1;
    EXPECT_FALSE( pocket_os_runtime_valid( app ) );
}

// Batch 2: original V1.1 RC1 tests/pocket_os_resources.cpp, assertions retained.
TEST( Resources_SystemTypographyUsesOnly16And32Px2BppFaces ) {
    using namespace pocketos;
    const PocketOSTextStyle small = pocket_os_text_style( PocketOSTextSize::Small );
    const PocketOSTextStyle normal = pocket_os_text_style( PocketOSTextSize::Normal );
    const PocketOSTextStyle big = pocket_os_text_style( PocketOSTextSize::Big );

    EXPECT_TRUE( small.font != nullptr );
    EXPECT_TRUE( normal.font != nullptr );
    EXPECT_TRUE( big.font == normal.font );
    EXPECT_EQ( static_cast<int>( small.font->atlas->format ), 2 );
    EXPECT_EQ( static_cast<int>( normal.font->atlas->format ), 2 );
    EXPECT_EQ( small.font->cell_height, 17 );
    EXPECT_EQ( normal.font->cell_height, 33 );
    EXPECT_EQ( small.scale, 1 );
    EXPECT_EQ( normal.scale, 1 );
    EXPECT_EQ( big.scale, 2 );
    EXPECT_TRUE( &pocket_os_system_font( PocketOSTextSize::Small ) == small.font );
    EXPECT_TRUE( &pocket_os_system_font() == normal.font );

    uint16_t framebuffer[200 * 40] = {};
    Graphics graphics;

    graphics.attach( framebuffer, 200 * 40, 200, 40 );

    // SemiBold checked-in advances: 11+9+3+3+9+5+16+9+6+3+9+3 = 86.
    EXPECT_EQ( graphics.text_width( *small.font, "Hello World!", 1 ), 86 );

    // 32px advances: 21+18+6+6+18+9+32+18+12+6+18+6 = 170.
    EXPECT_EQ( graphics.text_width( *normal.font, "Hello World!", 1 ), 170 );
    EXPECT_EQ( graphics.text_width( *big.font, "Hello World!", 2 ), 340 );
    EXPECT_EQ( graphics.text_height( PocketOSTextSize::Small ), 6 );
    EXPECT_EQ( graphics.text_height(), 8 );
    EXPECT_EQ( graphics.text_height( PocketOSTextSize::Big ), 10 );
    EXPECT_EQ( graphics.text_width( "Hello World!", PocketOSTextSize::Normal ), 38 );
    graphics.text( *normal.font, 0, 0, 1, 0xFFFF, "Hello World!" );

    uint16_t expected[200 * 40] = {};
    reference_native_font( expected, 200, 40, *normal.font, "Hello World!" );
    EXPECT_TRUE( graphics_test::matches_rgb565( framebuffer, 200 * 40, 200, 40, 200, expected ) );

    int colored = 0, antialiased = 0;

    for ( uint16_t pixel : framebuffer ) {
        if ( pixel != 0 ) ++colored;
        if ( pixel != 0 && pixel != 0xFFFF ) ++antialiased;
    }

    EXPECT_TRUE( colored > 300 );
    EXPECT_TRUE( antialiased > 100 );
}

TEST( Resources_ComponentIconsArePacked32x32OneBppMasks ) {
    constexpr size_t COUNT = static_cast<size_t>( PocketOSIcon::Count );
    const void* previous = nullptr;

    for ( size_t i = 0; i < COUNT; ++i ) {
        const PocketOSImage& icon = pocket_os_icon( static_cast<PocketOSIcon>( i ) );
        EXPECT_TRUE( icon.type == PocketOSImageType::Mask );
        EXPECT_TRUE( icon.surface != nullptr );
        EXPECT_TRUE( icon.surface->format == PocketOSSurfaceFormat::Mask1Bpp );
        EXPECT_EQ( icon.surface->width, 32 );
        EXPECT_EQ( icon.surface->height, 32 );
        EXPECT_EQ( icon.surface->data_size, 128u );
        EXPECT_TRUE( icon.surface->data != nullptr );
        EXPECT_TRUE( icon.surface->data != previous );
        previous = icon.surface->data;
    }

    EXPECT_TRUE( pocket_os_driver_icon( "VIDEO" ).surface == pocket_os_icon( PocketOSIcon::Video ).surface );
    EXPECT_TRUE(
        pocket_os_service_icon( "DATETIME" ).surface == pocket_os_icon( PocketOSIcon::DateTime ).surface );
    EXPECT_TRUE(
        pocket_os_app_icon( "ANIMATION" ).surface == pocket_os_icon( PocketOSIcon::Animation ).surface );
    EXPECT_TRUE(
        pocket_os_app_icon( "GYROACCEL" ).surface == pocket_os_icon( PocketOSIcon::Sensors ).surface );
    EXPECT_TRUE(
        pocket_os_app_icon( "ORIENTATION" ).surface == pocket_os_icon( PocketOSIcon::Orientation ).surface );
    EXPECT_TRUE(
        pocket_os_app_icon( "CORE" ).surface == pocket_os_icon( PocketOSIcon::Performance ).surface );
    EXPECT_TRUE( pocket_os_app_icon( "INPUT" ).surface == pocket_os_icon( PocketOSIcon::Input ).surface );
    EXPECT_TRUE( pocket_os_app_icon( "AUDIO" ).surface == pocket_os_icon( PocketOSIcon::Audio ).surface );
    EXPECT_TRUE( pocket_os_app_icon( "STORAGE" ).surface == pocket_os_icon( PocketOSIcon::Storage ).surface );
    EXPECT_TRUE(
        pocket_os_app_icon( "FOUNTAIN" ).surface == pocket_os_icon( PocketOSIcon::Animation ).surface );
}

TEST( Resources_CrownKeepsNestedRGB565SurfaceAndRenders ) {
    using namespace pocketos;
    const PocketOSImage& crown = pocket_os_crown_image();

    EXPECT_TRUE( crown.type == PocketOSImageType::RGB565 );
    EXPECT_TRUE( crown.surface != nullptr );
    EXPECT_EQ( crown.surface->width, 64 );
    EXPECT_EQ( crown.surface->height, 64 );
    EXPECT_EQ( crown.surface->data_size, 64u * 64u * sizeof( uint16_t ) );

    uint16_t framebuffer[64 * 64] = {};
    Graphics graphics;

    graphics.attach( framebuffer, 64 * 64, 64, 64 );
    graphics.image( crown, 0, 0, 1, 0 );

    const auto* expected = static_cast<const uint16_t*>( crown.surface->data );
    EXPECT_TRUE( graphics_test::matches_rgb565( framebuffer, 64 * 64, 64, 64, 64, expected, 64 * 64 ) );
    EXPECT_EQ( framebuffer[0], 0xFFFF );

    bool has_artwork = false;

    for ( uint16_t pixel : framebuffer )
        if ( pixel != 0xFFFF ) has_artwork = true;

    EXPECT_TRUE( has_artwork );
}

#include "resources/images/crown_vector.h"
#include <cmath>
// sample() is the drawing of the crown: outside, gold, or one of three
// jewels. A Row keeps the work of one height and must answer as sample()
// does, also exactly on the outline and one float to either side of it.
TEST( Resources_CrownRowAnswersAsThePointSampler ) {
    using namespace pocketos_crown;
    constexpr int points = sizeof( outline ) / sizeof( outline[0] );

    // Known places: outside, in the gold, and the heart of each jewel.
    EXPECT_EQ( Row( 1.f ).sample( 1.f ), 0 );
    EXPECT_EQ( Row( 40.f ).sample( 32.f ), 1 );
    EXPECT_EQ( Row( 40.f ).sample( 8.f ), 0 );

    for ( int i = 0; i < 3; ++i )
        EXPECT_EQ( Row( jewels[i].y ).sample( jewels[i].x ), i + 2 );

    // The rim of a jewel is jewel. This place lies on the rim of the first
    // to the last bit; the next height down is gold.
    const float rim = jewels[0].y + jewels[0].r;
    EXPECT_TRUE( rim - jewels[0].y == jewels[0].r );
    EXPECT_EQ( Row( rim ).sample( jewels[0].x ), 2 );
    EXPECT_EQ( Row( std::nextafter( rim, 64.f ) ).sample( jewels[0].x ), 1 );

    unsigned compared = 0, differ = 0, unfit = 0, seen[5] = {};
    const auto same = [&]( const Row& row, float x, float y ) {
        const int expected = sample( x, y );
        ++compared;
        ++seen[expected];
        if ( row.sample( x ) != expected ) ++differ;
    };
    const auto row = [&]( float y ) {
        const Row row( y );
        if ( !row.fits() ) ++unfit;

        for ( int quarter = 4 * 8; quarter <= 4 * 56; ++quarter )
            same( row, quarter / 4.f, y );

        // At the height of a corner the outline is crossed at that corner.
        for ( const Point& corner : outline ) {
            if ( corner.y != y ) continue;
            same( row, corner.x, y );
            same( row, std::nextafter( corner.x, 0.f ), y );
            same( row, std::nextafter( corner.x, 64.f ), y );
        }
    };

    for ( const Point& corner : outline ) {
        row( corner.y );
        row( std::nextafter( corner.y, 0.f ) );
        row( std::nextafter( corner.y, 64.f ) );
    }

    for ( int eighth = 0; eighth <= 8 * 64; ++eighth )
        row( eighth / 8.f );

    // The samples the App Store takes: two each way in each of 64 by 64 cells.
    for ( int y = 0; y < 128; ++y ) {
        const float height = y / 2 + ( y % 2 + .5f ) / 2;
        const Row row( height );

        if ( !row.fits() ) ++unfit;

        for ( int x = 0; x < 128; ++x )
            same( row, x / 2 + ( x % 2 + .5f ) / 2, height );
    }

    EXPECT_EQ( differ, 0u );
    EXPECT_EQ( unfit, 0u );
    EXPECT_TRUE( compared > 240000u );

    for ( unsigned count : seen )
        EXPECT_TRUE( count > 1000u );

    // A row without the room for its crossings says so and still answers.
    // Height 20 crosses the outline four times; height 2 lies above the crown.
    unsigned crossings = 0;

    for ( int i = 0, j = points - 1; i < points; j = i++ )
        if ( ( outline[i].y > 20.f ) != ( outline[j].y > 20.f ) ) ++crossings;

    EXPECT_EQ( crossings, 4u );

    const RowOf<3> narrow( 20.f );
    const RowOf<4> exact( 20.f );
    const RowOf<1> above( 2.f );

    EXPECT_TRUE( !narrow.fits() );
    EXPECT_TRUE( exact.fits() );
    EXPECT_TRUE( above.fits() );

    unsigned gold = 0, jewel = 0;

    for ( int quarter = 0; quarter <= 4 * 64; ++quarter ) {
        const float x = quarter / 4.f;
        const int expected = sample( x, 20.f );

        EXPECT_EQ( narrow.sample( x ), expected );
        EXPECT_EQ( exact.sample( x ), expected );
        EXPECT_EQ( above.sample( x ), 0 );
        if ( expected == 1 ) ++gold;
        if ( expected == 3 ) ++jewel;
    }

    EXPECT_TRUE( gold > 20u );
    EXPECT_TRUE( jewel > 20u );
}

// The masks of the title crown: sixteen samples a pixel. The first mask is
// how much of the pixel the crown covers, the other three how much of that
// each jewel takes. The masks are stated here from sample(), the drawing.
TEST( Resources_CrownCacheMasksFollowThePointSampler ) {
    using namespace pocketos_crown;
    constexpr uint8_t untouched = 0xa5;
    auto cache = std::make_unique<Cache>();
    auto expected = std::make_unique<Cache>();
    const auto fresh = [&] {
        memset( cache->masks, untouched, sizeof cache->masks );
        memset( expected->masks, untouched, sizeof expected->masks );
    };

    fresh();
    EXPECT_TRUE( !cache->render( 0 ) );
    EXPECT_TRUE( !cache->render( Cache::limit + 1 ) );
    EXPECT_EQ( cache->size, 0 );
    EXPECT_EQ( memcmp( cache->masks, expected->masks, sizeof cache->masks ), 0 );

    unsigned covered = 0, jewelled = 0;

    for ( int n : { 1, 2, 3, 5, 12, 28, 43, 64, Cache::limit } ) {
        fresh();

        for ( int y = 0; y < n; ++y )
            for ( int x = 0; x < n; ++x ) {
                unsigned counts[5] = {};

                for ( int sy = 0; sy < 4; ++sy )
                    for ( int sx = 0; sx < 4; ++sx )
                        ++counts[sample(
                            ( x + ( sx + 0.5f ) / 4 ) * 64 / n, ( y + ( sy + 0.5f ) / 4 ) * 64 / n )];

                const unsigned inside = 16 - counts[0];
                expected->masks[0][y * n + x] = static_cast<uint8_t>( inside * 255 / 16 );

                for ( int jewel = 1; jewel < 4; ++jewel )
                    expected->masks[jewel][y * n + x] =
                        static_cast<uint8_t>( inside ? counts[jewel + 1] * 255 / inside : 0 );

                if ( inside ) ++covered;
                if ( counts[2] || counts[3] || counts[4] ) ++jewelled;
            }

        EXPECT_TRUE( cache->render( n ) );
        EXPECT_EQ( cache->size, n );

        // Every byte: the masks, and all that lies past them in the cache.
        EXPECT_EQ( memcmp( cache->masks, expected->masks, sizeof cache->masks ), 0 );

        // The same size again is kept, not drawn again.
        cache->masks[0][0] = untouched;
        EXPECT_TRUE( cache->render( n ) );
        EXPECT_EQ( cache->masks[0][0], untouched );
    }

    EXPECT_TRUE( covered > 3000u );
    EXPECT_TRUE( jewelled > 300u );
}


// Batch 3: recovered from RC1 tests/pocket_os_vm.cpp.
namespace {
int vm_clears = 0, vm_texts = 0;

PocketOSAbiStatus vm_clear( PocketOSAbiAppHandle*, uint16_t ) {
    ++vm_clears;
    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus vm_text(
    PocketOSAbiAppHandle*, int32_t, int32_t, uint32_t, uint16_t, const char*, size_t ) {
    ++vm_texts;
    return POCKETOS_ABI_OK;
}
}


TEST( VM_LoadValidateInstantiateAndRunHelloWorld ) {
    const uint8_t package[] = { 'P', 'V', 'M', '1', 16, 0, 23, 0, 0, 0, 4, 0, 19, 0, 19, 0, 1, 0, 0, 0, 2, 4,
        0, 6, 0, 1, 0xFF, 0xFF, 5, 'H', 'e', 'l', 'l', 'o', 0, 3, 0, 0, 0 };
    PocketOSVm vm;

    EXPECT_TRUE( pocket_os_vm_load( vm, package, sizeof( package ) ) );
    EXPECT_TRUE( pocket_os_vm_instantiate( vm ) );

    PocketOSAbiGraphicsApi gfx = {
        sizeof( gfx ), POCKETOS_APP_ABI_VERSION, vm_clear, nullptr, nullptr, nullptr, nullptr, vm_text };
    PocketOSAbiSystemApi sys{};

    sys.struct_size = sizeof( sys );
    sys.version = POCKETOS_APP_ABI_VERSION;
    sys.micros = []( PocketOSAbiAppHandle* ) -> uint32_t { return 0; };

    PocketOSAbiServiceApi svc{};
    svc.struct_size = sizeof( svc );
    svc.version = POCKETOS_APP_ABI_VERSION;

    PocketOSAbiIoApi io{};
    io.struct_size = sizeof( io );
    io.version = POCKETOS_APP_ABI_VERSION;

    PocketOSApplicationAbi abi = { sizeof( abi ), POCKETOS_APP_ABI_VERSION,
        reinterpret_cast<PocketOSAbiAppHandle*>( 1 ), &sys, &svc, &gfx, &io, nullptr };
    EXPECT_EQ( pocket_os_vm_run( vm, abi, PocketOSVmLifecycle::Init ), PocketOSVmStatus::Halted );
    EXPECT_EQ( vm_clears, 1 );
    EXPECT_EQ( pocket_os_vm_run( vm, abi, PocketOSVmLifecycle::Update ), PocketOSVmStatus::Halted );
    EXPECT_EQ( vm_texts, 1 );
}

// New negative tests; not counted as historical recovery.
TEST( VM_RejectsMalformedPackages ) {
    uint8_t package[] = { 'P', 'V', 'M', '1', 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    PocketOSVm vm;

    EXPECT_FALSE( pocket_os_vm_load( vm, nullptr, 0 ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::InvalidPackage );
    EXPECT_FALSE( pocket_os_vm_load( vm, package, 15 ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::InvalidPackage );
    package[0] = 'X';
    EXPECT_FALSE( pocket_os_vm_load( vm, package, sizeof( package ) ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::InvalidPackage );
    package[0] = 'P';
    package[8] = 1;
    EXPECT_FALSE( pocket_os_vm_load( vm, package, sizeof( package ) ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::InvalidPackage );
    package[8] = 0;
    package[16] = 0xFF;
    EXPECT_FALSE( pocket_os_vm_load( vm, package, sizeof( package ) ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::InvalidInstruction );
    EXPECT_FALSE( pocket_os_vm_instantiate( vm ) );
}

TEST( VM_EnforcesMemoryAndPackageBounds ) {
    uint8_t package[] = { 'P', 'V', 'M', '1', 0, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    PocketOSVm vm;

    EXPECT_TRUE( pocket_os_vm_load( vm, package, sizeof( package ) ) );
    EXPECT_EQ( vm.memory_size, POCKETOS_VM_MEMORY_BYTES );
    vm.memory[POCKETOS_VM_MEMORY_BYTES - 1] = 0xAA;
    EXPECT_TRUE( pocket_os_vm_instantiate( vm ) );
    EXPECT_EQ( vm.memory[POCKETOS_VM_MEMORY_BYTES - 1], 0 );
    package[4] = 1;
    EXPECT_FALSE( pocket_os_vm_load( vm, package, sizeof( package ) ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::MemoryBounds );
    package[4] = 0;
    package[6] = 2;
    EXPECT_FALSE( pocket_os_vm_load( vm, package, sizeof( package ) ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::MemoryBounds );

    const uint8_t too_large[POCKETOS_VM_CODE_BYTES + 1] = {};
    EXPECT_FALSE( pocket_os_vm_load( vm, too_large, sizeof( too_large ) ) );
    EXPECT_EQ( vm.status, PocketOSVmStatus::InvalidPackage );
}


// Batch 4: deterministic fixture adapted from RC1 tests/fixture.h and
// a-shell_gtest/pocket_os_platform_gtest.cpp. Use per-instance platform.user
// instead of global hooks; REPL callbacks are now CONSOLE callbacks.
namespace {
struct TestPlatformState {
    uint32_t ms = 0, us = 0;
    int blits = 0, last_x = 0, last_y = 0, last_w = 0, last_h = 0, last_stride = 0;
    const uint16_t* last_pixels = nullptr;
    int console_blits = 0, console_w = 0, console_h = 0, console_writes = 0;
    int tones = 0, last_hz = 0, last_ms = 0;
    int pcm_oneshots = 0, pcm_channels = 0;
    size_t pcm_frames = 0;
    uint32_t pcm_signature = 0;
    uint32_t pcm_rate = 0;
    bool pcm_non_silent = false, pcm_silent_edges = false, accept_pcm = true;
    int volume = -1, brightness = -1, orientation = -1, scans = 0, serial = 0, restarts = 0;
    std::vector<uint16_t> fb = std::vector<uint16_t>( 368u * 448u );
    std::vector<uint16_t> console_fb = std::vector<uint16_t>( 720u * 560u );
};

TestPlatformState& fixture( void* user ) {
    return *static_cast<TestPlatformState*>( user );
}

PocketOSPlatform make_platform( TestPlatformState& st ) {
    PocketOSPlatform p{};
    p.user = &st;
    p.video_width = 368;
    p.video_height = 448;
    p.init = []( void*, PocketOSPlatformState* s ) {
        if ( !s ) return false;
        s->video_ready = s->touch_ready = s->buttons_ready = s->imu_ready = true;
        s->rtc_ready = s->power_ready = s->storage_ready = s->audio_ready = true;
        s->network_ready = s->serial_ready = true;
        return true;
    };
    p.millis = []( void* u ) { return fixture( u ).ms; };
    p.micros = []( void* u ) { return fixture( u ).us; };
    p.video_framebuffer = []( void* u, size_t* c ) {
        auto& f = fixture( u ).fb;
        if ( c ) *c = f.size();
        return f.data();
    };
    p.video_blit_rgb565 = []( void* u, int x, int y, int w, int h, const uint16_t* pixels, int stride ) {
        auto& s = fixture( u );
        ++s.blits;
        s.last_x = x;
        s.last_y = y;
        s.last_w = w;
        s.last_h = h;
        s.last_stride = stride;
        s.last_pixels = pixels;
    };
    p.console_width = 720;
    p.console_height = 560;
    p.console_framebuffer = []( void* u, size_t* c ) {
        auto& f = fixture( u ).console_fb;
        if ( c ) *c = f.size();
        return f.data();
    };
    p.console_blit_rgb565 = []( void* u, const uint16_t*, int w, int h ) {
        auto& s = fixture( u );
        ++s.console_blits;
        s.console_w = w;
        s.console_h = h;
    };
    p.console_write = []( void* u, const char* ) { ++fixture( u ).console_writes; };
    p.audio_tone = []( void* u, int h, int m ) {
        auto& s = fixture( u );
        ++s.tones;
        s.last_hz = h;
        s.last_ms = m;
    };
    p.audio_volume = []( void* u, int v ) { fixture( u ).volume = v; };
    p.video_brightness = []( void* u, int v ) { fixture( u ).brightness = v; };
    p.video_orientation = []( void* u, int v ) { fixture( u ).orientation = v; };
    p.network_scan = []( void* u ) { ++fixture( u ).scans; };
    p.serial_write = []( void* u, const char* ) { ++fixture( u ).serial; };
    p.restart = []( void* u ) { ++fixture( u ).restarts; };
    return p;
}

std::unique_ptr<PocketOS> make_booting_os( TestPlatformState& st ) {
    auto os = std::make_unique<PocketOS>( make_platform( st ) );
    EXPECT_TRUE( os->init() );
    return os;
}

void finish_boot( TestPlatformState& st, PocketOS& os ) {
    // Boot animation (3450 ms) plus handoff (260 ms), with a bounded 5 s fixture deadline.
    for ( int i = 0; i < 250 && os.state_->boot_active; ++i ) {
        st.ms += 20;
        st.us = st.ms * 1000;
        os.loop();
    }

    EXPECT_FALSE( os.state_->boot_active );

    for ( int i = 0; i < 12; ++i ) {
        st.ms += 20;
        st.us = st.ms * 1000;
        os.loop();
    }
}

std::unique_ptr<PocketOS> make_os( TestPlatformState& st ) {
    auto os = make_booting_os( st );
    finish_boot( st, *os );
    return os;
}

// The descriptors outlive an OS. A test that replaces the callbacks of the
// running app puts the app back for the tests after it.
struct BorrowedApp {
    PocketOSApp& app;
    const PocketOSApp original;

    explicit BorrowedApp( PocketOS& os ) : app( os.state_->apps[os.state_->current_app] ), original( app ) {}

    ~BorrowedApp() { app = original; }
};
}


TEST( Graphics_NativeFrameCoverageAndFailureDamage ) {
    TestPlatformState platform;
    uint16_t storage[] = { 0xa55a, RED, RED, RED, RED, 0x5aa5 };
    auto os = make_os( platform );
    auto& g = os->state_->graphics;

    g.attach( storage + 1, 4, 2, 2 );

    PocketOSAppContext ctx( os.get(), "FENIX" );
    struct Probe {
        uint16_t initial;
        bool succeeds;
    };

    auto render = []( void* user, uint16_t* out ) {
        auto& p = *static_cast<Probe*>( user );
        p.initial = out[0];
        out[0] = GREEN;
        out[1] = BLUE;
        out[2] = WHITE;
        out[3] = RED;
        return p.succeeds;
    };
    Probe p{ 0, true };

    g.begin_frame();
    EXPECT_TRUE( ctx.draw_rgb565_frame( 2, 2, render, &p, true ) );
    EXPECT_EQ( p.initial, RED ); // complete-frame mode did not preclear

    const uint16_t painted[] = { GREEN, BLUE, WHITE, RED };
    EXPECT_TRUE( graphics_test::matches_rgb565( storage + 1, 4, 2, 2, 2, painted ) );
    EXPECT_TRUE( g.damage().valid );
    EXPECT_EQ( g.damage().w, 2 );
    EXPECT_EQ( g.damage().h, 2 );

    // Existing partial renderer semantics remain black before the callback.
    EXPECT_TRUE( ctx.draw_rgb565_frame( 2, 2, render, &p ) );
    EXPECT_EQ( p.initial, BLACK );
    EXPECT_TRUE( graphics_test::matches_rgb565( storage + 1, 4, 2, 2, 2, painted ) );

    // The full raw framebuffer must be restored by a subsequent clear,
    // including when preserved-clear history is enabled.
    g.clear( BLACK );

    const uint16_t blank[] = { BLACK, BLACK, BLACK, BLACK };
    EXPECT_TRUE( graphics_test::matches_rgb565( storage + 1, 4, 2, 2, 2, blank ) );
    p.succeeds = false;
    EXPECT_FALSE( ctx.draw_rgb565_frame( 2, 2, render, &p, true ) );
    EXPECT_TRUE( graphics_test::matches_rgb565( storage + 1, 4, 2, 2, 2, blank ) );
    EXPECT_TRUE( g.damage().valid );
    EXPECT_EQ( g.damage().w, 2 );
    EXPECT_EQ( g.damage().h, 2 );
    EXPECT_FALSE( ctx.draw_rgb565_frame( 1, 2, render, &p, true ) );
    EXPECT_EQ( storage[0], 0xa55a );
    EXPECT_EQ( storage[5], 0x5aa5 );
}

#if POCKET_OS_APP_FENIX
TEST( Fenix_SilkLifecycleOnNativePortrait ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto step = [&]() {
        platform.ms += 90;
        platform.us = platform.ms * 1000;
        os->loop();
    };

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "FENIX" ) );
    os->state_->silk.finish_motion( *os );
    step();
    step();
    EXPECT_STREQ( os->state_->apps[os->state_->current_app].id, "FENIX" );

    PocketOSEvent activate{};
#if POCKET_OS_FENIX_ISLAND
    const auto island = platform.fb;
    step();
    step();
    EXPECT_TRUE( platform.fb != island );
    // Island uses a sky gradient, not the original cube's gray background.
    EXPECT_TRUE( platform.fb.front() != 0x8410 );
    // SILK drag and release should not advance the scene, even when a
    // short drag is classified as a Tap.
    activate.type = PocketOSEventType::DragStart;
    pocketos::dispatch_shell_event( *os, activate );
    activate.type = PocketOSEventType::Drag;
    activate.dx = 24;
    pocketos::dispatch_shell_event( *os, activate );
    activate.type = PocketOSEventType::Tap;
    pocketos::dispatch_shell_event( *os, activate );
    activate.type = PocketOSEventType::DragEnd;
    pocketos::dispatch_shell_event( *os, activate );
    step();
    EXPECT_TRUE( platform.fb.front() != 0x8410 );
    activate.type = PocketOSEventType::DragStart;
    activate.dx = 0;
    pocketos::dispatch_shell_event( *os, activate );
    activate.type = PocketOSEventType::Tap;
    activate.x = 180;
    activate.y = 220;
    pocketos::dispatch_shell_event( *os, activate );
    step();
    EXPECT_EQ( platform.fb.front(), 0x8410 );
#endif
    const auto cube = platform.fb;
    step();
    step();
    EXPECT_TRUE( platform.fb != cube );
    activate.type = PocketOSEventType::KeyActivate;
    pocketos::dispatch_shell_event( *os, activate );
    step();

    bool red = false, green = false, gold = false;

    for ( uint16_t pixel : platform.fb ) {
        red |= pixel == RED;
        green |= pixel == GREEN;
        gold |= pixel == 0xfea0;
    }

    EXPECT_TRUE( red && green && gold );

    const auto paths = platform.fb;
    step();
    EXPECT_TRUE( platform.fb == paths );
    activate.type = PocketOSEventType::Tap;
    activate.x = 180;
    activate.y = 220;
    pocketos::dispatch_shell_event( *os, activate );
    step();
    EXPECT_TRUE( platform.fb != paths );
    activate.type = PocketOSEventType::SwipeUp;
    activate.y = os->state_->graphics.height() / 2;
    activate.dy = activate.y - ( os->state_->graphics.height() - 1 );
    pocketos::dispatch_shell_event( *os, activate );
    step();
    EXPECT_STREQ( os->state_->apps[os->state_->current_app].id, "LAUNCHER" );
#if POCKET_OS_FENIX_ISLAND
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "FENIX" ) );
    os->state_->silk.finish_motion( *os );
    step();
    step();
    EXPECT_TRUE( platform.fb.front() != 0x8410 );
#endif
}
#endif

// RC1 tests/pocket_os_loop.cpp: catalogue count updated from 28 to 31
// for the current full linux_sdl profile. Other assertions unchanged.
TEST( CoreLoop_SchedulesAndPresents ) {
    TestPlatformState st;
    auto os = make_os( st );

    st.blits = 0;

    for ( int i = 0; i < 80; ++i ) {
        st.ms += 20;
        st.us = st.ms * 1000;
        os->loop();
    }

    EXPECT_TRUE( st.blits > 0 );
    EXPECT_TRUE( os->state_->fps > 0 );
    EXPECT_EQ( os->state_->service_registry.get_int( "/APPMGR/count" ),
        32 + POCKET_OS_APP_ALARM + POCKET_OS_APP_FENIX + POCKET_OS_APP_TEXT );
    EXPECT_EQ( os->state_->service_registry.get_int( "/SYSINFO/driver_count" ), 7 );
    EXPECT_EQ( os->state_->service_registry.get_int( "/SYSINFO/service_count" ), 10 );
    EXPECT_TRUE( os->state_->service_registry.get_int( "/SYSINFO/state_bytes" ) > 0 );
}

// All hosted app metadata and telemetry must leave room for late service updates.
TEST( CoreRegistry_FullCatalogueLeavesServiceHeadroom ) {
    TestPlatformState st;
    auto os = make_os( st );
    auto& registry = os->state_->service_registry;

    EXPECT_TRUE( registry.size() + 32u < POCKETOS_SERVICE_REGISTRY_CAPACITY );
    EXPECT_TRUE( registry.set( "/TEST/late_service", PocketOSValue::integer( 123 ), st.ms ) );
    EXPECT_EQ( registry.get_int( "/TEST/late_service" ), 123 );
}

// RC1 tests/pocket_os_core_beep.cpp: original assertions unchanged.
TEST( CoreBeep_RoutesThroughAudioService ) {
    TestPlatformState st;
    auto os = make_os( st );

    os->app_beep( 777, 31 );

    pocketos::ServiceContext c( os.get(), "AUDIO" );
    pocketos::service_audio_update( c );
    EXPECT_EQ( st.tones, 1 );
    EXPECT_EQ( st.last_hz, 777 );
    EXPECT_EQ( st.last_ms, 31 );
}

// RC1 tests/pocket_os_core_alert.cpp: original assertions unchanged.
TEST( CoreAlert_IsSemanticShellState ) {
    TestPlatformState st;
    auto os = make_os( st );

    os->app_alert( "AIR", "WiFi", "3 found", 1500, 0 );
    EXPECT_TRUE( os->state_->silk.view().alert_active );
    EXPECT_STREQ( os->state_->silk.view().alert_source, "AIR" );
    EXPECT_STREQ( os->state_->silk.view().alert_title, "WiFi" );
    EXPECT_STREQ( os->state_->silk.view().alert_message, "3 found" );
    EXPECT_EQ( os->state_->silk.view().alert_duration, 1500u );
    os->state_->graphics.begin_frame();
    pocketos::render_shell_overlay( *os );
    EXPECT_TRUE( os->state_->graphics.damage().valid );
}


// Batch 5: RC1 tests/pocket_os_contract_boundaries.cpp.
// REPL names migrated to CONSOLE; pointer-null assertions retain semantics.
namespace {
class BoundaryProbe final : public pocketos::PocketGUIObject {
public:

    BoundaryProbe() : PocketGUIObject( { 0, 0, 1, 1 } ) {}

    void render( PocketOSAppContext& ) override {}
};

int bounded_http( void*, const char*, const char*, const char*, char* output, size_t capacity ) {
    for ( size_t i = 0; i < capacity; ++i )
        output[i] = 'H';
    return 200;
}

bool bounded_storage_read( void*, const char*, void* output, size_t capacity, size_t* size ) {
    memset( output, 0xA5, capacity );
    if ( size ) *size = capacity;
    return true;
}
}


TEST( AppContract_CompatibilityAndManifestSemantics ) {
    PocketOSAppManifest manifest = {
        "Probe",
        POCKETOS_VERSION,
        POCKETOS_VERSION,
        PocketOSCapabilityVideo | PocketOSCapabilityTouch,
        PocketOSCapabilityAudioOut,
    };
    EXPECT_TRUE( pocket_os_app_compatibility( manifest,
                     PocketOSCapabilityVideo | PocketOSCapabilityTouch | PocketOSCapabilityButtons ) ==
        PocketOSAppCompatibility::Compatible );
    EXPECT_TRUE( pocket_os_app_compatibility( manifest, PocketOSCapabilityVideo | PocketOSCapabilityTouch ) ==
        PocketOSAppCompatibility::Compatible );
    EXPECT_TRUE( pocket_os_app_compatibility( manifest, PocketOSCapabilityVideo ) ==
        PocketOSAppCompatibility::MissingRequiredCapability );
    manifest.required_capabilities = PocketOSCapabilityVideo;
    manifest.minimum_os_version = { POCKETOS_VERSION_MAJOR + 1, 0, 0 };
    EXPECT_TRUE( pocket_os_app_compatibility( manifest, PocketOSCapabilityVideo ) ==
        PocketOSAppCompatibility::MinimumOSVersionTooHigh );

    size_t count = 0;
    PocketOSApp* apps = pocket_os_default_apps( count );

    EXPECT_TRUE( count <= POCKETOS_MAX_APPS );

    for ( size_t i = 0; i < count; ++i ) {
        EXPECT_TRUE( apps[i].manifest.display_name != nullptr );
        EXPECT_TRUE(
            pocket_os_app_compatibility( apps[i].manifest ) == PocketOSAppCompatibility::Compatible );
    }

    TestPlatformState platform;
    auto os = make_os( platform );

    EXPECT_TRUE( os->state_->driver_count <= POCKETOS_DRIVER_CAPACITY );
    EXPECT_TRUE( os->state_->service_count <= POCKETOS_SERVICE_CAPACITY );
}

TEST( PosPackage_EnforcesBoundedGraphicsOnlyTrustModel ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    const char valid[] = "# package\ngfx reset\ngui label -1 4 small #ffff \"OK\"\n";

    EXPECT_TRUE( pocket_os_console_execute_package( *os, valid, sizeof( valid ) - 1 ) );

    const char privileged[] = "core fps 60\n";
    EXPECT_FALSE( pocket_os_console_execute_package( *os, privileged, sizeof( privileged ) - 1 ) );

    const char malformed[] = "gui label \"unterminated\n";
    EXPECT_FALSE( pocket_os_console_execute_package( *os, malformed, sizeof( malformed ) - 1 ) );

    char long_line[POCKETOS_CONSOLE_LINE_BYTES + 8];
    memset( long_line, 'x', sizeof( long_line ) );
    memcpy( long_line, "gfx ", 4 );
    EXPECT_FALSE( pocket_os_console_execute_package( *os, long_line, sizeof( long_line ) ) );

    char oversized[POCKETOS_POS_MAX_BYTES + 1] = {};
    EXPECT_FALSE( pocket_os_console_execute_package( *os, oversized, sizeof( oversized ) ) );

    char exact[POCKETOS_POS_MAX_BYTES];

    for ( size_t i = 0; i < sizeof( exact ); i += 2 ) {
        exact[i] = '#';
        exact[i + 1] = '\n';
    }

    EXPECT_TRUE( pocket_os_console_execute_package( *os, exact, sizeof( exact ) ) );
}

TEST( Bounds_GUIAnimationsHistoryAndButtonsReachExactMaximum ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext context( os.get(), "VIDEO" );
    pocketos::PocketGUIContainer container;
    BoundaryProbe children[pocketos::PocketGUIContainer::MAX_CHILDREN + 1];

    for ( int i = 0; i < pocketos::PocketGUIContainer::MAX_CHILDREN; ++i )
        EXPECT_TRUE( container.add_child( children[i] ) );

    EXPECT_FALSE( container.add_child( children[pocketos::PocketGUIContainer::MAX_CHILDREN] ) );

    constexpr const char* options[] = { "0", "1", "2", "3", "4", "5", "must be ignored" };
    pocketos::PocketGUIChoice choice( { 0, 0, 140, 40 }, options, 7, 0 );
    PocketOSEvent choice_tap;

    choice_tap.type = PocketOSEventType::Tap;
    choice_tap.x = 139;
    choice_tap.y = 20;
    EXPECT_TRUE( choice.event( context, choice_tap ) );
    EXPECT_EQ( choice.selected(), pocketos::PocketGUIChoice::MAX_OPTIONS - 1 );

    float properties[POCKETOS_ANIMATION_CAPACITY + 1] = {};

    for ( size_t i = 0; i < POCKETOS_ANIMATION_CAPACITY; ++i )
        context.animate( properties[i], 1.0f, 1000 );

    context.animate( properties[POCKETOS_ANIMATION_CAPACITY], 2.0f, 1000 );
    EXPECT_EQ( static_cast<int>( properties[POCKETOS_ANIMATION_CAPACITY] ), 2 );

    for ( size_t i = 0; i < POCKETOS_CONSOLE_HISTORY_CAPACITY + 1; ++i ) {
        memcpy( os->state_->hw.console_text, "version", 7 );
        os->state_->hw.console_text_length = 7;
        os->state_->hw.console_submit_count = 1;
        pocketos::update_console( *os );
    }

    EXPECT_EQ( os->state_->console_history_count, POCKETOS_CONSOLE_HISTORY_CAPACITY );
    os->platform_.button_count = POCKETOS_MAX_BUTTONS;

    for ( size_t i = 0; i < POCKETOS_MAX_BUTTONS; ++i )
        os->state_->hw.button_press_count[i] = 1;

    pocketos::DriverContext driver( os.get(), "INPUT" );
    pocketos::driver_input_update( driver );

    pocketos::ServiceContext service( os.get(), "INPUT" );
    pocketos::service_input_update( service );
    EXPECT_EQ( os->state_->service_registry.get_int( "/INPUT/total_presses" ),
        static_cast<int>( POCKETOS_MAX_BUTTONS ) );
}

TEST( Bounds_IPCPrivateMemoryStringsAndRingWrap ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext sender( os.get(), "EVENTTX" );
    PocketOSAppContext receiver( os.get(), "EVENTRX" );

    EXPECT_TRUE( sender.private_memory( POCKETOS_PRIVATE_MEMORY_BYTES ) != nullptr );
    EXPECT_TRUE( sender.private_memory( POCKETOS_PRIVATE_MEMORY_BYTES + 1 ) == nullptr );

    char payload[POCKETOS_IPC_PAYLOAD_BYTES * 2];
    memset( payload, 'P', sizeof( payload ) );
    payload[sizeof( payload ) - 1] = 0;

    for ( size_t i = 0; i < POCKETOS_IPC_MESSAGE_CAPACITY + 1; ++i )
        EXPECT_TRUE( sender.publish( "EVENTRX", "boundary", payload ) );

    PocketOSIPCMessage message;
    EXPECT_TRUE( receiver.read_message( 0, message ) );
    EXPECT_EQ( message.sequence, static_cast<uint32_t>( 2 ) );
    EXPECT_EQ( strlen( message.payload ), POCKETOS_IPC_PAYLOAD_BYTES - 1 );

    PocketOSAppContext long_id( os.get(), "THIS_APPLICATION_IDENTIFIER_IS_TOO_LONG" );
    EXPECT_TRUE( long_id.private_memory() == nullptr );
    EXPECT_FALSE( long_id.publish( "EVENTRX", "boundary", "denied" ) );

    const PocketOSValue bounded =
        PocketOSValue::string( "This string is deliberately much longer than forty bytes" );
    EXPECT_EQ( strlen( bounded.s ), sizeof( bounded.s ) - 1 );
}

TEST( Bounds_StorageAndHTTPRespectExactCallerCapacity ) {
    TestPlatformState hooks;
    PocketOSPlatform platform = make_platform( hooks );

    platform.network_http = bounded_http;
    platform.storage_read = bounded_storage_read;

    PocketOS os( platform );
    EXPECT_TRUE( os.init() );

    PocketOSAppContext app( &os, "APPSTORE" );
    char http[8] = {};

    EXPECT_EQ( app.http_get( "http://example.invalid", http, sizeof( http ) ), 200 );
    EXPECT_EQ( http[sizeof( http ) - 1], 0 );

    unsigned char storage[8] = {};
    size_t size = 0;

    EXPECT_TRUE( app.read_file( "exact.bin", storage, sizeof( storage ), size ) );
    EXPECT_EQ( size, sizeof( storage ) );
    EXPECT_EQ( storage[sizeof( storage ) - 1], 0xA5 );
}


// Batch 6: RC1 tests/pocket_os_gui.cpp, pocket_os_gui_objects.cpp,
// pocket_os_gui_render_icon.cpp; original assertions retained.
TEST( GUI_UsesCoreGraphicsOnly ) {
    TestPlatformState st;
    auto os = make_os( st );
    auto& s = *os->state_;

    st.blits = 0;
    s.graphics.begin_frame();
    pocketos::gui_page( *os, "TITLE", "SUB" );
    pocketos::gui_panel( *os, 10, 80, 100, 60, 12, true );
    pocketos::gui_button( *os, 20, 160, 100, 50, "OK", false, true );
    pocketos::gui_progress( *os, 20, 230, 200, 0.5f, 0, true );
    EXPECT_TRUE( s.graphics.damage().valid );
    EXPECT_EQ( st.blits, 0 );
    pocketos::driver_video_present( *os );
    EXPECT_EQ( st.blits, 1 );
}

TEST( GUI_ListScrolls ) {
    TestPlatformState st;
    auto os = make_os( st );
    PocketOSListViewState s;

    s.selected = 8;

    auto l = pocketos::gui_list_begin( *os, s, "LIST", "TEST", 20, 56 );
    EXPECT_TRUE( l.last >= l.first );
    EXPECT_TRUE( s.target_scroll > 0 );

    PocketOSEvent e;
    e.type = PocketOSEventType::SwipeUp;
    EXPECT_TRUE( pocketos::gui_list_event( *os, s, e, 20 ) );
    EXPECT_EQ( s.selected, 9 );
}


namespace {
class GUIProbe final : public pocketos::PocketGUIObject {
public:

    explicit GUIProbe( pocketos::PocketGUIRect bounds ) : PocketGUIObject( bounds ) {}

    void render( PocketOSAppContext& context ) override {
        ++renders;
        context.pixel( bounds_.x, bounds_.y, 0xFFFF );
    }

    int renders = 0;
};

void capture_gui_value( PocketOSAppContext&, float value, void* user ) {
    *static_cast<float*>( user ) = value;
}
}


TEST( GUIObjects_ContainerAlignsAndRendersChildren ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext context( os.get(), "VIDEO" );
    pocketos::PocketGUIContainer root( { 10, 20, 100, 80 } );
    GUIProbe child( { 0, 0, 20, 10 } );

    EXPECT_TRUE( root.add_child( child, 5, 6, pocketos::PocketGUIAlign::NorthEast ) );
    os->state_->graphics.begin_frame();
    root.render( context );

    const auto bounds = child.bounds();
    EXPECT_EQ( bounds.x, 85 );
    EXPECT_EQ( bounds.y, 26 );
    EXPECT_EQ( child.renders, 1 );
    EXPECT_TRUE( os->state_->graphics.damage().valid );

    // Same alignment contract on a tiny surface: every pixel, including
    // the ones outside the child, must match. Hidden children draw nothing.
    constexpr uint16_t B = 0x1234, W = 0xFFFF;
    constexpr uint16_t expected[] = { B, B, B, B, B, B, W, B, B, B, B, B };
    auto& g = os->state_->graphics;

    g.attach( platform.fb.data(), 12, 4, 3 );
    g.clear( B );

    pocketos::PocketGUIContainer tiny( { 0, 0, 4, 3 } );
    GUIProbe marker( { 0, 0, 1, 1 } );

    EXPECT_TRUE( tiny.add_child( marker, 1, 1, pocketos::PocketGUIAlign::NorthEast ) );
    tiny.render( context );
    EXPECT_TRUE( graphics_test::matches_rgb565( g.pixels(), 12, 4, 3, 4, expected ) );

    constexpr uint16_t hidden[] = { B, B, B, B, B, B, B, B, B, B, B, B };
    g.clear( B );
    marker.set_visible( false );
    tiny.render( context );
    EXPECT_TRUE( graphics_test::matches_rgb565( g.pixels(), 12, 4, 3, 4, hidden ) );
    EXPECT_EQ( marker.renders, 1 );
}

TEST( GUIObjects_ToggleAndSliderDispatchValues ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext context( os.get(), "VIDEO" );
    float captured = -1.0f;

    pocketos::PocketGUIToggle toggle( { 10, 10, 94, 36 }, false, capture_gui_value, &captured );
    PocketOSEvent tap;

    tap.type = PocketOSEventType::Tap;
    tap.x = 20;
    tap.y = 20;
    EXPECT_TRUE( toggle.event( context, tap ) );
    EXPECT_TRUE( toggle.value() );
    EXPECT_EQ( static_cast<int>( captured ), 1 );

    pocketos::PocketGUISlider slider(
        { 10, 60, 200, 52 }, 50.0f, 5.0f, 100.0f, 5.0f, capture_gui_value, &captured );
    tap.x = 209;
    tap.y = 80;
    EXPECT_TRUE( slider.event( context, tap ) );
    EXPECT_EQ( static_cast<int>( captured ), 100 );
}

TEST( PocketGUIToggle_ModelTimingRetargetAndClockWrap ) {
    using pocketos::ToggleModel;
    ToggleModel a, b( true );

    EXPECT_FALSE( a.value() );
    EXPECT_EQ( a.progress(), 0.0f );
    EXPECT_EQ( b.progress(), 1.0f );
    EXPECT_FALSE( a.moving() );
    a.set_value( true, 100 );
    EXPECT_TRUE( a.value() );
    EXPECT_TRUE( a.moving() );
    EXPECT_EQ( a.visual(), 0.0f );
    a.update( 145, true );
    EXPECT_EQ( a.progress(), 0.25f );
    EXPECT_EQ( a.visual(), 0.15625f );
    a.update( 190, true );
    EXPECT_EQ( a.visual(), 0.5f );
    a.set_value( false, 190 );
    EXPECT_FALSE( a.value() );
    EXPECT_EQ( a.visual(), 0.5f );
    a.update( 235, true );
    EXPECT_EQ( a.progress(), 0.375f );
    a.set_value( false, 235 ); // repeating target does not restart motion
    a.update( 370, true );
    EXPECT_EQ( a.visual(), 0.0f );
    EXPECT_FALSE( a.moving() );
    EXPECT_TRUE( b.value() );
    EXPECT_EQ( b.visual(), 1.0f );

    // Retarget without a preceding render; elapsed time is still accounted for.
    a.set_value( true, 400 );
    a.set_value( false, 490 );
    EXPECT_EQ( a.progress(), 0.5f );
    a.update( 500, false );
    EXPECT_EQ( a.progress(), 0.0f );
    EXPECT_FALSE( a.moving() );
    a.set_value( true, 500, false );
    EXPECT_TRUE( a.value() );
    EXPECT_EQ( a.visual(), 1.0f );
    EXPECT_FALSE( a.moving() );
    a.set_value( false, 0xfffffff0u );
    a.update( 0x4au, true ); // 90 ms through uint32_t wrap
    EXPECT_EQ( a.visual(), 0.5f );
    a.update( 0xa4u, true );
    EXPECT_EQ( a.progress(), 0.0f );
    EXPECT_FALSE( a.moving() );

    float previous = 0;
    a.set_value( true, 1000 );

    for ( uint32_t t = 1000; t <= 1180; ++t ) {
        a.update( t, true );
        EXPECT_TRUE( a.visual() >= previous && a.visual() <= 1.0f );
        previous = a.visual();
    }

    EXPECT_EQ( a.visual(), 1.0f );
    EXPECT_FALSE( a.moving() );
}

TEST( PocketGUIToggle_GeometryIsCenteredInsetAndBounded ) {
    using pocketos::toggle_geometry;

    for ( int h : { 11, 36, 74, 108, 172, 400 } ) {
        for ( int w : { 17, 35, 94, 180, 360 } ) {
            const auto g = toggle_geometry( 100, 50, w, h );
            EXPECT_TRUE( g.h >= 7 && g.h % 2 == 1 );
            EXPECT_TRUE( g.w * 4 >= g.h * 7 - 2 && g.w * 4 <= g.h * 7 + 2 );
            EXPECT_TRUE( g.x >= 102 && g.y >= 52 );
            EXPECT_TRUE( g.x + g.w <= 100 + w - 2 && g.y + g.h <= 50 + h - 2 );
            EXPECT_TRUE( g.thumb_radius < g.radius && g.thumb_radius > 0 );
            EXPECT_TRUE( g.left() - g.thumb_radius > g.x );
            EXPECT_TRUE( g.right() + g.thumb_radius < g.x + g.w - 1 );
        }
    }

    EXPECT_EQ( toggle_geometry( 0, 0, 8, 8 ).h, 0 );
    EXPECT_EQ( toggle_geometry( 0, 0, -1, 50 ).h, 0 );
    EXPECT_EQ( toggle_geometry( 0, 0, 100, 0 ).h, 0 );
}

TEST( PocketGUIToggle_RenderThemesAndLocalEventState ) {
    using namespace pocketos;
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext c( os.get(), "VIDEO" );
    auto* state = os->state_;

    os->set_animations_enabled( true );

    struct Capture {
        int calls = 0;
        float value = -1;
    } capture;
    PocketGUIToggle a(
        { 10, 10, 180, 108 }, false,
        []( PocketOSAppContext&, float value, void* user ) {
            auto& record = *static_cast<Capture*>( user );
            ++record.calls;
            record.value = value;
        },
        &capture );
    PocketGUIToggle b( { 10, 135, 180, 108 }, true );
    const auto g = toggle_geometry( 10, 10, 180, 108 );
    auto pixel = [&]( int x, int y ) { return platform.fb[y * c.width() + x]; };
    auto frame = [&]() {
        state->graphics.begin_frame();
        state->graphics.clear( c.theme_color( PocketOSThemeColor::Surface ) );
        a.render_on( c, c.theme_color( PocketOSThemeColor::Surface ) );
        b.render_on( c, c.theme_color( PocketOSThemeColor::Surface ) );
    };
    const auto white = c.rgb565( 255, 255, 255 );

    for ( bool dark : { false, true } ) {
        state->theme_dark = dark;
        a.set_value( c, false, false );
        frame();

        const auto off = c.theme_color( PocketOSThemeColor::TextMuted );
        const auto on = c.theme_color( PocketOSThemeColor::Accent );

        EXPECT_EQ( pixel( g.center_x(), g.y + 1 ), off );
        EXPECT_EQ( pixel( g.left(), g.center_y() ), white );
        EXPECT_EQ( pixel( g.x, g.y ), c.theme_color( PocketOSThemeColor::Surface ) );

        PocketOSEvent e{ PocketOSEventType::Tap, 11, 11 }; // whole hit area
        EXPECT_TRUE( a.event( c, e ) );
        EXPECT_TRUE( a.value() );
        EXPECT_EQ( capture.value, 1.0f );
        EXPECT_EQ( a.model().progress(), 0.0f );
        platform.ms += 90;
        frame();
        EXPECT_EQ( a.model().visual(), 0.5f );
        EXPECT_EQ( pixel( g.center_x(), g.center_y() ), white );
        EXPECT_TRUE( pixel( g.center_x(), g.y + 1 ) != off && pixel( g.center_x(), g.y + 1 ) != on );
        EXPECT_TRUE( b.value() );
        EXPECT_EQ( b.model().visual(), 1.0f );
        platform.ms += 90;
        frame();
        EXPECT_EQ( pixel( g.right(), g.center_y() ), white );
        EXPECT_EQ( pixel( g.center_x(), g.y + 1 ), on );
        EXPECT_FALSE( a.model().moving() );
        EXPECT_TRUE( a.event( c, e ) );
        platform.ms += 50;
        frame();
        os->set_animations_enabled( false );
        frame();
        EXPECT_FALSE( a.value() );
        EXPECT_FALSE( a.model().moving() );
        EXPECT_EQ( pixel( g.center_x(), g.y + 1 ), off );
        EXPECT_TRUE( a.event( c, e ) );
        frame();
        EXPECT_TRUE( a.value() );
        EXPECT_FALSE( a.model().moving() );
        EXPECT_EQ( pixel( g.center_x(), g.y + 1 ), on );
        os->set_animations_enabled( true );
    }

    EXPECT_EQ( capture.calls, 6 );

    PocketOSEvent tap{ PocketOSEventType::Tap, 190, 20 };
    EXPECT_FALSE( a.event( c, tap ) );
    tap.x = 20;
    tap.type = PocketOSEventType::Drag;
    EXPECT_FALSE( a.event( c, tap ) );
    tap.type = PocketOSEventType::Tap;
    a.set_visible( false );
    EXPECT_FALSE( a.event( c, tap ) );
    EXPECT_EQ( capture.calls, 6 );
    state->graphics.clear( 0x1234 );
    a.render( c );
    EXPECT_EQ( pixel( g.center_x(), g.center_y() ), 0x1234 );
    a.set_visible( true );

    // Destroying a moving stack control cannot leave a registered float
    // pointer in Core's scheduler. The legacy immediate draw shares its art.
    auto active_slots = [&]() {
        int count = 0;

        for ( const auto& slot : state->animation_slots )
            if ( slot.active ) ++count;

        return count;
    };
    const int before = active_slots();

    {
        PocketGUIToggle temp( { 20, 20, 94, 36 }, false );
        temp.set_value( c, true );
        EXPECT_TRUE( temp.model().moving() );
        EXPECT_EQ( active_slots(), before );
    }

    platform.ms += 200;
    update_animations( *os );
    EXPECT_TRUE( active_slots() <= before );

    PocketOSAppContext current( os.get(), state->apps[state->current_app].id );
    state->graphics.clear( current.theme_color( PocketOSThemeColor::Background ) );
    current.gui_toggle( 20, 20, 94, true );

    const auto legacy = platform.fb;
    state->graphics.clear( current.theme_color( PocketOSThemeColor::Background ) );

    PocketGUIToggle same( { 20, 20, 94, 36 }, true );
    same.render( current );
    EXPECT_TRUE( platform.fb == legacy );
}

TEST( GUIObjects_ChoiceRendersAndSelectsAnOption ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext context( os.get(), "ANIMATION" );
    float captured = -1.0f;
    constexpr const char* OPTIONS[] = { "DIRECT", "SMOOTH", "NONE" };
    pocketos::PocketGUIChoice choice( { 18, 80, 332, 56 }, OPTIONS, 3, 0, capture_gui_value, &captured );

    os->state_->graphics.begin_frame();
    choice.render( context );
    EXPECT_TRUE( os->state_->graphics.damage().valid );

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 184;
    tap.y = 108;
    EXPECT_TRUE( choice.event( context, tap ) );
    EXPECT_EQ( choice.selected(), 1 );
    EXPECT_EQ( static_cast<int>( captured ), 1 );
}

TEST( Graphics_Mono1Bpp32x32ReadableExpectedImage ) {
    using namespace pocketos;
    static const char* EXPECTED[32] = { "................................",
        "................................", "................................",
        "................................", "...............##...............",
        "..............####..............", ".............######.............",
        "............########............", "...........###....###...........",
        "..........###......###..........", ".........###........###.........",
        "........###..........###........", ".......###............###.......",
        "......###..............###......", ".....###................###.....",
        "....########################....", "....########################....",
        ".....###................###.....", "......###..............###......",
        ".......###............###.......", "........###..........###........",
        ".........###........###.........", "..........###......###..........",
        "...........###....###...........", "............########............",
        ".............######.............", "..............####..............",
        "...............##...............", "................................",
        "................................", "................................",
        "................................" };
    uint8_t bits[32 * 32 / 8] = {};

    for ( int y = 0; y < 32; ++y )
        for ( int x = 0; x < 32; ++x )
            if ( EXPECTED[y][x] == '#' ) {
                const int bit = y * 32 + x;
                bits[bit / 8] |= static_cast<uint8_t>( 1u << ( 7 - ( bit & 7 ) ) );
            }

    const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask1Bpp, 32, 32, sizeof( bits ), bits };
    const PocketOSImage image{ PocketOSImageType::Mask, &surface };
    uint16_t fb[32 * 32] = {};
    Graphics g;

    g.attach( fb, 32 * 32, 32, 32 );
    g.image( image, 0, 0, 1, 0xFFFF );

    for ( int y = 0; y < 32; ++y )
        for ( int x = 0; x < 32; ++x )
            EXPECT_EQ( fb[y * 32 + x], EXPECTED[y][x] == '#' ? 0xFFFF : 0x0000 );
}

TEST( GUI_RenderIconChipSupportsCutoutIcons ) {
    static const uint8_t BITS[32 * 32 / 8] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x03, 0xC0, 0x03, 0x00, 0x07, 0xE0, 0x07, 0x00, 0x0F,
        0xF0, 0x0F, 0x00, 0x1F, 0xF8, 0x1F, 0x00, 0x3F, 0xFC, 0x3F, 0x00, 0x7F, 0xFE, 0x7F, 0x00, 0xFF, 0xFF,
        0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x7F, 0xFE, 0x7F, 0x00, 0x3F, 0xFC, 0x3F, 0x00, 0x1F, 0xF8, 0x1F,
        0x00, 0x0F, 0xF0, 0x0F, 0x00, 0x07, 0xE0, 0x07, 0x00, 0x03, 0xC0, 0x03, 0x00, 0x01, 0x80, 0x01 };
    const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask1Bpp, 32, 32, sizeof( BITS ), BITS };
    const PocketOSImage image{ PocketOSImageType::Mask, &surface };

    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext context( os.get(), "TEST" );

    context.clear( 0x0123 );
    context.draw_icon_chip( image, 32, 32, 20, 0xF800, 0x0123, 24 );

    auto* pixels = os->state_->graphics.pixels();
    const int stride = os->state_->graphics.stride();

    EXPECT_EQ( pixels[0], 0x0123 );
    EXPECT_EQ( pixels[32 * stride + 32], 0x0123 );
    EXPECT_EQ( pixels[32 * stride + 16], 0xF800 );

    // A one-pixel cutout on an exact radius-two disk, with all untouched
    // background pixels included in the independent expected image.
    constexpr uint16_t B = 0x0123, R = 0xF800;
    constexpr uint16_t expected[] = { B, B, B, B, B, B, B, B, B, B, R, B, B, B, B, B, R, R, R, B, B, B, R, R,
        B, R, R, B, B, B, R, R, R, B, B, B, B, B, R, B, B, B, B, B, B, B, B, B, B };
    const uint8_t bit = 0x80;
    const PocketOSSurface dot{ PocketOSSurfaceFormat::Mask1Bpp, 1, 1, 1, &bit };
    const PocketOSImage cutout{ PocketOSImageType::Mask, &dot };
    auto& g = os->state_->graphics;

    g.attach( platform.fb.data(), 49, 7, 7 );
    context.clear( B );
    context.draw_icon_chip( cutout, 3, 3, 2, R, B, 1 );
    EXPECT_TRUE( graphics_test::matches_rgb565( g.pixels(), 49, 7, 7, 7, expected ) );
}


// Batch 7: RC1 tests/pocket_os_shell_experience.cpp.
// Historical lifecycle assertions retained; visual and catalogue oracles migrated
// to the current Silk boot and linux_sdl app order after CI exposed drift.
namespace {

int color_count( const pocketos::Graphics& graphics, uint16_t color ) {
    int count = 0;
    const size_t pixels = static_cast<size_t>( graphics.width() ) * graphics.height();

    for ( size_t i = 0; i < pixels; ++i ) {
        if ( graphics.pixels()[i] == color ) ++count;
    }

    return count;
}

void touch_swipe( TestPlatformState& platform, PocketOS& os, int from_x, int from_y, int to_x, int to_y ) {
    auto* state = os.state_;
    state->hw.touching = true;
    state->hw.touch_x = static_cast<uint16_t>( from_x );
    state->hw.touch_y = static_cast<uint16_t>( from_y );
    platform.ms += 20;
    platform.us = platform.ms * 1000;
    os.loop();

    state->hw.touch_x = static_cast<uint16_t>( to_x );
    state->hw.touch_y = static_cast<uint16_t>( to_y );
    platform.ms += 120;
    platform.us = platform.ms * 1000;
    os.loop();

    state->hw.touching = false;
    platform.ms += 20;
    platform.us = platform.ms * 1000;
    os.loop();
}

} // namespace


TEST( BootScreen_StagesResourcesAndFadesToLauncher ) {
    TestPlatformState platform;
    auto os = make_booting_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( state->boot_active );
    EXPECT_EQ( state->driver_count, 7u );
    EXPECT_EQ( state->service_count, 10u );

    // RC1 used a themed grid of status icons: AccentHigh and
    // mix565(BackgroundLow, StandardLow, 45) at t=0, StandardHigh at
    // t=100 ms. That historical visual oracle fails on the current
    // circuit/portal/wordmark animation (a39308b, CI run 49237415776).
    // Preserve the lifecycle assertions and qualify the current visual phases.
    const uint16_t black = pocketos::rgb565( 0, 0, 0 );
    const uint16_t paper = pocketos::rgb565( 253, 253, 253 );
    const uint16_t blue = pocketos::rgb565( 38, 151, 255 );
    const size_t count = static_cast<size_t>( state->graphics.width() ) * state->graphics.height();
    auto render_at = [&]( uint32_t time ) {
        platform.ms = time;
        platform.us = time * 1000;
        pocketos::update_boot( *os );
        state->graphics.begin_frame();
        pocketos::render_boot( *os );
    };

    render_at( 0 );
    EXPECT_EQ( static_cast<size_t>( color_count( state->graphics, black ) ), count );
    render_at( 200 );
    EXPECT_TRUE( color_count( state->graphics, blue ) > 0 );
    EXPECT_TRUE( color_count( state->graphics, black ) > 0 );
    EXPECT_FALSE( state->boot_sound_played );
    render_at( 1000 );
    EXPECT_TRUE( color_count( state->graphics, black ) > 0 );
    EXPECT_TRUE( color_count( state->graphics, paper ) > 0 );
    EXPECT_TRUE( state->boot_sound_played );
    render_at( 1600 );
    EXPECT_EQ( color_count( state->graphics, black ) < static_cast<int>( count ), true );
    EXPECT_TRUE( color_count( state->graphics, paper ) > static_cast<int>( count / 2 ) );
    EXPECT_TRUE( color_count( state->graphics, blue ) > 0 );

    const uint16_t complete = pocketos::mix565( paper, pocketos::rgb565( 69, 126, 177 ), 210 );
    const uint16_t faint = pocketos::mix565( paper, pocketos::rgb565( 112, 112, 112 ), 70 );

    EXPECT_TRUE( color_count( state->graphics, complete ) > 0 );
    EXPECT_TRUE( color_count( state->graphics, faint ) > 0 );
    EXPECT_TRUE( state->boot_active );

    finish_boot( platform, *os );
    EXPECT_TRUE( state->boot_fade >= 0.999f );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
}

TEST( Animation_LerpsDelayedPropertiesAndHonoursDisableSetting ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    float value = 0.0f;

    pocketos::animate( *os, &value, 1.0f, 100, 40 );

    platform.ms += 20;
    pocketos::update_animations( *os );
    EXPECT_EQ( static_cast<int>( value * 100.0f ), 0 );
    platform.ms += 70;
    pocketos::update_animations( *os );
    EXPECT_EQ( static_cast<int>( value * 100.0f ), 50 );
    platform.ms += 60;
    pocketos::update_animations( *os );
    EXPECT_EQ( static_cast<int>( value * 100.0f ), 100 );

    float delayed = 0.0f;
    pocketos::animate( *os, &value, 0.5f, 1000 );
    pocketos::animate( *os, &delayed, 0.75f, 1000, 3000 );
    os->set_animations_enabled( false );
    EXPECT_EQ( value, 0.5f );
    EXPECT_EQ( delayed, 0.75f );
    pocketos::animate( *os, &value, 0.25f, 1000 );
    EXPECT_EQ( static_cast<int>( value * 100.0f ), 25 );

    for ( const auto& slot : os->state_->animation_slots )
        EXPECT_FALSE( slot.active );

    os->set_animations_enabled( true );
    platform.ms += 5000;
    pocketos::update_animations( *os );
    EXPECT_EQ( value, 0.25f );
    EXPECT_EQ( delayed, 0.75f );
}

TEST( Shell_TouchSwipesKeepActiveAppAndOpenQuickActions ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    // HOME owns horizontal paging; a swipe in an app must not switch apps.
    touch_swipe( platform, *os, 30, 220, 330, 220 );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    touch_swipe( platform, *os, 330, 220, 30, 220 );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "CORE" ) );
    state->silk.finish_motion( *os );
    touch_swipe( platform, *os, 30, 220, 330, 220 );
    EXPECT_STREQ( state->apps[state->current_app].id, "CORE" );
    touch_swipe( platform, *os, 330, 220, 30, 220 );
    EXPECT_STREQ( state->apps[state->current_app].id, "CORE" );
    touch_swipe( platform, *os, 180, 430, 180, 80 );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    touch_swipe( platform, *os, 180, 12, 180, 280 );
    EXPECT_TRUE( state->silk.view().quick_actions_open );
    touch_swipe( platform, *os, 180, 340, 180, 80 );
    EXPECT_FALSE( state->silk.view().quick_actions_open );
}


TEST( Silk_VerticalEdgesPreserveInteriorAppScrolling ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( os->app_launch( "CORE" ) );

    const int h = s->graphics.height(), x = s->graphics.width() / 2, edge = ( h + 9 ) / 10;

    // Same displacement, different starting row: only the edge can leave.
    touch_swipe( platform, *os, x, h - edge - 1, x, h / 2 );
    EXPECT_STREQ( s->apps[s->current_app].id, "CORE" );
    touch_swipe( platform, *os, x, edge, x, h / 2 );
    EXPECT_FALSE( s->silk.view().quick_actions_open );
    EXPECT_STREQ( s->apps[s->current_app].id, "CORE" );
    touch_swipe( platform, *os, x, edge - 1, x, h / 2 );
    EXPECT_TRUE( s->silk.view().quick_actions_open );
    touch_swipe( platform, *os, x, h / 2, x, edge );
    EXPECT_FALSE( s->silk.view().quick_actions_open );
    touch_swipe( platform, *os, x, h - edge, x, h / 2 );
    EXPECT_STREQ( s->apps[s->current_app].id, "LAUNCHER" );
}

TEST( SilkInput_EventPolicyAndStress ) {
    silk_test::run();
}

TEST( Silk_InstancesOwnShellStateAndRouteRepeatedEvents ) {
    TestPlatformState first, second;
    auto a = make_os( first );
    auto b = make_os( second );
    auto& silk_a = a->state_->silk;
    auto& silk_b = b->state_->silk;

    a->set_animations_enabled( false );
    b->set_animations_enabled( false );
    EXPECT_TRUE( silk_a.launch( *a, "CORE" ) );
    EXPECT_TRUE( silk_b.launch( *b, "VIDEO" ) );
    a->app_alert( "A", "title", "instance A", 100, 0 );
    EXPECT_TRUE( silk_a.view().alert_active );
    EXPECT_FALSE( silk_b.view().alert_active );

    PocketOSEvent up{ PocketOSEventType::SwipeUp, 180, 120, 0, -310 };
    PocketOSEvent down{ PocketOSEventType::SwipeDown, 180, 120, 0, 110 };

    for ( int i = 0; i < 2048; ++i ) {
        silk_a.dispatch( *a, down );
        EXPECT_TRUE( silk_a.view().quick_actions_open );
        EXPECT_EQ( silk_a.view().quick_actions_page, 0 );
        EXPECT_FALSE( silk_b.view().quick_actions_open );
        silk_a.dispatch( *a, up );
        EXPECT_FALSE( silk_a.view().quick_actions_open );
    }

    EXPECT_STREQ( a->state_->apps[a->state_->current_app].id, "CORE" );
    EXPECT_STREQ( b->state_->apps[b->state_->current_app].id, "VIDEO" );
    silk_a.dispatch( *a, up );
    EXPECT_STREQ( a->state_->apps[a->state_->current_app].id, "LAUNCHER" );
    EXPECT_STREQ( b->state_->apps[b->state_->current_app].id, "VIDEO" );

    // Boot and no-app paths discard events without opening or closing PULSE.
    b->state_->boot_active = true;
    silk_b.dispatch( *b, down );
    EXPECT_FALSE( silk_b.view().quick_actions_open );
    b->state_->boot_active = false;

    const size_t count = b->state_->app_count;
    b->state_->app_count = 0;
    silk_b.dispatch( *b, down );
    EXPECT_FALSE( silk_b.view().quick_actions_open );
    b->state_->app_count = count;
    silk_b.dispatch( *b, down );
    EXPECT_TRUE( silk_b.view().quick_actions_open );
    EXPECT_FALSE( silk_a.view().quick_actions_open );
    first.ms += 101;
    a->state_->graphics.begin_frame();
    silk_a.render( *a );
    EXPECT_FALSE( silk_a.view().alert_active );
    EXPECT_FALSE( silk_b.view().alert_active );
}

TEST( Silk_NotificationDispatchFIFOOwnsPayloadAndNeverReplacesActive ) {
    using namespace pocketos;
    using R = SilkDispatchResult;
    using E = PocketOSEventType;
    TestPlatformState hooks, other_hooks;
    auto os = make_os( hooks ), other = make_os( other_hooks );
    auto& silk = os->state_->silk;

    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
    silk.finish_motion( *os );
    EXPECT_EQ( silk.dispatch( *os, { E::Notification } ), R::Ignored );
    hooks.ms = UINT32_MAX - 40; // cross the uint32_t clock boundary

    PocketOSAppContext app( os.get(), "HELLO" );
    app.alert( "First", "visible", 100, 0xF800 );
    EXPECT_STREQ( silk.view().alert_message, "visible" );
    EXPECT_EQ( silk.view().alert_start, hooks.ms );
    EXPECT_EQ( silk.view().alert_accent, 0xF800 );

    char source[] = "SOURCE", title[] = "TITLE", message[] = "queued stack data";
    const SilkNotification second{ source, title, message, 50, 0x07E0 };

    EXPECT_EQ( silk.dispatch( *os, { E::Notification }, &second ), R::Handled );
    source[0] = title[0] = message[0] = 'X';
    EXPECT_EQ( silk.view().alert_pending, 1 );
    EXPECT_STREQ( silk.view().alert_message, "visible" );

    for ( unsigned i = 1; i < Silk::notification_capacity; ++i ) {
        char label[32];
        snprintf( label, sizeof( label ), "queued %u", i );
        app.alert( "pending", label, 30, 0x001F );
    }

    EXPECT_EQ( silk.view().alert_pending, Silk::notification_capacity );
    EXPECT_FALSE( other->state_->silk.view().alert_active );
    EXPECT_EQ( other->state_->silk.view().alert_pending, 0 );

    const SilkNotification overflow{ "DROP", "DROP", "DO NOT SHOW", 500, 0 };
    EXPECT_EQ( silk.dispatch( *os, { E::Notification }, &overflow ), R::Ignored );
    EXPECT_EQ( silk.view().alert_dropped, 1u );
    EXPECT_EQ( silk.view().alert_pending, Silk::notification_capacity );

    // App switch and PULSE do not discard or intercept notifications.
    EXPECT_TRUE( silk.launch( *os, "CORE" ) );
    silk.dispatch( *os, { E::SwipeDown, 0, 120, 0, 110 } );
    EXPECT_TRUE( silk.view().quick_actions_open );
    hooks.ms += 99;
    silk.render( *os );
    EXPECT_STREQ( silk.view().alert_message, "visible" );
    hooks.ms += 1;
    silk.render( *os );
    EXPECT_STREQ( silk.view().alert_source, "SOURCE" );
    EXPECT_STREQ( silk.view().alert_title, "TITLE" );
    EXPECT_STREQ( silk.view().alert_message, "queued stack data" );
    EXPECT_EQ( silk.view().alert_accent, 0x07E0 );
    EXPECT_EQ( silk.view().alert_duration, 50u );
    EXPECT_EQ( silk.view().alert_start, hooks.ms );

    // One slot is free. Tail wraps to the initial ring slot.
    app.alert( "last", "wrapped", 0, 0 );
    EXPECT_EQ( silk.view().alert_pending, Silk::notification_capacity );
    hooks.ms += 10000;
    silk.render( *os ); // very late frame: next toast gets full time

    for ( unsigned i = 1; i < Silk::notification_capacity; ++i ) {
        char label[32];
        snprintf( label, sizeof( label ), "queued %u", i );
        EXPECT_STREQ( silk.view().alert_message, label );
        EXPECT_EQ( silk.view().alert_duration, 30u );
        EXPECT_EQ( silk.view().alert_start, hooks.ms );
        hooks.ms += 29;
        silk.render( *os );
        EXPECT_STREQ( silk.view().alert_message, label );
        hooks.ms += 1;
        silk.render( *os );
    }

    EXPECT_STREQ( silk.view().alert_message, "wrapped" );
    EXPECT_EQ( silk.view().alert_duration, 1u );
    EXPECT_EQ( silk.view().alert_accent, os->theme_color( ThemeAccentHigh ) );
    EXPECT_EQ( silk.view().alert_pending, 0 );
    hooks.ms += 1;
    silk.render( *os );
    EXPECT_FALSE( silk.view().alert_active );
    EXPECT_EQ( silk.view().alert_dropped, 1u );

    // Reuse after drain, with null and overlong input safely copied.
    char long_message[100];
    memset( long_message, 'A', 99 );
    long_message[99] = 0;

    const SilkNotification last{ nullptr, nullptr, long_message, 100, 0 };
    EXPECT_EQ( silk.dispatch( *os, { E::Notification }, &last ), R::Handled );
    EXPECT_STREQ( silk.view().alert_source, "" );
    EXPECT_STREQ( silk.view().alert_title, "" );
    EXPECT_EQ( strlen( silk.view().alert_message ), 63u );
    EXPECT_EQ( silk.view().alert_message[63], 0 );
}

TEST( Silk_NotificationDoesNotLeakIntoAppsOrTextEditing ) {
    using namespace pocketos;
    using E = PocketOSEventType;
    TestPlatformState hooks;
    auto os = make_os( hooks );
    auto& silk = os->state_->silk;
    PocketOSApp apps[1]{};

    strcpy( apps[0].id, "HELLO" );

    static unsigned calls = 0;
    calls = 0;
    apps[0].event = []( PocketOSAppContext&, const PocketOSEvent& ) {
        ++calls;
        return true;
    };

    auto* s = os->state_;
    s->apps = apps;
    s->app_count = 1;
    s->current_app = 0;
    EXPECT_TRUE( silk.begin_text_edit( *os, { 1, 60, 200, 40 }, "initial", "", 24 ) );

    const SilkNotification n{ "CORE", "notice", "during edit", 100, 0 };
    EXPECT_EQ( silk.dispatch( *os, { E::Notification }, &n ), SilkDispatchResult::Handled );
    EXPECT_TRUE( silk.text_editing() );
    EXPECT_STREQ( silk.text_edit_value(), "initial" );
    EXPECT_EQ( calls, 0u );
    s->boot_active = true;
    EXPECT_EQ( silk.dispatch( *os, { E::Notification }, &n ), SilkDispatchResult::Handled );
    EXPECT_EQ( silk.view().alert_pending, 1 );
    EXPECT_EQ( calls, 0u );
    s->boot_active = false;
    EXPECT_EQ( silk.dispatch( *os, { E::TextInsert, 0, 0, 0, 0, 0, 'X' } ), SilkDispatchResult::Handled );
    EXPECT_STREQ( silk.text_edit_value(), "initialX" );
}

TEST( Silk_RiddimKeepsVerticalGesturesAndExplicitHome ) {
    // Linux SDL's Foundation catalogue intentionally excludes RIDDIM. Use
    // two mock apps to prove actual Silk dispatch without a workstation build.
    PocketOSApp apps[2]{};
    strcpy( apps[0].id, "LAUNCHER" );
    strcpy( apps[1].id, "RIDDIM" );

    static int event_count = 0;
    static PocketOSEventType last_event = PocketOSEventType::Tap;

    event_count = 0;
    last_event = PocketOSEventType::Tap;
    apps[1].event = []( PocketOSAppContext&, const PocketOSEvent& e ) {
        ++event_count;
        last_event = e.type;
        return true;
    };

    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;
    auto* original_apps = state->apps;
    const size_t original_count = state->app_count;

    state->apps = apps;
    state->app_count = 2;
    state->current_app = 0;
    os->set_animations_enabled( false );

    auto& silk = state->silk;
    EXPECT_TRUE( silk.launch( *os, "RIDDIM" ) );

    PocketOSEvent up{};
    up.type = PocketOSEventType::SwipeUp;
    up.x = 180;
    up.y = 100;
    up.dy = -330;

    PocketOSEvent down{};
    down.type = PocketOSEventType::SwipeDown;
    down.x = 180;
    down.y = 300;
    down.dy = 290;

    for ( int action = 0; action < 5; ++action ) {
        os->app_service_set( "SILK", "swipe_up", PocketOSValue::integer( action ) );
        os->app_service_set( "SILK", "swipe_down", PocketOSValue::integer( action ) );
        silk.dispatch( *os, up );
        silk.dispatch( *os, down );
        EXPECT_STREQ( state->apps[state->current_app].id, "RIDDIM" );
        EXPECT_FALSE( silk.view().quick_actions_open );
        EXPECT_EQ( event_count, 2 * ( action + 1 ) );
        EXPECT_EQ( last_event, PocketOSEventType::SwipeDown );
    }

    silk.home( *os );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    EXPECT_TRUE( silk.launch( *os, "RIDDIM" ) );
    EXPECT_FALSE( silk.escape( *os ) );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    state->apps = original_apps;
    state->app_count = original_count;
}


namespace {
// An instrumented catalogue exercises Silk itself, not individual app widgets.
struct SilkDispatchFixture {
    TestPlatformState platform;
    PocketOSApp apps[2]{};
    std::unique_ptr<PocketOS> os = make_os( platform );
    PocketOSApp* original_apps = os->state_->apps;
    size_t original_count = os->state_->app_count;
    int original_app = os->state_->current_app;
    std::vector<PocketOSEvent> events;
    int home_inits = 0, app_exits = 0;
    bool consumes = true;
    static inline SilkDispatchFixture* active = nullptr;

    SilkDispatchFixture() {
        active = this;
        strcpy( apps[0].id, "LAUNCHER" );
        strcpy( apps[1].id, "SAMPLE" );
        apps[0].init = []( PocketOSAppContext& ) { ++active->home_inits; };
        apps[1].exit = []( PocketOSAppContext& ) { ++active->app_exits; };

        for ( auto& app : apps ) {
            app.event = []( PocketOSAppContext&, const PocketOSEvent& event ) {
                active->events.push_back( event );
                return active->consumes;
            };
        }

        os->state_->apps = apps;
        os->state_->app_count = 2;
        os->state_->current_app = 0;
        os->set_animations_enabled( false );

        for ( const char* key : { "swipe_up", "swipe_down", "swipe_left", "swipe_right" } )
            os->app_service_set( "SILK", key, PocketOSValue::integer( 0 ) );

        EXPECT_TRUE( os->state_->silk.launch( *os, "SAMPLE" ) );
    }

    ~SilkDispatchFixture() {
        os->state_->apps = original_apps;
        os->state_->app_count = original_count;
        os->state_->current_app = original_app;
        active = nullptr;
    }

    void queue( PocketOSEventType type ) {
        auto& hw = os->state_->hw;
        if ( hw.navigation_count < sizeof( hw.navigation_keys ) )
            hw.navigation_keys[hw.navigation_count++] = static_cast<uint8_t>( type );
    }

    void expect_event( size_t index, const PocketOSEvent& expected ) {
        EXPECT_TRUE( index < events.size() );
        if ( index >= events.size() ) return;

        const auto& actual = events[index];
        EXPECT_EQ( actual.type, expected.type );
        EXPECT_EQ( actual.x, expected.x );
        EXPECT_EQ( actual.y, expected.y );
        EXPECT_EQ( actual.dx, expected.dx );
        EXPECT_EQ( actual.dy, expected.dy );
        EXPECT_EQ( actual.duration_ms, expected.duration_ms );
    }
};
}


TEST( PocketGUITextField_BoundedCursorAndExactPixels ) {
    using namespace pocketos;
    PocketGUITextField edit( { 1, 1, 10, 6 } );

    edit.begin( "ab", "", 4 );
    EXPECT_TRUE( edit.move( -1 ) );
    EXPECT_TRUE( edit.insert( 'X' ) );
    EXPECT_STREQ( edit.value(), "aXb" );
    EXPECT_FALSE( edit.insert( '!' ) );
    EXPECT_TRUE( edit.erase() );
    EXPECT_STREQ( edit.value(), "ab" );
    EXPECT_FALSE( edit.insert( 0x20ac ) );
    EXPECT_TRUE( edit.move( -1 ) );
    EXPECT_FALSE( edit.erase() );

    TestPlatformState hooks;
    auto os = make_os( hooks );
    PocketOSAppContext c( os.get(), "SILK" );

    os->set_animations_enabled( false );

    // Hand-authored 12x8 image: rounded field, two-pixel cursor, untouched border.
    constexpr uint16_t B = 0x1234, C = 0x12d2;
    const uint16_t S = c.theme_color( PocketOSThemeColor::Surface );
    const uint16_t expected[] = { B, B, B, B, B, B, B, B, B, B, B, B, B, B, S, S, S, S, S, S, S, S, B, B, B,
        S, S, C, C, S, S, S, S, S, S, B, B, S, S, C, C, S, S, S, S, S, S, B, B, S, S, C, C, S, S, S, S, S, S,
        B, B, S, S, S, S, S, S, S, S, S, S, B, B, B, S, S, S, S, S, S, S, S, B, B, B, B, B, B, B, B, B, B, B,
        B, B, B };
    auto& g = os->state_->graphics;
    uint16_t pixels[98] = {};

    pixels[0] = 0xbeef;
    pixels[97] = 0xcafe;
    g.attach( pixels + 1, 96, 12, 8 );
    g.clear( B );
    g.begin_frame();
    edit.begin( "", "", 4 );
    edit.render( c );
    EXPECT_TRUE( graphics_test::matches_rgb565( pixels + 1, 96, 12, 8, 12, expected ) );
    EXPECT_EQ( pixels[0], 0xbeef );
    EXPECT_EQ( pixels[97], 0xcafe );
    EXPECT_TRUE( g.damage().valid );
    g.attach( hooks.fb.data(), hooks.fb.size(), 368, 448 );
}

TEST( PocketGUIToast_ExactThemeFadeClippingAndGuards ) {
    using namespace pocketos;
    TestPlatformState hooks;
    auto os = make_os( hooks );
    PocketOSAppContext c( os.get(), "SILK" );
    PocketGUIToast toast;
    auto& g = os->state_->graphics;

    // 7x5 fixture, one-pixel radius, original truncating RGB565 channel blend.
    // Black+red @150/255 = 0x9000, @75/255 = 0x4800.
    // White+blue @150/255 = 0x633f, @75/255 = 0xad9f.
    constexpr uint16_t B = 0x1234;
    uint16_t p[37] = {};

    p[0] = 0xbeef;
    p[36] = 0xcafe;
    g.attach( p + 1, 35, 7, 5 );

    for ( bool dark : { false, true } ) {
        os->state_->theme_dark = dark;

        auto& theme = dark ? os->state_->dark : os->state_->light;
        theme.color[ThemeBackgroundHigh] = dark ? 0x0000 : 0xffff;
        theme.color[ThemeAccentHigh] = dark ? 0xf800 : 0x001f;

        for ( bool faded : { false, true } ) {
            const uint16_t C = dark ? ( faded ? 0x4800 : 0x9000 ) : ( faded ? 0xad9f : 0x633f );
            const uint16_t expected[] = { B, B, B, B, B, B, B, B, B, C, C, C, B, B, B, C, C, C, C, C, B, B, B,
                C, C, C, B, B, B, B, B, B, B, B, B };

            g.clear( B );
            g.begin_frame();
            toast.render( c, { 1, 1, 5, 3 }, "", 0, faded ? 1500 : 999, 2000 );
            EXPECT_TRUE( graphics_test::matches_rgb565( p + 1, 35, 7, 5, 7, expected ) );
            EXPECT_TRUE( g.damage().valid );
            EXPECT_EQ( p[0], 0xbeef );
            EXPECT_EQ( p[36], 0xcafe );

            const uint16_t clipped[] = { B, B, B, B, B, B, B, C, C, B, B, B, B, B, C, C, C, B, B, B, B, C, C,
                B, B, B, B, B, B, B, B, B, B, B, B };
            g.clear( B );
            g.begin_frame();
            toast.render( c, { -2, 1, 5, 3 }, "", 0, faded ? 1500 : 999, 2000 );
            EXPECT_TRUE( graphics_test::matches_rgb565( p + 1, 35, 7, 5, 7, clipped ) );
            EXPECT_EQ( p[0], 0xbeef );
            EXPECT_EQ( p[36], 0xcafe );
        }
    }

    const uint16_t untouched[] = { B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B,
        B, B, B, B, B, B, B, B, B, B };
    g.clear( B );
    g.begin_frame();
    toast.render( c, { 1, 1, 5, 3 }, "", 0, 2000, 2000 );
    toast.render( c, { 1, 1, 0, 3 }, "", 0, 0, 2000 );
    toast.render( c, { 1, 1, 5, 3 }, "", 0, 0, 0 );
    EXPECT_TRUE( graphics_test::matches_rgb565( p + 1, 35, 7, 5, 7, untouched ) );
    EXPECT_FALSE( g.damage().valid );
    EXPECT_EQ( p[0], 0xbeef );
    EXPECT_EQ( p[36], 0xcafe );

    auto r = PocketGUIToast::screen_bounds( 368, 448, false );
    EXPECT_EQ( r.x, 18 );
    EXPECT_EQ( r.y, 195 );
    EXPECT_EQ( r.w, 332 );
    EXPECT_EQ( r.h, 58 );
    EXPECT_EQ( PocketGUIToast::screen_bounds( 368, 448, true ).y, 382 );
    g.attach( hooks.fb.data(), hooks.fb.size(), 368, 448 );
}

TEST( PocketGUIToast_EntranceAndReducedMotionExactPixels ) {
    using namespace pocketos;
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext c( os.get(), "SILK" );
    PocketGUIToast toast;
    auto& g = os->state_->graphics;
    constexpr uint16_t B = 0x1234, C = 0x9000;

    os->state_->theme_dark = true;
    os->state_->dark.color[ThemeBackgroundHigh] = BLACK;
    os->state_->dark.color[ThemeAccentHigh] = RED;

    uint16_t p[37] = {};
    p[0] = 0xbeef;
    p[36] = 0xcafe;
    g.attach( p + 1, 35, 7, 5 );
    g.clear( B );
    g.begin_frame();
    toast.render( c, { 1, 1, 5, 3 }, "", 0, 0, 2000 );

    const uint16_t entry[] = { B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, C, C, C, B, B, B, C, C, C, C,
        C, B, B, B, C, C, C, B, B };
    EXPECT_TRUE( graphics_test::matches_rgb565( p + 1, 35, 7, 5, 7, entry ) );
    os->set_animations_enabled( false );
    g.clear( B );
    g.begin_frame();
    toast.render( c, { 1, 1, 5, 3 }, "", 0, 1500, 2000 );

    const uint16_t settled[] = { B, B, B, B, B, B, B, B, B, C, C, C, B, B, B, C, C, C, C, C, B, B, B, C, C, C,
        B, B, B, B, B, B, B, B, B };
    EXPECT_TRUE( graphics_test::matches_rgb565( p + 1, 35, 7, 5, 7, settled ) );
    EXPECT_EQ( p[0], 0xbeef );
    EXPECT_EQ( p[36], 0xcafe );
    EXPECT_TRUE( g.damage().valid );
    g.attach( platform.fb.data(), platform.fb.size(), 368, 448 );
}

TEST( PocketGUIToast_OriginalHelloCompositionBothThemesAndPulsePlacement ) {
    using namespace pocketos;
    TestPlatformState hooks;
    auto os = make_os( hooks );
    PocketOSAppContext c( os.get(), "SILK" );
    PocketGUIToast toast;
    auto& actual = os->state_->graphics;
    constexpr int W = 368, H = 448;
    constexpr uint16_t B = 0x1234;
    std::vector<uint16_t> reference( W * H, B );
    Graphics original;

    original.attach( reference.data(), reference.size(), W, H );

    // Exact forwarding/composition regression against the original drawing
    // primitives, with explicit coordinates and hand-computed color endpoints.
    // The small independent raster oracle above covers the shape itself.
    for ( bool dark : { false, true } ) {
        os->state_->theme_dark = dark;

        auto& theme = dark ? os->state_->dark : os->state_->light;
        theme.color[ThemeBackgroundHigh] = dark ? 0x0000 : 0xffff;
        theme.color[ThemeStandardHigh] = dark ? 0xffff : 0x0000;

        for ( bool pulse : { false, true } )
            for ( bool fade : { false, true } ) {
                const int y = pulse ? 382 : 195;

                // Black or white surface + original explicit red test accent.
                const uint16_t fill = dark ? ( fade ? 0x4800 : 0x9000 ) : ( fade ? 0xfd95 : 0xfb2c );
                const uint16_t ink = dark ? ( fade ? 0x7bef : 0xffff ) : ( fade ? 0x7bef : 0x0000 );

                original.clear( B );
                original.round_rect( 18, y, 332, 58, 29, fill, true );

                constexpr auto size = PocketOSTextSize::Normal;
                const char* text = "Hello World!";

                original.text( ( W - original.text_width( text, size ) ) / 2,
                    y + ( 58 - original.text_height( size ) ) / 2, size, ink, text );
                actual.clear( B );
                actual.begin_frame();
                toast.render( c, toast.screen_bounds( W, H, pulse ), text, 0xf800, fade ? 1500 : 999, 2000 );
                EXPECT_TRUE( graphics_test::matches_rgb565(
                    actual.pixels(), W * H, W, H, W, reference.data(), reference.size() ) );
                EXPECT_TRUE( actual.damage().valid );
            }
    }
}

TEST( PocketGUIOnScreenKeyboard_LayoutAndPreview ) {
    using namespace pocketos;
    TestPlatformState hooks;
    auto os = make_os( hooks );
    PocketOSAppContext c( os.get(), "SILK" );
    PocketGUIOnScreenKeyboard keyboard;
    PocketGUITextField edit;

    edit.begin( "", "", 12 );

    const PocketGUIRect b{ 0, 56, 368, 392 };
    auto event = [&]( PocketOSEventType type, int x, int y ) {
        PocketOSEvent e{};
        e.type = type;
        e.x = x;
        e.y = y;
        return e;
    };

    EXPECT_EQ( keyboard.hit( b, 18, 219 ).code, 'Q' );
    EXPECT_EQ( keyboard.hit( b, 349, 350 ).code, PocketGUIOnScreenKeyboard::Submit );
    EXPECT_EQ( keyboard.hit( b, 331, 425 ).code, PocketGUIOnScreenKeyboard::Submit );
    EXPECT_EQ( keyboard.event( b, event( PocketOSEventType::Tap, 18, 219 ), 0 ), 'Q' );
    EXPECT_FALSE( keyboard.shifted() );
    EXPECT_EQ( keyboard.hit( b, 18, 219 ).code, 'q' );
    keyboard.event( b, event( PocketOSEventType::Tap, 15, 350 ), 0 );
    EXPECT_TRUE( keyboard.shifted() );
    keyboard.event( b, event( PocketOSEventType::Tap, 15, 425 ), 0 );
    EXPECT_TRUE( keyboard.numbers() );
    EXPECT_EQ( keyboard.hit( b, 18, 219 ).code, '1' );
    keyboard.reset();
    keyboard.event( b, event( PocketOSEventType::DragStart, 312, 219 ), c.millis() );
    EXPECT_EQ( keyboard.preview_percent( c.millis(), true ), 75u );
    EXPECT_EQ( keyboard.preview_percent( c.millis() + 75, true ), 100u );
    EXPECT_EQ( keyboard.preview_percent( c.millis(), false ), 100u );
    os->set_animations_enabled( false );

    for ( bool dark : { false, true } ) {
        os->state_->theme_dark = dark;

        auto& g = os->state_->graphics;
        g.clear( 0xabcd );
        g.begin_frame();
        keyboard.render( c, b, edit );

        const auto blue = c.rgb565( 36, 143, 226 );
        EXPECT_EQ( g.pixels()[219 * g.stride() + 312], blue );
        EXPECT_EQ( g.pixels()[156 * g.stride() + 300], blue );
        EXPECT_EQ( g.pixels()[55 * g.stride() + 312], 0xabcd );

        // Entire key and popup remain inside the keyboard overlay.
        EXPECT_TRUE( g.damage().valid );
        EXPECT_EQ( g.pixels()[130 * g.stride() + 312], c.theme_color( PocketOSThemeColor::Background ) );
    }

    keyboard.event( b, event( PocketOSEventType::DragEnd, 312, 219 ), c.millis() );
    EXPECT_EQ( keyboard.preview_percent( c.millis() + 65, true ), 50u );
    EXPECT_EQ( keyboard.preview_percent( c.millis() + 130, true ), 0u );
    EXPECT_EQ( keyboard.preview_percent( c.millis(), false ), 0u );

    for ( auto bounds : { PocketGUIRect{ 0, 0, 240, 135 }, PocketGUIRect{ 0, 0, 800, 480 },
              PocketGUIRect{ 0, 0, 1280, 720 }, PocketGUIRect{ 0, 0, 1920, 1080 } } ) {
        EXPECT_EQ( keyboard.hit( bounds, bounds.w / 20, bounds.h * 5 / 12 ).code, 'Q' );
        EXPECT_EQ( keyboard.hit( bounds, bounds.w * 9 / 10, bounds.h * 9 / 12 ).code,
            PocketGUIOnScreenKeyboard::Submit );
        EXPECT_EQ( keyboard.hit( bounds, bounds.w * 9 / 10, bounds.h * 11 / 12 ).code,
            PocketGUIOnScreenKeyboard::Submit );
        EXPECT_EQ( keyboard.hit( bounds, -1, 0 ).code, PocketGUIOnScreenKeyboard::None );
    }
}

TEST( Silk_SystemTextFocusHardwareAndTouchRouting ) {
    using namespace pocketos;
    using Type = PocketOSEventType;
    SilkDispatchFixture f;
    auto& os = *f.os;
    auto* s = os.state_;
    auto& silk = s->silk;
    PocketOSAppContext c( &os, "SAMPLE" );
    PocketOSAppContext other( &os, "LAUNCHER" );

    EXPECT_FALSE( other.begin_text_edit( 8, 76, 200, 40, "", "", 8 ) );
    EXPECT_TRUE( c.begin_text_edit( 8, 76, 200, 40, "", "hint", 8 ) );
    EXPECT_TRUE( silk.onscreen_keyboard( os ) );

    const auto b = silk.keyboard_bounds( os );
    PocketOSEvent tap{ Type::Tap };

    tap.x = b.w / 20;
    tap.y = b.y + b.h * 5 / 12;
    EXPECT_EQ( silk.dispatch( os, tap ), SilkDispatchResult::Handled );
    EXPECT_STREQ( c.text_edit_value(), "Q" );
    s->hw.hardware_keyboard = true;
    silk.update( os );
    EXPECT_FALSE( silk.onscreen_keyboard( os ) );

    for ( auto key : { uint16_t( 'a' ), uint16_t( 'b' ), uint16_t( TextKeyErase ), uint16_t( 'c' ),
              uint16_t( TextKeyLeft ), uint16_t( 'd' ) } )
        EXPECT_TRUE( s->hw.enqueue_text_key( key ) );

    silk.update( os );
    EXPECT_STREQ( c.text_edit_value(), "Qadc" );
    EXPECT_STREQ( pocket_os_console_input( os ), "" );
    s->hw.hardware_keyboard = false;
    silk.update( os );
    EXPECT_TRUE( silk.onscreen_keyboard( os ) );
    s->hw.enqueue_text_key( TextKeySubmit );
    silk.update( os );
    EXPECT_FALSE( silk.text_editing() );
    EXPECT_EQ( f.events.back().type, Type::TextSubmit );
    EXPECT_STREQ( c.text_edit_value(), "Qadc" );
    EXPECT_TRUE( c.begin_text_edit( 8, 76, 200, 40, "draft", "", 8 ) );
    silk.dispatch( os, { Type::KeyEscape } );
    EXPECT_EQ( f.events.back().type, Type::TextCancel );
    EXPECT_FALSE( s->hw.field_text_focus );
    EXPECT_STREQ( c.text_edit_value(), "" );
    EXPECT_TRUE( c.begin_text_edit( 8, 76, 200, 40, "secret", "", 8 ) );
    silk.home( os );
    EXPECT_FALSE( silk.text_editing() );
    EXPECT_STREQ( other.text_edit_value(), "" );
    EXPECT_EQ( pocket_os_hid_text_key( 4, true ), 'A' );
    EXPECT_EQ( pocket_os_hid_text_key( 40 ), TextKeySubmit );
}

TEST( Silk_DispatchAllEventTypesAndResults ) {
    using Result = pocketos::SilkDispatchResult;
    using Type = PocketOSEventType;
    SilkDispatchFixture f;
    auto* state = f.os->state_;
    auto& silk = state->silk;

    // Every non-system event arrives exactly once, with its complete payload.
    for ( unsigned i = 0; i < static_cast<unsigned>( Type::KeyEscape ); ++i ) {
        PocketOSEvent event{ static_cast<Type>( i ), 41, 98, -17, 26, 1234 };
        state->dirty = false;
        EXPECT_EQ( pocketos::dispatch_shell_event( *f.os, event ), Result::Handled );
        EXPECT_EQ( f.events.size(), i + 1u );
        f.expect_event( i, event );
        EXPECT_TRUE( state->dirty );
    }

    const size_t count = f.events.size();
    PocketOSEvent invalid{ static_cast<Type>( 255 ) };

    EXPECT_EQ( silk.dispatch( *f.os, invalid ), Result::Ignored );
    EXPECT_EQ( f.events.size(), count );

    PocketOSEvent tap{ Type::Tap };
    f.consumes = false;
    state->dirty = false;
    EXPECT_EQ( silk.dispatch( *f.os, tap ), Result::Ignored );
    EXPECT_FALSE( state->dirty );
    EXPECT_EQ( f.events.size(), count + 1 );
    f.apps[1].event = nullptr;
    EXPECT_EQ( silk.dispatch( *f.os, tap ), Result::Ignored );
    EXPECT_EQ( f.events.size(), count + 1 );

    PocketOSEvent escape{ Type::KeyEscape };
    EXPECT_EQ( silk.dispatch( *f.os, escape ), Result::Handled );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    EXPECT_EQ( f.app_exits, 1 );
    EXPECT_EQ( f.home_inits, 1 );
    EXPECT_EQ( f.events.size(), count + 1 );
    EXPECT_EQ( silk.dispatch( *f.os, escape ), Result::ExitHost );
    EXPECT_TRUE( pocketos::shell_escape( *f.os ) );
    EXPECT_EQ( f.app_exits, 1 );
    EXPECT_EQ( f.home_inits, 1 );
    EXPECT_EQ( f.events.size(), count + 1 );
}

TEST( Silk_DispatchEscapeModalBootAndDeviceQueue ) {
    using Result = pocketos::SilkDispatchResult;
    using Type = PocketOSEventType;
    SilkDispatchFixture f;
    auto* state = f.os->state_;
    auto& silk = state->silk;
    PocketOSEvent escape{ Type::KeyEscape };

    silk.toggle_pulse( *f.os );
    EXPECT_TRUE( silk.view().quick_actions_open );

    // Modal input must never leak to the app, even if it is unrecognized.
    EXPECT_EQ( silk.dispatch( *f.os, PocketOSEvent{ Type::KeyActivate } ), Result::Handled );
    EXPECT_TRUE( f.events.empty() );
    EXPECT_EQ( silk.dispatch( *f.os, escape ), Result::Handled );
    EXPECT_FALSE( silk.view().quick_actions_open );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    EXPECT_EQ( f.app_exits, 1 );
    EXPECT_EQ( f.home_inits, 1 );
    silk.toggle_pulse( *f.os );
    EXPECT_FALSE( pocketos::shell_escape( *f.os ) );
    EXPECT_FALSE( silk.view().quick_actions_open );
    EXPECT_TRUE( pocketos::shell_escape( *f.os ) );
    EXPECT_TRUE( silk.launch( *f.os, "SAMPLE" ) );

    // The full navigation queue includes all eight key types in order.
    for ( unsigned i = static_cast<unsigned>( Type::KeyLeft ); i <= static_cast<unsigned>( Type::KeyEscape );
          ++i )
        f.queue( static_cast<Type>( i ) );

    f.queue( static_cast<Type>( 255 ) );
    f.queue( Type::Drag ); // not a navigation key
    silk.update( *f.os );
    EXPECT_EQ( state->hw.navigation_count, 0 );
    EXPECT_EQ( f.events.size(), 7u );

    for ( size_t i = 0; i < 7; ++i )
        f.expect_event( i, PocketOSEvent{ static_cast<Type>( static_cast<unsigned>( Type::KeyLeft ) + i ) } );

    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    EXPECT_EQ( f.app_exits, 2 );
    EXPECT_EQ( f.home_inits, 2 );
    silk.update( *f.os );
    EXPECT_EQ( f.events.size(), 7u );
    silk.toggle_pulse( *f.os );
    f.queue( Type::KeyEscape );
    silk.update( *f.os );
    EXPECT_FALSE( silk.view().quick_actions_open );
    f.queue( Type::KeyEscape ); // ExitHost is not acted on by device input.
    silk.update( *f.os );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    EXPECT_EQ( f.platform.restarts, 0 );
    EXPECT_TRUE( silk.launch( *f.os, "SAMPLE" ) );
    state->boot_active = true;
    f.queue( Type::KeyActivate );
    f.queue( Type::KeyEscape );
    silk.update( *f.os );
    EXPECT_EQ( state->hw.navigation_count, 0 );
    EXPECT_EQ( silk.dispatch( *f.os, PocketOSEvent{ Type::Tap } ), Result::Ignored );
    EXPECT_EQ( silk.dispatch( *f.os, escape ), Result::ExitHost );
    EXPECT_STREQ( state->apps[state->current_app].id, "SAMPLE" );
    EXPECT_EQ( f.app_exits, 2 );
    state->boot_active = false;
    state->app_count = 0;
    EXPECT_EQ( silk.dispatch( *f.os, PocketOSEvent{ Type::Tap } ), Result::Ignored );
    EXPECT_EQ( silk.dispatch( *f.os, escape ), Result::ExitHost );
    EXPECT_EQ( f.events.size(), 7u );
    state->app_count = 2;
}

TEST( Silk_DispatchTouchSamplesPreserveOrderAndPayload ) {
    using Type = PocketOSEventType;
    SilkDispatchFixture f;
    auto* state = f.os->state_;
    auto& silk = state->silk;
    auto sample = [&]( bool down, uint16_t x, uint16_t y, uint32_t step ) {
        f.platform.ms += step;
        state->hw.touching = down;
        state->hw.touch_x = x;
        state->hw.touch_y = y;
        silk.update( *f.os );
    };

    sample( true, 20, 40, 0 );
    sample( true, 20, 40, 5 ); // stationary: no duplicate event
    sample( true, 100, 42, 15 );
    sample( false, 0, 0, 10 ); // stale release coordinates are ignored
    sample( false, 0, 0, 10 );
    EXPECT_EQ( f.events.size(), 4u );
    f.expect_event( 0, PocketOSEvent{ Type::DragStart, 20, 40, 0, 0, 0 } );
    f.expect_event( 1, PocketOSEvent{ Type::Drag, 100, 42, 80, 2, 0 } );
    f.expect_event( 2, PocketOSEvent{ Type::SwipeRight, 100, 42, 80, 2, 30 } );
    f.expect_event( 3, PocketOSEvent{ Type::DragEnd, 100, 42, 80, 2, 30 } );
    sample( true, 11, 12, 10 );
    sample( false, 0, 0, 15 );
    EXPECT_EQ( f.events.size(), 7u );
    f.expect_event( 4, PocketOSEvent{ Type::DragStart, 11, 12, 0, 0, 0 } );
    f.expect_event( 5, PocketOSEvent{ Type::Tap, 11, 12, 0, 0, 15 } );
    f.expect_event( 6, PocketOSEvent{ Type::DragEnd, 11, 12, 0, 0, 15 } );
    EXPECT_STREQ( state->apps[state->current_app].id, "SAMPLE" );
}

TEST( Silk_TitlebarMatchesActiveThemeAndCanBeHidden ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;
    const uint16_t underlying = pocketos::rgb565( 220, 210, 200 );
    const uint16_t original_light = state->light.color[pocketos::ThemeBackgroundLow];
    const uint16_t original_dark = state->dark.color[pocketos::ThemeBackgroundLow];
    const int stride = state->graphics.stride();

    for ( int mode = 0; mode < 4; ++mode ) {
        state->theme_dark = ( mode % 2 ) != 0;

        if ( mode >= 2 ) {
            state->light.color[pocketos::ThemeBackgroundLow] = pocketos::rgb565( 244, 230, 199 );
            state->dark.color[pocketos::ThemeBackgroundLow] = pocketos::rgb565( 12, 35, 51 );
        }

        const uint16_t background = os->theme_color( pocketos::ThemeBackgroundLow );
        state->graphics.begin_frame();
        state->graphics.clear( underlying );
        pocketos::render_shell_overlay( *os );

        const uint16_t* pixels = state->graphics.pixels();
        EXPECT_EQ( pixels[0], background );

        const int bar =
            pocketos::display_tokens( state->graphics.width(), state->graphics.height() ).titlebar;
        EXPECT_EQ( pixels[( bar - 1 ) * stride], background );
        EXPECT_EQ( pixels[bar * stride], underlying );
    }

    state->light.color[pocketos::ThemeBackgroundLow] = original_light;
    state->dark.color[pocketos::ThemeBackgroundLow] = original_dark;
    os->app_service_set( "SILK", "titlebar", PocketOSValue::boolean( false ) );
    state->graphics.begin_frame();
    state->graphics.clear( underlying );
    pocketos::render_shell_overlay( *os );
    EXPECT_EQ( state->graphics.pixels()[0], underlying );

    // A hidden shell overlay may not touch ANY app pixel.
    const int w = state->graphics.width(), h = state->graphics.height();
    const std::vector<uint16_t> expected( size_t( w ) * h, underlying );

    EXPECT_TRUE( graphics_test::matches_rgb565(
        state->graphics.pixels(), platform.fb.size(), w, h, stride, expected.data(), expected.size() ) );
}

TEST( TimeApp_UsesMinutesAndThemeWithoutSilkChrome ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "TIME" ) );

    auto& app = state->apps[state->current_app];
    EXPECT_STREQ( app.id, "TIME" );
    EXPECT_STREQ( app.manifest.display_name, "Time" );
    EXPECT_TRUE( app.favourite && app.fullscreen );

    PocketOSAppContext ctx( os.get(), "TIME" );
    pocketos::ServiceContext dt( os.get(), "DATETIME" );
    pocketos::ServiceContext theme( os.get(), "THEME" );
    auto set_clock = [&]( bool ready, int minute, int second ) {
        state->hw.rtc_ready = ready;
        state->driver_registry.set( "/SENSORS/hour", PocketOSValue::integer( 12 ), 0 );
        state->driver_registry.set( "/SENSORS/minute", PocketOSValue::integer( minute ), 0 );
        state->driver_registry.set( "/SENSORS/second", PocketOSValue::integer( second ), 0 );
        pocketos::service_datetime_update( dt );
    };
    auto expect_frame = [&]( bool dark, const char* text ) {
        state->theme_dark = dark;
        pocketos::service_theme_update( theme );

        auto& g = state->graphics;
        g.begin_frame();
        app.update( ctx );
        pocketos::render_shell_overlay( *os );

        const int w = g.width(), h = g.height(), stride = g.stride();
        std::vector<uint16_t> expected( size_t( w ) * h, dark ? 0 : 0xffff );

        pocketos_time::render( w, h, text, [&]( int x, int y, int n, unsigned a ) {
            for ( int i = 0; i < n; ++i )
                expected[size_t( y ) * w + x + i] = pocketos_time::color( dark, a );
        } );

        // Integration/forwarding oracle only; independent renderer fixtures
        // live in time_display.cpp. This checks that SILK adds no chrome.
        EXPECT_TRUE( graphics_test::matches_rgb565(
            g.pixels(), platform.fb.size(), w, h, stride, expected.data(), expected.size() ) );
    };

    set_clock( true, 48, 0 );
    expect_frame( false, "12:48" );
    expect_frame( true, "12:48" );
    set_clock( true, 48, 59 );
    expect_frame( true, "12:48" );
    set_clock( true, 49, 0 );
    expect_frame( true, "12:49" );
    set_clock( false, 49, 0 );
    expect_frame( true, "--:--" );
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "LAUNCHER" ) );
}

TEST( Silk_ConfigurableSwipeActionsAndPulse ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;
    PocketOSEvent e;

    e.type = PocketOSEventType::SwipeLeft;
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_EQ( state->current_app, 0 );
    e.type = PocketOSEventType::SwipeRight;
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_EQ( state->current_app, 0 );
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "VIDEO" ) );
    state->silk.finish_motion( *os );

    const int active = state->current_app;
    EXPECT_EQ( state->service_registry.get_int( "/SILK/swipe_left" ), 0 );
    EXPECT_EQ( state->service_registry.get_int( "/SILK/swipe_right" ), 0 );
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_EQ( state->current_app, active );

    // Stale legacy bindings must not bring back global app switching.
    for ( int action = 3; action <= 4; ++action ) {
        os->app_service_set( "SILK", "swipe_right", PocketOSValue::integer( action ) );
        os->app_service_set( "SILK", "swipe_left", PocketOSValue::integer( action ) );
        e.type = PocketOSEventType::SwipeRight;
        pocketos::dispatch_shell_event( *os, e );
        EXPECT_EQ( state->current_app, active );
        e.type = PocketOSEventType::SwipeLeft;
        pocketos::dispatch_shell_event( *os, e );
        EXPECT_EQ( state->current_app, active );
    }

    e.type = PocketOSEventType::SwipeRight;
    os->app_service_set( "SILK", "swipe_right", PocketOSValue::integer( 2 ) );
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_TRUE( state->silk.view().quick_actions_open );
    e.type = PocketOSEventType::SwipeUp;
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_FALSE( state->silk.view().quick_actions_open );
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "VIDEO" ) );
    e = { PocketOSEventType::SwipeUp, 180, 100, 0, -330 };
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_EQ( state->current_app, 0 );
    e = { PocketOSEventType::SwipeDown, 180, 120, 0, 110 };
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_TRUE( state->silk.view().quick_actions_open );
    EXPECT_EQ( state->silk.view().quick_actions_page, 0 );
}

TEST( Silk_PageSlideUsesFixedDurationAndExactClippedPixels ) {
    pocketos::PageSlide slide, other;
    slide.start( 100, true, 4, 2, 8, 0, 1, -1, 1 );

    auto a = slide.sample( 100, true, 4, 2, 8, 1 );
    EXPECT_TRUE( a.active() );
    EXPECT_EQ( a.source_x, 0 );
    EXPECT_EQ( a.target_x, 4 );
    EXPECT_FALSE( other.sample( 100, true, 4, 2, 8, 1 ).active() );

    int previous = 0;

    for ( uint32_t t = 100; t < 340; ++t ) {
        a = slide.sample( t, true, 4, 2, 8, 1 );
        EXPECT_TRUE( a.active() );
        EXPECT_TRUE( a.source_x <= previous );
        EXPECT_EQ( a.target_x - a.source_x, 4 );
        previous = a.source_x;
    }

    a = slide.sample( 220, true, 4, 2, 8, 1 );
    EXPECT_EQ( a.source_x, -2 );
    EXPECT_EQ( a.target_x, 2 );

    PrimitiveFrame<4, 2> f;
    const uint16_t lhs[] = { RED, GREEN, BLUE, WHITE, WHITE, BLUE, GREEN, RED };
    const uint16_t rhs[] = { 0xffe0, 0x07ff, 0xf81f, BLACK, BLACK, 0xf81f, 0x07ff, 0xffe0 };

    for ( int y = 0; y < 2; ++y )
        for ( int x = 0; x < 4; ++x ) {
            f.graphics.pixel( x + a.source_x, y, lhs[y * 4 + x] );
            f.graphics.pixel( x + a.target_x, y, rhs[y * 4 + x] );
        }

    const uint16_t expected[] = { BLUE, WHITE, 0xffe0, 0x07ff, GREEN, RED, BLACK, 0xf81f };
    f.expect( expected );
    EXPECT_FALSE( slide.sample( 340, true, 4, 2, 8, 1 ).active() );
    slide.start( UINT32_MAX - 59, true, 4, 2, 8, 0, 2, 3, -1 );
    a = slide.sample( 60, true, 4, 2, 8, 2 );
    EXPECT_EQ( a.source, 0 );
    EXPECT_EQ( a.source_focus, 3 );
    EXPECT_EQ( a.source_x, 2 );
    EXPECT_EQ( a.target_x, -2 );
    EXPECT_FALSE( slide.sample( 61, false, 4, 2, 8, 2 ).active() );
    slide.start( 0, true, 4, 2, 8, 0, 1, -1, 1 );
    EXPECT_FALSE( slide.sample( 1, true, 5, 2, 8, 1 ).active() );
    slide.start( 0, true, 4, 2, 8, 0, 1, -1, 1 );
    EXPECT_FALSE( slide.sample( 1, true, 4, 2, 9, 1 ).active() );
    slide.start( 0, false, 4, 2, 8, 0, 1, -1, 1 );
    EXPECT_FALSE( slide.sample( 1, true, 4, 2, 8, 1 ).active() );
}

TEST( Silk_OverlaySlideReversesAndClipsExactPixels ) {
    pocketos::OverlaySlide slide, other;
    slide.set( 100, true, true );
    EXPECT_EQ( slide.sample( 100, true ), 0u );
    EXPECT_TRUE( slide.moving() );
    EXPECT_EQ( other.sample( 220, true ), 0u );
    EXPECT_EQ( slide.sample( 220, true ), 512u );

    const int y = pocketos::motion_pixels( 4, slide.position() ) - 4;
    EXPECT_EQ( y, -2 );

    PrimitiveFrame<2, 4> f;
    const uint16_t source[] = { RED, GREEN, GREEN, RED, BLUE, WHITE, WHITE, BLUE };
    const uint16_t panel[] = { BLACK, WHITE, WHITE, BLACK, 0xffe0, 0x07ff, 0xf81f, 0x07ff };

    for ( int row = 0; row < 4; ++row )
        for ( int x = 0; x < 2; ++x )
            f.graphics.pixel( x, row, source[row * 2 + x] );

    for ( int row = 0; row < 4; ++row )
        for ( int x = 0; x < 2; ++x )
            f.graphics.pixel( x, row + y, panel[row * 2 + x] );

    const uint16_t expected[] = { 0xffe0, 0x07ff, 0xf81f, 0x07ff, BLUE, WHITE, WHITE, BLUE };
    f.expect( expected );
    slide.set( 220, true, false );
    EXPECT_EQ( slide.sample( 220, true ), 512u );
    EXPECT_EQ( slide.sample( 280, true ), 256u );
    slide.set( 280, true, true );
    EXPECT_EQ( slide.sample( 280, true ), 256u );
    EXPECT_EQ( slide.sample( 460, true ), 1024u );
    EXPECT_FALSE( slide.moving() );
    slide.set( UINT32_MAX - 59, true, false );
    EXPECT_EQ( slide.sample( 60, true ), 512u );
    EXPECT_EQ( slide.sample( 61, false ), 0u );
    EXPECT_FALSE( slide.moving() );
    slide.set( 1000, false, true );
    EXPECT_EQ( slide.position(), 1024u );
    slide.reset();
    EXPECT_EQ( slide.position(), 0u );

    using namespace pocketos;
    EXPECT_EQ( home_slide_offset( 4, 0 ), 0 );
    EXPECT_EQ( home_slide_offset( 4, home_slide_ms / 2 ), 2 );
    EXPECT_EQ( home_slide_offset( 4, home_slide_ms ), 4 );
    EXPECT_EQ( home_slide_offset( 4, home_reveal_ms ), 4 );
    EXPECT_EQ( home_icon_progress( 0 ), 0u );
    EXPECT_EQ( home_icon_progress( home_slide_ms ), 0u );
    EXPECT_EQ( home_icon_progress( home_slide_ms + home_empty_ms ), 0u );
    EXPECT_EQ( home_icon_progress( home_slide_ms + home_empty_ms + home_flight_ms / 2 ), 512u );
    EXPECT_EQ( home_icon_progress( home_reveal_ms ), motion_one );

    uint32_t previous = 0;

    for ( uint32_t t = 0; t <= home_reveal_ms; ++t ) {
        const auto next = home_icon_progress( t );
        EXPECT_TRUE( previous <= next && next <= motion_one );
        previous = next;
    }
}

TEST( Silk_PulseSlidesBothWaysAndProtectsMovingControls ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    auto& silk = s->silk;
    using E = PocketOSEventType;
    const int w = s->graphics.width(), h = s->graphics.height();
    auto paint = [&] {
        s->graphics.begin_frame();
        s->graphics.clear( BLUE );
        pocketos::update_animations( *os );
        silk.render( *os );

        const auto* pixels = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();
        return std::vector<uint16_t>( pixels, pixels + w * h );
    };

    os->set_animations_enabled( false );

    const auto under = paint();
    silk.toggle_pulse( *os );

    const auto open = paint();
    EXPECT_TRUE( open != under );
    silk.toggle_pulse( *os );
    EXPECT_TRUE( paint() == under );
    os->set_animations_enabled( true );
    silk.toggle_pulse( *os );
    EXPECT_TRUE( paint() == under );

    const int volume = s->service_registry.get_int( "/AUDIO/volume" );
    const PocketOSEvent tap{ E::Tap, int16_t( w - 20 ), 90 };

    silk.dispatch( *os, { E::DragStart, tap.x, tap.y } );
    silk.dispatch( *os, tap );
    EXPECT_EQ( s->service_registry.get_int( "/AUDIO/volume" ), volume );
    platform.ms += 120;

    const auto middle = paint();
    EXPECT_TRUE( std::equal( open.begin() + w * h / 2, open.end(), middle.begin() ) );
    EXPECT_TRUE( std::equal( under.begin() + w * h / 2, under.end(), middle.begin() + w * h / 2 ) );
    silk.toggle_pulse( *os );
    EXPECT_TRUE( paint() == middle ); // no jump at reversal
    platform.ms += 120;
    EXPECT_TRUE( paint() == under );
    silk.dispatch( *os, { E::DragEnd, tap.x, tap.y } );
    silk.toggle_pulse( *os );
    platform.ms += 240;
    EXPECT_TRUE( paint() == open );
    silk.dispatch( *os, { E::SwipeLeft, 2, 2, -40, 0 } );
    EXPECT_EQ( silk.view().quick_actions_page, 1 );
    EXPECT_TRUE( paint() == open ); // source at t=0
    platform.ms += 120;

    const auto horizontal = paint();
    platform.ms += 120;

    const auto app_page = paint();
    EXPECT_TRUE( app_page != open );

    for ( int y = 0; y < h; ++y ) {
        EXPECT_TRUE( std::equal(
            open.begin() + y * w + w / 2, open.begin() + ( y + 1 ) * w, horizontal.begin() + y * w ) );
        EXPECT_TRUE( std::equal( app_page.begin() + y * w, app_page.begin() + y * w + w / 2,
            horizontal.begin() + y * w + w / 2 ) );
    }

    silk.dispatch( *os, { E::SwipeRight, 2, 2, 40, 0 } );
    platform.ms += 120;
    EXPECT_TRUE( paint() == horizontal );
    silk.dispatch( *os, { E::DragStart, tap.x, tap.y } );
    platform.ms += 120;
    EXPECT_TRUE( paint() == open );
    silk.dispatch( *os, tap ); // touch began on moving controls
    EXPECT_EQ( s->service_registry.get_int( "/AUDIO/volume" ), volume );
    silk.dispatch( *os, { E::DragEnd, tap.x, tap.y } );
    silk.dispatch( *os, { E::SwipeLeft, 2, 2, -40, 0 } );
    platform.ms += 240;
    EXPECT_TRUE( paint() == app_page );
    silk.toggle_pulse( *os );
    platform.ms += 120;

    const auto closing = paint();
    EXPECT_TRUE( std::equal( app_page.begin() + w * h / 2, app_page.end(), closing.begin() ) );
    EXPECT_TRUE( std::equal( under.begin() + w * h / 2, under.end(), closing.begin() + w * h / 2 ) );
    silk.dispatch( *os, { E::SwipeDown, 0, 120, 0, 110 } );
    EXPECT_TRUE( paint() == closing );
    EXPECT_EQ( silk.view().quick_actions_page, 1 );
    os->set_animations_enabled( false );
    paint();
    EXPECT_EQ( silk.view().pulse_slide.position(), pocketos::motion_one );
    EXPECT_FALSE( silk.view().pulse_slide.moving() );
    os->set_animations_enabled( true );
    EXPECT_TRUE( paint() == app_page );
    os->set_animations_enabled( false );
    silk.toggle_pulse( *os );
    EXPECT_TRUE( paint() == under );
}

TEST( Silk_AppKeepsRunningButPaintsNothingUnderOpenPulse ) {
    using namespace pocketos;
    using E = PocketOSEventType;

    // An app that uses every way to the canvas, and counts what happens.
    static struct {
        int updates, frames, copies;
        bool hidden, leave, drawn;
        uint32_t* clock;
    } app;
    static uint16_t copy[368 * 448];

    app = {};

    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    auto& silk = s->silk;
    const int w = s->graphics.width(), h = s->graphics.height();
    auto step = [&]( int frames = 1 ) {
        while ( frames-- > 0 ) {
            platform.ms += 20;
            platform.us = platform.ms * 1000;
            os->loop();
        }
        return platform.fb;
    };
    const auto update = []( PocketOSAppContext& c ) {
        ++app.updates;
        app.hidden = c.hidden();

        // Counts on success only, like an animation that advances per frame.
        app.drawn = c.draw_rgb565_frame(
            c.width(), c.height(),
            []( void* user, uint16_t* out ) {
                ++app.frames;

                for ( int i = 0; i < 368 * 448; ++i )
                    out[i] = *static_cast<uint16_t*>( user );

                return true;
            },
            const_cast<uint16_t*>( &BLUE ), true );
        c.fill_rect( 0, 0, c.width(), 40, 0, RED );
        if ( c.copy_rgb565_frame( c.width(), c.height(), copy, sizeof copy / sizeof copy[0] ) ) ++app.copies;
        if ( app.clock ) *app.clock += 60;

        if ( app.leave ) {
            app.leave = false;
            c.launch_app( "LAUNCHER" );
        }
    };

    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );

    BorrowedApp borrowed( *os );
    borrowed.app.update = update;
    step( 40 );

    const auto under = step();
    EXPECT_EQ( under[size_t( w ) * ( h - 1 )], BLUE );
    EXPECT_FALSE( app.hidden );

    // Sliding: the app shows below the sheet, so it paints. At rest: hidden.
    silk.toggle_pulse( *os );
    app.frames = 0;
    step( 5 );
    EXPECT_TRUE( silk.view().pulse_slide.moving() );
    EXPECT_FALSE( app.hidden );
    EXPECT_EQ( app.frames, 5 );
    step( 10 );
    EXPECT_FALSE( silk.view().pulse_slide.moving() );
    app = {};

    const auto open = step( 4 );
    EXPECT_EQ( app.updates, 4 );
    EXPECT_EQ( app.frames, 0 );
    EXPECT_EQ( app.copies, 0 );
    EXPECT_TRUE( app.hidden );
    EXPECT_TRUE( app.drawn );
    EXPECT_FALSE( s->graphics.covered() ); // never left covered between frames

    // The visible frame is the one PULSE makes over a painted app.
    s->graphics.begin_frame();
    s->graphics.clear( GREEN );
    silk.render( *os );
    EXPECT_TRUE( platform.fb == open );

    // The pages of PULSE hide the app as well, also while they slide.
    silk.dispatch( *os, { E::SwipeLeft, 2, 2, -40, 0 } );

    const auto paging = step( 5 );
    EXPECT_TRUE( silk.view().pulse_pages.moving() );
    EXPECT_EQ( app.frames, 0 );
    EXPECT_TRUE( paging != open );
    s->graphics.begin_frame();
    s->graphics.clear( GREEN );
    silk.render( *os );
    EXPECT_TRUE( platform.fb == paging );
    step( 10 );

    // Closing starts with the sheet still at the top. The clock moves on
    // while the app draws, so the same frame can show the app already.
    silk.toggle_pulse( *os );
    app.frames = 0;
    app.clock = &platform.ms;
    EXPECT_EQ( silk.view().pulse_slide.position(), motion_one );
    os->loop();
    app.clock = nullptr;
    EXPECT_FALSE( app.hidden );
    EXPECT_EQ( app.frames, 1 );
    EXPECT_TRUE( silk.view().pulse_slide.position() < motion_one );
    EXPECT_TRUE( step( 15 ) == under );

    // An app that leaves while hidden: no PULSE pixels stay behind, with and
    // without motion.
    for ( const bool motion : { false, true } ) {
        os->set_animations_enabled( true );
        EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
        step( 40 );
        silk.toggle_pulse( *os );
        step( 15 );
        EXPECT_TRUE( app.hidden );
        os->set_animations_enabled( motion );
        app.leave = true;

        const auto left = step();
        EXPECT_TRUE( str_eq( s->apps[s->current_app].id, "LAUNCHER" ) );
        EXPECT_FALSE( silk.view().quick_actions_open );

        const uint16_t background = os->theme_color( ThemeBackgroundLow );
        EXPECT_TRUE( std::all_of(
            left.begin() + w * ( h / 2 ), left.end(), [&]( uint16_t p ) { return p == background; } ) );

        const auto home = step( 40 );
        s->graphics.clear( GREEN );
        EXPECT_TRUE( step() == home );
    }
}

TEST( GUI_ButtonShowsTheFingerExactlyWhileATapIsPending ) {
    using namespace pocketos;
    constexpr int X = 40, Y = 200, W = 160, H = 60; // the left button; the right one is 20 further
    static int taps[2];

    taps[0] = taps[1] = 0;

    static bool pressed = false, selected = false;
    pressed = selected = false;

    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    auto& silk = s->silk;
    const int w = s->graphics.width();

    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );

    BorrowedApp borrowed( *os );
    auto& app = borrowed.app;

    app.update = []( PocketOSAppContext& c ) {
        c.clear( BLUE );
        c.gui_button( X, Y, W, H, "", pressed, selected );
        PocketGUIButton( { X + W + 20, Y, 90, H }, "" ).render( c );
    };
    app.event = []( PocketOSAppContext&, const PocketOSEvent& e ) {
        if ( e.type != PocketOSEventType::Tap || e.y < Y || e.y >= Y + H ) return false;
        if ( e.x >= X && e.x < X + W ) ++taps[0];
        if ( e.x >= X + W + 20 && e.x < X + W + 110 ) ++taps[1];
        return true;
    };

    auto step = [&]( int frames = 1 ) {
        while ( frames-- > 0 ) {
            platform.ms += 20;
            platform.us = platform.ms * 1000;
            os->loop();
        }
    };
    auto finger = [&]( bool down, int x = 0, int y = 0 ) {
        s->hw.touching = down;
        s->hw.touch_x = uint16_t( x );
        s->hw.touch_y = uint16_t( y );
        step();
    };
    auto at = [&]( int x, int y ) { return platform.fb[size_t( y ) * w + x]; };
    auto left = [&] { return at( X + W / 2, Y + H / 2 ); };
    auto right = [&] { return at( X + W + 65, Y + H / 2 ); };

    step( 40 );

    const uint16_t idle = os->theme_color( ThemeBackgroundHigh );
    const uint16_t high = app.accent, low = mix565( app.accent, 0, 65 );
    const auto rest = platform.fb;

    EXPECT_EQ( left(), idle );
    EXPECT_EQ( right(), idle );

    // Down: only the button under the finger. Every changed pixel is its own.
    finger( true, X + 10, Y + 10 );
    EXPECT_EQ( left(), high );
    EXPECT_EQ( right(), idle );

    for ( int y = 0; y < s->graphics.height(); ++y )
        for ( int x = 0; x < w; ++x )
            if ( x < X || x >= X + W || y < Y || y >= Y + H )
                if ( at( x, y ) != rest[size_t( y ) * w + x] ) {
                    EXPECT_TRUE( false );
                    y = 1000;
                    break;
                }

    // It stays as long as the finger does, and goes with the tap.
    step( 20 );
    EXPECT_EQ( left(), high );
    EXPECT_EQ( taps[0], 0 );
    finger( false );
    EXPECT_TRUE( platform.fb == rest );
    EXPECT_EQ( taps[0], 1 );

    // Bounds are half open, like those of the tap.
    finger( true, X + W - 1, Y + H - 1 );
    EXPECT_EQ( left(), high );
    finger( false );
    EXPECT_EQ( taps[0], 2 );
    finger( true, X + W, Y + H - 1 );
    EXPECT_TRUE( platform.fb == rest );
    finger( false );
    EXPECT_EQ( taps[0], 2 );

    // Moving onto the neighbour within the tap distance moves the light, and
    // the tap goes there too. Farther is a swipe: no light, no tap.
    finger( true, X + W - 5, Y + 30 );
    EXPECT_EQ( left(), high );
    finger( true, X + W + 25, Y + 30 );
    EXPECT_EQ( left(), idle );
    EXPECT_EQ( right(), high );
    finger( false );
    EXPECT_EQ( taps[0], 2 );
    EXPECT_EQ( taps[1], 1 );
    finger( true, X + 20, Y + 30 );
    EXPECT_EQ( left(), high );
    finger( true, X + 55, Y + 30 );
    EXPECT_EQ( left(), idle );
    finger( true, X + 20, Y + 30 );
    EXPECT_EQ( left(), high ); // back: a tap again
    finger( true, X + 55, Y + 30 );
    finger( false );
    EXPECT_EQ( taps[0], 2 );

    // A button that is lit or chosen already still answers the finger.
    pressed = true;
    step();
    EXPECT_EQ( left(), high );
    finger( true, X + 20, Y + 30 );
    EXPECT_EQ( left(), low );
    finger( false );
    pressed = false;
    selected = true;
    step();
    EXPECT_EQ( left(), low );
    finger( true, X + 20, Y + 30 );
    EXPECT_EQ( left(), high );
    finger( false );
    selected = false;

    // It is direct feedback, not motion, so it stays without animations.
    os->set_animations_enabled( false );
    finger( true, X + 20, Y + 30 );
    EXPECT_EQ( left(), high );
    finger( false );
    EXPECT_TRUE( platform.fb == rest );
    os->set_animations_enabled( true );

    // PULSE takes the touch: the app below the moving sheet stays quiet.
    taps[0] = 0;
    silk.toggle_pulse( *os );
    step();
    finger( true, X + 20, Y + 30 );
    EXPECT_TRUE( silk.view().pulse_slide.moving() );
    EXPECT_FALSE( silk.app_touches( { X, Y, W, H } ) );
    step( 15 );
    EXPECT_FALSE( silk.app_touches( { X, Y, W, H } ) );
    finger( false );
    finger( true, X + 20, Y + 30 );
    EXPECT_FALSE( silk.app_touches( { X, Y, W, H } ) ); // at rest too
    finger( false );
    silk.toggle_pulse( *os );
    step();
    finger( true, X + 20, Y + 30 );
    step( 15 );
    EXPECT_EQ( silk.view().pulse_slide.position(), 0u );
    EXPECT_EQ( left(), idle ); // the touch began on moving controls, so no tap follows
    finger( false );
    EXPECT_EQ( taps[0], 0 );
    finger( true, X + 20, Y + 30 );
    EXPECT_EQ( left(), high );
    finger( false );
    EXPECT_EQ( taps[0], 1 );

    // A button in a console drawing is a picture: it has no tap.
    s->graphics.begin_frame();
    s->graphics.clear( BLUE );
    s->hw.touching = true;
    s->hw.touch_x = X + 20;
    s->hw.touch_y = Y + 30;
    silk.update( *os );
    EXPECT_TRUE( silk.app_touches( { X, Y, W, H } ) );
    gui_button( *os, X, Y, W, H, "", false, false );
    EXPECT_EQ( left(), idle );
    s->hw.touching = false;
}

TEST( Time_DoesNotRasterizeUnderOpenPulse ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    auto step = [&]( int frames ) {
        while ( frames-- > 0 ) {
            platform.ms += 20;
            platform.us = platform.ms * 1000;
            os->loop();
        }
        return platform.fb;
    };

    EXPECT_TRUE( s->silk.launch( *os, "TIME" ) );

    const auto clock = step( 40 );
    s->silk.toggle_pulse( *os );
    step( 15 );

    // hidden() is for this: the app does its own raster work, then asks the
    // canvas for spans. It must come back complete.
    s->silk.toggle_pulse( *os );
    EXPECT_TRUE( step( 15 ) == clock );
}

TEST( Silk_AppAndThemeRevealRespectGlobalMotion ) {
    using namespace pocketos;
    using E = PocketOSEventType;
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    auto& silk = s->silk;
    const int w = s->graphics.width(), h = s->graphics.height();
    auto paint = [&] {
        s->graphics.begin_frame();
        s->graphics.clear( BLUE );
        update_animations( *os );
        silk.render( *os );

        const auto* pixels = static_cast<const Graphics&>( s->graphics ).pixels();
        return std::vector<uint16_t>( pixels, pixels + w * h );
    };

    os->set_animations_enabled( false );
    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );

    const auto steady = paint();
    EXPECT_TRUE( silk.launch( *os, "CORE" ) );
    os->set_animations_enabled( true );
    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
    silk.dispatch( *os, { E::DragEnd } );
    EXPECT_TRUE( silk.view().app_reveal );

    const auto start = paint();
    EXPECT_TRUE( start != steady );
    EXPECT_EQ( start[w * ( h - 1 )], os->theme_color( ThemeBackgroundHigh ) );
    platform.ms += app_reveal_ms / 2;

    const auto mid = paint();
    EXPECT_TRUE( std::equal( steady.begin(), steady.begin() + w * h / 2, mid.begin() ) );
    platform.ms += app_reveal_ms / 2;
    EXPECT_TRUE( paint() == steady );
    EXPECT_FALSE( silk.view().app_reveal );
    EXPECT_TRUE( silk.launch( *os, "CORE" ) );
    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
    silk.dispatch( *os, { E::DragStart } );
    EXPECT_FALSE( silk.view().app_reveal );
    EXPECT_TRUE( paint() == steady );

    const uint16_t old_bg = os->theme_color( ThemeBackgroundLow );
    os->app_service_set( "THEME", "toggle", PocketOSValue::boolean( true ) );

    ServiceContext theme( os.get(), "THEME" );
    service_theme_update( theme );
    EXPECT_TRUE( s->theme_dark );
    EXPECT_TRUE( silk.view().theme_reveal );
    platform.ms += theme_reveal_ms / 2;

    const auto theme_mid = paint();

    for ( int row = 0; row < h; ++row )
        EXPECT_EQ( theme_mid[row * w + w - 1], old_bg );

    os->set_animations_enabled( false );
    EXPECT_FALSE( silk.view().theme_reveal );

    const auto dark = paint();

    for ( int row = 0; row < h; ++row )
        EXPECT_TRUE( std::equal(
            dark.begin() + row * w, dark.begin() + row * w + w / 2, theme_mid.begin() + row * w ) );

    os->set_animations_enabled( true );
    EXPECT_TRUE( paint() == dark );

    const auto before = os->theme_color( ThemeBackgroundLow );
    os->app_service_set( "THEME", "toggle", PocketOSValue::boolean( true ) );
    service_theme_update( theme );
    platform.ms += theme_reveal_ms / 2;

    const auto light_mid = paint();
    EXPECT_EQ( light_mid[w], before );
    platform.ms += theme_reveal_ms / 2;
    EXPECT_TRUE( paint() == steady );
    os->set_animations_enabled( false );
    EXPECT_TRUE( silk.launch( *os, "LAUNCHER" ) );
    EXPECT_FALSE( silk.view().home_reveal );
    silk.toggle_pulse( *os );
    os->set_animations_enabled( true );
    silk.dispatch( *os, { E::SwipeLeft, 2, 2, -40, 0 } );
    platform.ms += 120;
    paint();
    EXPECT_TRUE( silk.view().pulse_pages.moving() );
    os->set_animations_enabled( false );
    EXPECT_FALSE( silk.view().pulse_pages.moving() );
    EXPECT_EQ( silk.view().quick_actions_page, 1 );
    paint();
    os->set_animations_enabled( true );

    const auto enabled = paint();
    platform.ms += 240;
    EXPECT_TRUE( paint() == enabled );
    EXPECT_FALSE( silk.view().pulse_pages.moving() );
    os->set_animations_enabled( false );
    silk.toggle_pulse( *os );
    EXPECT_EQ( silk.view().pulse_slide.position(), 0u );
}

TEST( GUI_ReducedMotionDisablesInertiaAndBootMotion ) {
    TestPlatformState platform;
    auto os = make_booting_os( platform );

    os->set_animations_enabled( false );
    os->loop();
    EXPECT_FALSE( os->state_->boot_active );
    EXPECT_EQ( os->state_->silk.view().app_transition, 1.0f );

    PocketOSListViewState list;
    list.selected = 8;
    list.velocity = 50;

    auto view = pocketos::gui_list_begin( *os, list, "LIST", "TEST", 20, 56 );
    EXPECT_EQ( list.velocity, 0.0f );
    EXPECT_EQ( list.scroll, list.target_scroll );
    EXPECT_TRUE( view.scroll > 0 );

    const float prior = list.scroll;
    view = pocketos::gui_list_begin( *os, list, "LIST", "TEST", 20, 56 );
    EXPECT_EQ( view.scroll, prior );

    using E = PocketOSEventType;
    pocketos::gui_list_event( *os, list, { E::DragStart, 50, 100 }, 20 );
    pocketos::gui_list_event( *os, list, { E::Drag, 50, 80, 0, -20 }, 20 );
    pocketos::gui_list_begin( *os, list, "LIST", "TEST", 20, 56 );
    EXPECT_EQ( list.velocity, 0.0f );
    EXPECT_EQ( list.scroll, list.target_scroll );
    pocketos::gui_list_event( *os, list, { E::DragEnd, 50, 80, 0, -20 }, 20 );
    EXPECT_EQ( list.velocity, 0.0f );
}

TEST( MotionDemosPauseAndResumeWithoutStoppingAppRendering ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    for ( const char* id : { "FENIX", "FOUNTAIN" } ) {
        if ( !os->app_launch( id ) ) continue;

        PocketOSAppContext c( os.get(), id );
        auto draw = [&] {
            s->graphics.begin_frame();
            s->apps[s->current_app].update( c );

            const auto* px = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();
            return std::vector<uint16_t>( px, px + c.width() * c.height() );
        };

        os->set_animations_enabled( false );

        const auto static_frame = draw();
        platform.ms += 300;
        EXPECT_TRUE( draw() == static_frame );
        os->set_animations_enabled( true );
        platform.ms += 90;
        draw();
        platform.ms += 90;
        EXPECT_TRUE( draw() != static_frame );
    }
}

TEST( Silk_CompactPulsePagesNeverDrawBelowTheMovingPanel ) {
    using E = PocketOSEventType;
    for ( const auto& dims : { std::pair<int, int>{ 128, 64 }, { 240, 160 }, { 320, 240 } } ) {
        TestPlatformState platform;
        auto native = make_platform( platform );

        native.video_width = dims.first;
        native.video_height = dims.second;

        auto os = std::make_unique<PocketOS>( native );
        EXPECT_TRUE( os->init() );
        finish_boot( platform, *os );

        auto* s = os->state_;
        auto& silk = s->silk;
        const int w = s->graphics.width(), h = s->graphics.height();
        auto paint = [&] {
            s->graphics.begin_frame();
            s->graphics.clear( BLUE );
            pocketos::update_animations( *os );
            silk.render( *os );

            const auto* pixels = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();
            return std::vector<uint16_t>( pixels, pixels + w * h );
        };

        os->set_animations_enabled( false );

        const auto under = paint();
        silk.toggle_pulse( *os );

        const auto system = paint();
        os->set_animations_enabled( true );
        silk.toggle_pulse( *os );
        platform.ms += 120;

        const auto closing = paint();
        EXPECT_TRUE( std::equal( system.begin() + w * h / 2, system.end(), closing.begin() ) );
        EXPECT_TRUE( std::equal( under.begin() + w * h / 2, under.end(), closing.begin() + w * h / 2 ) );
        os->set_animations_enabled( false );
        paint();
        silk.toggle_pulse( *os );
        paint();
        silk.dispatch( *os, { E::SwipeLeft, 2, 2, -40, 0 } );
        EXPECT_EQ( silk.view().quick_actions_page, 1 );
        os->set_animations_enabled( true );

        const auto page = paint();
        silk.toggle_pulse( *os );
        platform.ms += 120;

        const auto halfway = paint();
        EXPECT_TRUE( std::equal( page.begin() + w * h / 2, page.end(), halfway.begin() ) );
        EXPECT_TRUE( std::equal( under.begin() + w * h / 2, under.end(), halfway.begin() + w * h / 2 ) );
    }
}

TEST( Silk_LaunchMotionHasExactEndpointsAndReversedProgress ) {
    using namespace pocketos;
    EXPECT_EQ( launch_flight_ms, 280u );
    EXPECT_EQ( launch_empty_ms, 40u );
    EXPECT_EQ( launch_slide_ms, 240u );
    EXPECT_EQ( launch_reveal_ms, 560u );
    EXPECT_EQ( launch_icon_progress( 0 ), 1024u );
    EXPECT_EQ( launch_icon_progress( 70 ), 864u );
    EXPECT_EQ( launch_icon_progress( 140 ), 512u );
    EXPECT_EQ( launch_icon_progress( 210 ), 160u );
    EXPECT_EQ( launch_icon_progress( 280 ), 0u );
    EXPECT_EQ( launch_icon_progress( 320 ), 0u );
    EXPECT_EQ( launch_slide_offset( 160, 319 ), 160 );
    EXPECT_EQ( launch_slide_offset( 160, 320 ), 160 );
    EXPECT_EQ( launch_slide_offset( 160, 380 ), 135 );
    EXPECT_EQ( launch_slide_offset( 160, 440 ), 80 );
    EXPECT_EQ( launch_slide_offset( 160, 500 ), 25 );
    EXPECT_EQ( launch_slide_offset( 160, 560 ), 0 );
    EXPECT_EQ( launch_slide_offset( 160, 600 ), 0 );
}

TEST( Silk_HomeAndLaunchMoveLiveAppFramesAndFlyIntoExactLauncherPixels ) {
    using namespace pocketos;
    using E = PocketOSEventType;

    for ( const auto& dims : { std::pair<int, int>{ 368, 448 }, { 240, 160 } } ) {
        TestPlatformState platform;
        auto native = make_platform( platform );

        native.video_width = dims.first;
        native.video_height = dims.second;

        auto os = std::make_unique<PocketOS>( native );
        EXPECT_TRUE( os->init() );
        finish_boot( platform, *os );

        auto* s = os->state_;
        auto& silk = s->silk;
        const int w = s->graphics.width(), h = s->graphics.height();
        const int bar = launcher_display_tokens( w, h ).titlebar;
        PocketOSAppContext launcher( os.get(), "LAUNCHER" );
        auto pixels = [&] {
            const auto* px = static_cast<const Graphics&>( s->graphics ).pixels();
            return std::vector<uint16_t>( px, px + w * h );
        };
        auto paint = [&]( uint32_t dt = 0u ) {
            platform.ms += dt;
            platform.us = platform.ms * 1000u;
            os->invalidate();
            os->loop();
            return pixels();
        };

        for ( bool dark : { false, true } ) {
            s->theme_dark = dark;
            os->set_animations_enabled( false );
            EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
            silk.home( *os );

            const auto stable = paint();
            EXPECT_TRUE( silk.launch( *os, "HELLO" ) );

            const auto live = paint();
            EXPECT_TRUE( live != stable );

            const auto bg = os->theme_color( ThemeBackgroundLow );
            os->set_animations_enabled( true );
            silk.dispatch( *os, { E::KeyEscape } );
            EXPECT_TRUE( silk.view().home_reveal );
            EXPECT_TRUE( silk.transition_active() );
            EXPECT_EQ( launcher.home_icon_progress(), 0u );
            EXPECT_TRUE( paint() == live ); // complete last-presented frame, not a reconstruction
            EXPECT_EQ( silk.dispatch( *os, { E::KeyActivate } ), SilkDispatchResult::Handled );
            EXPECT_EQ( silk.dispatch( *os, { E::SwipeLeft } ), SilkDispatchResult::Handled );
            EXPECT_EQ( silk.dispatch( *os, { E::KeyNextPage } ), SilkDispatchResult::Handled );
            EXPECT_STREQ( s->apps[s->current_app].id, "LAUNCHER" );

            uint32_t at = 0;

            for ( const auto target : { home_slide_ms / 4, home_slide_ms / 2, home_slide_ms - 16u } ) {
                const auto moving = paint( target - at );
                at = target;
                EXPECT_TRUE( silk.transition_active() );

                const int rows = home_slide_offset( h, target );
                std::vector<uint16_t> expected( w * h, bg );

                std::copy( live.begin() + w * rows, live.end(), expected.begin() );
                EXPECT_TRUE( moving == expected ); // all RGB565 pixels, title bar included
            }

            const auto empty = paint( home_slide_ms - at );
            EXPECT_TRUE( silk.transition_active() );
            EXPECT_TRUE( std::equal( stable.begin(), stable.begin() + w * bar, empty.begin() ) );
            EXPECT_TRUE(
                std::all_of( empty.begin() + w * bar, empty.end(), [&]( uint16_t p ) { return p == bg; } ) );
            EXPECT_TRUE( paint( home_empty_ms / 2 ) == empty );
            EXPECT_EQ( launcher.home_icon_progress(), 0u );

            const auto flying = paint( home_empty_ms - home_empty_ms / 2 + home_flight_ms / 2 );
            EXPECT_EQ( launcher.home_icon_progress(), motion_one / 2 );
            EXPECT_TRUE( flying != stable );
            EXPECT_TRUE( flying != empty );

            // Independently obtain the unfaded launcher layer at the same
            // progress; each body pixel must have exactly the shell's opacity.
            s->graphics.begin_frame();
            s->apps[0].update( launcher );

            const auto opaque = pixels();
            const uint8_t alpha =
                uint8_t( ( ( motion_one - motion_one / 2 ) * 255u + motion_one / 2 ) / motion_one );
            bool alpha_exact = true;

            for ( int i = w * bar; i < w * h; ++i )
                if ( flying[i] != mix565( opaque[i], bg, alpha ) ) {
                    alpha_exact = false;
                    break;
                }

            EXPECT_TRUE( alpha_exact );

            if ( w == 368 ) {
                // Independent geometry check on the middle tile: 150%
                // physical width/height and displacement relative to the
                // grid's centre at the halfway point of the flight.
                const pocketos_launcher::VisibleCatalogue catalogue(
                    int( s->app_count ), [&]( int i ) { return s->apps[i].id; } );
                const pocketos_launcher::Layout l( w, h, catalogue.count );
                const int col = l.columns / 2, row = l.rows / 2;
                const int cx = l.x( col ) + l.tile_width / 2, cy = l.y( row ) + l.tile_height / 2;
                const int ox = w / 2, oy = ( l.top + l.bottom ) / 2;
                const auto enlarge = []( int n ) { return ( 3 * n + ( n >= 0 ? 1 : -1 ) ) / 2; };
                const int fx = ox + enlarge( cx - ox ), fy = oy + enlarge( cy - oy );
                const int half = enlarge( l.tile_width ) / 2;
                const auto tile_color = stable[cy * w + l.x( col ) + 2];

                EXPECT_TRUE( tile_color != bg );
                EXPECT_EQ( opaque[fy * w + fx - half + 1], tile_color );
                EXPECT_EQ( opaque[fy * w + fx + half - 2], tile_color );
                EXPECT_EQ( opaque[fy * w + fx - half - 2], bg );
                EXPECT_EQ( opaque[fy * w + fx + half + 1], bg );
                EXPECT_EQ( opaque[( fy - half + 1 ) * w + fx], tile_color );
                EXPECT_EQ( opaque[( fy + half - 2 ) * w + fx], tile_color );
                EXPECT_EQ( opaque[( fy - half - 2 ) * w + fx], bg );
            }

            EXPECT_TRUE( paint( home_flight_ms - home_flight_ms / 2 ) == stable );
            EXPECT_EQ( launcher.home_icon_progress(), motion_one );
            EXPECT_FALSE( silk.view().home_reveal );
            EXPECT_FALSE( silk.transition_active() );

            // Launch is the inverse spectacle. The current app identity changes
            // now, but the outgoing source is still the exact launcher layer.
            EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
            EXPECT_STREQ( s->apps[s->current_app].id, "HELLO" );
            EXPECT_TRUE( silk.view().launcher_departure );
            EXPECT_TRUE( silk.transition_active() );
            EXPECT_EQ( launcher.home_icon_progress(), motion_one );
            EXPECT_TRUE( paint() == stable );

            const auto blocked = [&] {
                EXPECT_EQ( silk.dispatch( *os, { E::Tap, int16_t( w / 2 ), int16_t( h * 3 / 5 ) } ),
                    SilkDispatchResult::Handled );
                EXPECT_EQ( silk.dispatch( *os, { E::KeyActivate } ), SilkDispatchResult::Handled );
                EXPECT_FALSE( silk.view().alert_active ); // HELLO's button was never tapped.
                EXPECT_STREQ( s->apps[s->current_app].id, "HELLO" );
                EXPECT_FALSE( silk.view().quick_actions_open );
                EXPECT_TRUE( silk.transition_active() );
            };
            blocked();
            EXPECT_TRUE( paint( launch_flight_ms / 2 ) == flying );
            EXPECT_EQ( launcher.home_icon_progress(), motion_one / 2 );
            blocked();
            EXPECT_TRUE( paint( launch_flight_ms - launch_flight_ms / 2 ) == empty );
            EXPECT_EQ( launcher.home_icon_progress(), 0u );
            EXPECT_TRUE( paint( launch_empty_ms / 2 ) == empty );
            EXPECT_TRUE( silk.transition_active() );
            blocked();

            const auto arrival = paint( launch_empty_ms - launch_empty_ms / 2 );
            EXPECT_TRUE(
                std::all_of( arrival.begin(), arrival.end(), [&]( uint16_t p ) { return p == bg; } ) );

            const auto halfway = paint( launch_slide_ms / 2 );

            // The bottom half of the REAL app, including its backdrop, begins
            // at the top; remaining rows are pristine theme background.
            std::vector<uint16_t> expected( w * h, bg );

            std::copy( live.begin() + w * ( h / 2 ), live.end(), expected.begin() );
            EXPECT_TRUE( halfway == expected );
            blocked();

            // The complete frame, including its own title bar, must land
            // without a residual launcher or transition tint.
            EXPECT_TRUE( paint( launch_slide_ms - launch_slide_ms / 2 ) == live );
            EXPECT_FALSE( silk.view().launcher_departure );
            EXPECT_FALSE( silk.transition_active() );

            // Reduced motion interrupts the reverse flight and incoming slide.
            for ( const auto delay :
                { launch_flight_ms / 2, launch_flight_ms + launch_empty_ms + launch_slide_ms / 2 } ) {
                os->set_animations_enabled( false );
                silk.home( *os );
                EXPECT_TRUE( paint() == stable );
                os->set_animations_enabled( true );
                EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
                paint( delay );
                os->set_animations_enabled( false );
                EXPECT_TRUE( paint() == live );
                EXPECT_FALSE( silk.view().launcher_departure );
                EXPECT_FALSE( silk.transition_active() );
            }

            silk.home( *os );
            EXPECT_TRUE( paint() == stable );
            EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
            EXPECT_TRUE( paint() == live );
            EXPECT_FALSE( silk.transition_active() );
            silk.home( *os );
            EXPECT_TRUE( paint() == stable );

            // Reduced motion interrupts both the outgoing and arriving phases.
            for ( const auto delay :
                { home_slide_ms / 2, home_slide_ms + home_empty_ms + home_flight_ms / 2 } ) {
                os->set_animations_enabled( false );
                EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
                paint();
                os->set_animations_enabled( true );
                silk.home( *os );
                paint( delay );
                os->set_animations_enabled( false );
                EXPECT_TRUE( paint() == stable );
                EXPECT_FALSE( silk.view().home_reveal );
                EXPECT_FALSE( silk.transition_active() );
            }

            EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
            paint();
            silk.home( *os );
            EXPECT_TRUE( paint() == stable );
            EXPECT_FALSE( silk.transition_active() );
        }
    }
}

TEST( Silk_LaunchAndHomeChimesAreDistinctSingleMutedAndHaveToneFallback ) {
    using namespace pocketos;
    TestPlatformState platform;
    auto native = make_platform( platform );

    native.audio_play_pcm_s16 = []( void* u, const int16_t* samples, size_t frames, uint32_t rate,
                                    uint8_t channels ) {
        auto& p = fixture( u );
        ++p.pcm_oneshots;
        p.pcm_frames = frames;
        p.pcm_rate = rate;
        p.pcm_channels = channels;
        p.pcm_non_silent =
            std::any_of( samples, samples + frames * channels, []( int16_t v ) { return v != 0; } );
        p.pcm_silent_edges = samples[0] == 0 && samples[frames * channels - 1] == 0;

        uint32_t hash = 2166136261u;

        for ( size_t i = 0; i < frames * channels; ++i ) {
            const auto v = uint16_t( samples[i] );
            hash = ( hash ^ uint8_t( v ) ) * 16777619u;
            hash = ( hash ^ uint8_t( v >> 8 ) ) * 16777619u;
        }

        p.pcm_signature = hash;
        return p.accept_pcm;
    };

    auto os = std::make_unique<PocketOS>( native );
    EXPECT_TRUE( os->init() );
    finish_boot( platform, *os );

    auto& silk = os->state_->silk;
    ServiceContext audio( os.get(), "AUDIO" );
    auto step = [&]( uint32_t dt ) {
        platform.ms += dt;
        platform.us = platform.ms * 1000u;
        os->loop();
    };
    auto check = [&]( uint32_t signature ) {
        EXPECT_EQ( platform.pcm_channels, 1 );
        EXPECT_EQ( platform.pcm_rate, 16000u );
        EXPECT_EQ( platform.pcm_frames, 2880u );
        EXPECT_TRUE( platform.pcm_non_silent );
        EXPECT_TRUE( platform.pcm_silent_edges );
        EXPECT_EQ( platform.pcm_signature, signature );
    };
    constexpr uint32_t confirm = 0xd7712d78u, cancel = 0xa88fc47eu;
    const int before = platform.pcm_oneshots;

    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
    service_audio_update( audio );
    EXPECT_EQ( platform.pcm_oneshots, before + 1 );
    check( confirm );
    EXPECT_TRUE( silk.launch( *os, "HELLO" ) ); // already active; never restart the sound
    step( launch_reveal_ms );
    EXPECT_EQ( platform.pcm_oneshots, before + 1 );
    silk.home( *os );
    service_audio_update( audio );
    EXPECT_EQ( platform.pcm_oneshots, before + 2 );
    check( cancel );
    step( home_reveal_ms );
    silk.home( *os ); // already HOME; never restart the sound
    EXPECT_EQ( platform.pcm_oneshots, before + 2 );

    const int tones = platform.tones;
    os->app_service_set( "AUDIO", "muted", PocketOSValue::boolean( true ) );
    service_audio_update( audio );
    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
    service_audio_update( audio );
    step( launch_reveal_ms );
    silk.home( *os );
    service_audio_update( audio );
    step( home_reveal_ms );
    EXPECT_EQ( platform.pcm_oneshots, before + 2 );
    EXPECT_EQ( platform.tones, tones );
    os->app_service_set( "AUDIO", "muted", PocketOSValue::boolean( false ) );
    service_audio_update( audio );

    platform.accept_pcm = false;

    const int tones_before_fallback = platform.tones;
    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
    service_audio_update( audio );
    EXPECT_EQ( platform.pcm_oneshots, before + 3 );
    check( confirm );
    EXPECT_EQ( platform.tones, tones_before_fallback + 1 );
    EXPECT_TRUE( platform.last_hz > 0 && platform.last_ms > 0 );

    const int confirm_hz = platform.last_hz, confirm_ms = platform.last_ms;
    step( launch_reveal_ms );
    silk.home( *os );
    service_audio_update( audio );
    EXPECT_EQ( platform.pcm_oneshots, before + 4 );
    check( cancel );
    EXPECT_EQ( platform.tones, tones_before_fallback + 2 );
    EXPECT_TRUE( platform.last_hz > 0 && platform.last_ms > 0 );
    EXPECT_TRUE( platform.last_hz != confirm_hz || platform.last_ms != confirm_ms );

    // Reduced motion still provides single audio confirmation, no animation.
    step( home_reveal_ms );
    platform.accept_pcm = true;
    os->set_animations_enabled( false );
    EXPECT_TRUE( silk.launch( *os, "HELLO" ) );
    service_audio_update( audio );
    EXPECT_EQ( platform.pcm_oneshots, before + 5 );
    check( confirm );
    EXPECT_FALSE( silk.transition_active() );
}

TEST( Launcher_CompactFourSquareTilesAndSolidKeyboardFocus ) {
    using E = PocketOSEventType;
    for ( const bool portrait : { false, true } ) {
        const int w = portrait ? 135 : 240, h = portrait ? 240 : 135;
        TestPlatformState platform;
        auto native = make_platform( platform );

        native.video_width = w;
        native.video_height = h;

        auto os = std::make_unique<PocketOS>( native );
        EXPECT_TRUE( os->init() );
        finish_boot( platform, *os );
        os->set_animations_enabled( false );

        auto* s = os->state_;
        PocketOSAppContext c( os.get(), "LAUNCHER" );
        const auto& app = s->apps[0];
        const pocketos_launcher::VisibleCatalogue cat(
            int( s->app_count ), [&]( int i ) { return s->apps[i].id; } );
        const pocketos_launcher::Layout l( w, h, cat.count );

        EXPECT_TRUE( l.compact_tiles );
        EXPECT_TRUE( l.valid() );
        EXPECT_EQ( l.page_size, 4 );
        EXPECT_EQ( l.columns, portrait ? 2 : 4 );
        EXPECT_EQ( l.rows, portrait ? 2 : 1 );
        EXPECT_EQ( l.tile_width, l.tile_height );
        EXPECT_TRUE( l.tile_width >= 54 );
        EXPECT_TRUE( l.icon >= 32 );
        EXPECT_TRUE( l.label_height >= 12 );
        EXPECT_TRUE( c.text_width_at_height( "Spectacle", PocketOSTextSize::Normal, 10 ) <= l.label_width() );

        for ( int i = 0; i < 4; ++i ) {
            const int x = l.x( i % l.columns ), y = l.y( i / l.columns );
            EXPECT_EQ( l.slot_at( x + l.tile_width - 3, y + l.tile_height / 2 ), i );
            EXPECT_EQ( l.slot_at( x + l.tile_width, y + l.tile_height / 2 ), -1 );
        }

        for ( const bool dark : { false, true } ) {
            s->theme_dark = dark;
            app.init( c );
            EXPECT_TRUE( app.event( c, { E::KeyRight } ) );
            s->graphics.begin_frame();
            app.update( c );

            const auto* pixels = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();

            // The gap below the square icon is painted only for the selected
            // tile, and its focus fill continues behind the entire text area.
            for ( int i = 0; i < 4; ++i ) {
                const int x = l.x( i % l.columns ), y = l.y( i / l.columns );
                const uint16_t bg = c.theme_color( PocketOSThemeColor::Background );
                const uint16_t expected = i == 1 ? c.theme_color( PocketOSThemeColor::AccentBright ) : bg;
                const int label_y = y + l.tile_height + l.label_gap;

                for ( int px = x + 7; px < x + l.tile_width - 7; ++px )
                    EXPECT_EQ( pixels[( label_y - 1 ) * w + px], expected );

                EXPECT_EQ( pixels[( label_y + l.label_height ) * w + x + l.tile_width / 2], expected );
                EXPECT_EQ( pixels[( y + l.tile_height / 2 ) * w + x + l.tile_width + l.gap / 2], bg );

                bool has_label_ink = false;

                for ( int py = label_y; py < label_y + l.label_height; ++py )
                    for ( int px = x; px < x + l.tile_width; ++px )
                        has_label_ink |= pixels[py * w + px] != expected;

                EXPECT_TRUE( has_label_ink );
            }

            EXPECT_TRUE( app.event( c, { E::KeyNextPage } ) );
            s->graphics.begin_frame();
            app.update( c );
            EXPECT_TRUE( app.event( c, { E::KeyActivate } ) );
            EXPECT_STREQ( s->apps[s->current_app].id, s->apps[cat.at( 5 )].id );
            EXPECT_TRUE( os->app_launch( "LAUNCHER" ) );
        }
    }
}

TEST( Launcher_PageSlideRendersBothDirectionsAndProtectsHitTests ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    PocketOSAppContext c( os.get(), "LAUNCHER" );
    const auto& launcher = s->apps[0];
    const pocketos_launcher::VisibleCatalogue catalogue(
        int( s->app_count ), [&]( int i ) { return s->apps[i].id; } );
    const int w = c.width(), h = c.height();
    const pocketos_launcher::Layout l( w, h, catalogue.count );

    EXPECT_TRUE( l.page_count > 1 );

    auto paint = [&] {
        s->graphics.begin_frame();
        launcher.update( c );

        const auto* pixels = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();
        return std::vector<uint16_t>( pixels, pixels + w * h );
    };
    using E = PocketOSEventType;

    os->set_animations_enabled( false );
    launcher.init( c );

    const auto first = paint();
    EXPECT_TRUE( launcher.event( c, { E::SwipeLeft } ) );

    const auto second = paint();
    EXPECT_TRUE( first != second );
    launcher.init( c );
    os->set_animations_enabled( true );
    EXPECT_TRUE( launcher.event( c, { E::SwipeLeft } ) );
    EXPECT_TRUE( paint() == first );
    platform.ms += 120;

    const auto middle = paint();

    for ( int y = 0; y < h; ++y ) {
        const int row = y * w;
        EXPECT_TRUE(
            std::equal( first.begin() + row + w / 2, first.begin() + row + w, middle.begin() + row ) );
        EXPECT_TRUE(
            std::equal( second.begin() + row, second.begin() + row + w / 2, middle.begin() + row + w / 2 ) );
    }

    PocketOSEvent tap{ E::Tap };
    tap.x = l.x( 0 ) + l.tile_width / 2;
    tap.y = l.y( 0 ) + l.tile_height / 2;
    EXPECT_TRUE( launcher.event( c, tap ) );
    EXPECT_TRUE( launcher.event( c, { E::KeyActivate } ) );
    EXPECT_STREQ( s->apps[s->current_app].id, "LAUNCHER" );

    auto drag = tap;
    drag.type = E::DragStart;
    EXPECT_TRUE( launcher.event( c, drag ) );
    platform.ms += 120;
    EXPECT_TRUE( paint() == second );
    EXPECT_TRUE( launcher.event( c, tap ) );
    EXPECT_STREQ( s->apps[s->current_app].id, "LAUNCHER" );
    drag.type = E::DragEnd;
    launcher.event( c, drag );
    EXPECT_TRUE( launcher.event( c, { E::SwipeRight } ) );
    EXPECT_TRUE( paint() == second );
    platform.ms += 120;
    EXPECT_TRUE( paint() == middle );
    platform.ms += 120;
    EXPECT_TRUE( paint() == first );
    EXPECT_TRUE( launcher.event( c, { E::SwipeRight } ) );

    auto wrap = c.page_slide( l.page_count - 1, catalogue.count );
    EXPECT_EQ( wrap.source_x, 0 );
    EXPECT_EQ( wrap.target_x, -w );
    EXPECT_TRUE( launcher.event( c, { E::SwipeLeft } ) );
    wrap = c.page_slide( 0, catalogue.count );
    EXPECT_EQ( wrap.source, l.page_count - 1 );
    EXPECT_EQ( wrap.target_x, w );
    platform.ms += 240;
    EXPECT_TRUE( paint() == first );
    EXPECT_TRUE( launcher.event( c, { E::SwipeLeft } ) );
    os->set_animations_enabled( false );
    EXPECT_TRUE( paint() == second );
    EXPECT_TRUE( launcher.event( c, tap ) );
    EXPECT_STREQ( s->apps[s->current_app].id, s->apps[catalogue.at( 1 + l.page_size )].id );
    EXPECT_TRUE( os->app_launch( "LAUNCHER" ) );
    EXPECT_TRUE( paint() == first );
}

TEST( Launcher_UsesProfileSquareTilesAndLaunchesSelectedApplication ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );

    state->graphics.begin_frame();

    PocketOSAppContext context( os.get(), "LAUNCHER" );
    state->apps[state->current_app].update( context );
    EXPECT_TRUE( state->graphics.damage().valid );

    const uint16_t* pixels = state->graphics.pixels();
    EXPECT_EQ( pixels[65 * state->graphics.stride() + 45], 0x35DF );
    EXPECT_EQ( pixels[60 * state->graphics.stride() + 2], os->theme_color( pocketos::ThemeBackgroundLow ) );

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 98;
    tap.y = 110;
    pocketos::dispatch_shell_event( *os, tap );
    EXPECT_STREQ( state->apps[state->current_app].id, "TODO" );

    PocketOSAppContext todo( os.get(), "TODO" );
    auto& app = state->apps[state->current_app];
    const int w = todo.width(), h = todo.height();
    const auto kb = state->silk.keyboard_bounds( *os );
    auto center = [&]( int row ) { return kb.y + kb.h * ( 2 * row + 1 ) / 12; };
    auto press = [&]( int x, int y ) {
        tap.x = x;
        tap.y = y;
        EXPECT_EQ( pocketos::dispatch_shell_event( *os, tap ), pocketos::SilkDispatchResult::Handled );
    };

    app.update( todo );
    press( w / 2, h - 30 );
    app.update( todo );
    press( w / 20, center( 2 ) ); // Q
    press( 9 * w / 10, center( 0 ) ); // Delete
    press( w / 10, center( 3 ) ); // A
    press( 9 * w / 10, center( 5 ) ); // Done
    app.update( todo );
    EXPECT_EQ( pixels[( h - 12 ) * state->graphics.stride() + w / 2], 0x35DF );
    press( w / 2, 67 + ( h >= 640 ? 63 : h >= 460 ? 48 : 33 ) + 18 );
    app.update( todo );

    const int row = 67 + ( h >= 640 ? 63 : h >= 460 ? 48 : 33 ) + 18;
    const int answer_y = 70 + 4 * ( ( h - 80 ) / 5 ) + 10;
    auto finish_task = [&] {
        press( 3 * w / 4, answer_y ); // Actionable
        press( 3 * w / 4, answer_y ); // By me
        press( 3 * w / 10, 80 ); // Today
        press( w / 2, row ); // Mark finished
        press( 9 * w / 10, 80 ); // Finished
        press( w / 2, row ); // Open the decision screen
    };

    finish_task();
    press( 3 * w / 4, answer_y ); // Re-open
    press( w / 2, row ); // Task is back in Inbox
    finish_task();
    press( w / 4, answer_y ); // Delete
    tap.x = w / 2;
    tap.y = row;
    EXPECT_FALSE( app.event( todo, tap ) );
    tap.y = 110;
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "LAUNCHER" ) );
    platform.ms += pocketos::home_reveal_ms;
    tap.x = 184;
    pocketos::dispatch_shell_event( *os, tap );
    EXPECT_STREQ( state->apps[state->current_app].id, "GROVEGUARD" );
}

TEST( LauncherAndDiagnosticLists_KeepPerInstanceState ) {
    TestPlatformState pa, pb;
    auto a = make_os( pa ), b = make_os( pb );
    PocketOSAppContext la( a.get(), "LAUNCHER" ), lb( b.get(), "LAUNCHER" );
    auto* sa = static_cast<uint8_t*>( la.private_memory( 3 ) );
    auto* sb = static_cast<uint8_t*>( lb.private_memory( 3 ) );

    EXPECT_TRUE( sa && sb && sa != sb );
    EXPECT_EQ( la.private_memory_capacity(), POCKETOS_PRIVATE_MEMORY_BYTES );
    EXPECT_EQ( sa[0], 0u );
    EXPECT_EQ( sb[0], 0u );

    PocketOSEvent e{};
    e.type = PocketOSEventType::KeyNextPage;

    const auto& launcher = a->state_->apps[a->state_->current_app];
    EXPECT_TRUE( launcher.event( la, e ) );
    EXPECT_EQ( sa[0], 1u );
    EXPECT_EQ( sb[0], 0u );
    e.type = PocketOSEventType::KeyRight;
    EXPECT_TRUE( launcher.event( lb, e ) );
    EXPECT_EQ( sb[1], 1u );
    EXPECT_EQ( sa[1], 0u );
    EXPECT_EQ( sa[0], 1u );
    launcher.init( lb );
    EXPECT_EQ( sb[0], 0u );
    EXPECT_EQ( sb[1], 0u );
    EXPECT_EQ( sa[0], 1u );

    for ( const char* id : { "APPMGR", "REGISTRY", "LOG" } ) {
        EXPECT_TRUE( a->app_launch( id ) );
        EXPECT_TRUE( b->app_launch( id ) );

        PocketOSAppContext ca( a.get(), id ), cb( b.get(), id );
        const auto& app = a->state_->apps[a->state_->current_app];

        // APPS and REGISTRY always have rows; logging receives explicit entries.
        if ( strcmp( id, "LOG" ) == 0 ) {
            pocketos::core_log( *a, pocketos::LogLevel::Info, "TEST", "list state" );
            pocketos::ServiceContext logging( a.get(), "LOG" );
            pocketos::service_logging_update( logging );
        }

        {
            pocketos_app::ScopedListState l( ca );
            l.value.selected = 3;
            l.value.scroll = 12.5f;
        }

        {
            pocketos_app::ScopedListState l( cb );
            EXPECT_EQ( l.value.selected, 0 );
            EXPECT_EQ( l.value.scroll, 0.0f );
        }

        {
            pocketos_app::ScopedListState l( ca );
            EXPECT_EQ( l.value.selected, 3 );
            EXPECT_EQ( l.value.scroll, 12.5f );
        }

        e.type = PocketOSEventType::DragStart;
        e.y = 140;

        const bool consumed = app.event( ca, e );
        EXPECT_TRUE( consumed );

        if ( consumed ) {
            {
                pocketos_app::ScopedListState l( ca );
                EXPECT_TRUE( l.value.dragging );
            }
            {
                pocketos_app::ScopedListState l( cb );
                EXPECT_FALSE( l.value.dragging );
            }
        }
    }
}

TEST( EventDemoApps_KeepCountersAndCursorPerInstance ) {
    TestPlatformState pa, pb;
    auto a = make_os( pa ), b = make_os( pb );

    EXPECT_TRUE( a->app_launch( "EVENTTX" ) );
    EXPECT_TRUE( b->app_launch( "EVENTTX" ) );

    PocketOSAppContext ta( a.get(), "EVENTTX" ), tb( b.get(), "EVENTTX" );
    auto& tx = a->state_->apps[a->state_->current_app];
    PocketOSEvent tap{};

    tap.type = PocketOSEventType::Tap;
    tap.x = 180;
    tap.y = 280;
    EXPECT_TRUE( tx.event( ta, tap ) );
    EXPECT_TRUE( tx.event( ta, tap ) );
    EXPECT_TRUE( tx.event( tb, tap ) );

    {
        pocketos_app::ScopedEventTxState sa( ta ), sb( tb );
        EXPECT_TRUE( sa && sb );
        EXPECT_EQ( sa.value.count, 2u );
        EXPECT_EQ( sb.value.count, 1u );
    }

    const auto permissions = tx.permissions;
    tx.permissions = 0;
    EXPECT_TRUE( tx.event( ta, tap ) );
    tx.permissions = permissions;

    {
        pocketos_app::ScopedEventTxState sa( ta );
        EXPECT_EQ( sa.value.count, 2u );
    }

    EXPECT_EQ( a->state_->ipc_sequence, 2u );
    EXPECT_EQ( b->state_->ipc_sequence, 1u );
    EXPECT_TRUE( a->app_launch( "EVENTRX" ) );
    EXPECT_TRUE( b->app_launch( "EVENTRX" ) );

    PocketOSAppContext ra( a.get(), "EVENTRX" ), rb( b.get(), "EVENTRX" );
    const auto& rx = a->state_->apps[a->state_->current_app];

    rx.update( ra );

    {
        pocketos_app::ScopedEventRxState sa( ra ), sb( rb );
        EXPECT_EQ( sa.value.sequence, 2u );
        EXPECT_STREQ( sa.value.message, "HelloEvent #2" );
        EXPECT_EQ( sb.value.sequence, 0u );
        EXPECT_STREQ( sb.value.message, "Waiting for HelloEvent" );
    }

    rx.update( rb );

    {
        pocketos_app::ScopedEventRxState sb( rb );
        EXPECT_EQ( sb.value.sequence, 1u );
        EXPECT_STREQ( sb.value.message, "HelloEvent #1" );
    }

    EXPECT_TRUE( b->app_launch( "EVENTTX" ) );
    EXPECT_TRUE( tx.event( tb, tap ) );
    EXPECT_TRUE( b->app_launch( "EVENTRX" ) );
    rx.update( rb );

    {
        pocketos_app::ScopedEventRxState sb( rb );
        EXPECT_EQ( sb.value.sequence, 2u );
        EXPECT_STREQ( sb.value.message, "HelloEvent #2" );
    }

    rx.update( ra );

    {
        pocketos_app::ScopedEventRxState sa( ra );
        EXPECT_EQ( sa.value.sequence, 2u );
        EXPECT_STREQ( sa.value.message, "HelloEvent #2" );
    }
}

TEST( Logging_RetentionWrapOffsetsAndPerInstanceSerial ) {
    TestPlatformState pa, pb;
    auto a = make_os( pa ), b = make_os( pb );
    auto* s = a->state_;

    s->log_head = 0;
    s->log_count = 0;
    s->log_serial_pending = 0;
    s->log_write_seq = UINT32_MAX - 10;
    s->log_serial = false;

    for ( int i = 0; i < 32; ++i )
        pocketos::core_log( *a, pocketos::LogLevel::Info, "TEST", "entry %d", i );

    EXPECT_EQ( s->log_count, 24u );
    EXPECT_EQ( s->log_serial_pending, 24u );
    EXPECT_EQ( s->log_write_seq, 21u );
    EXPECT_STREQ( pocketos::log_at_age( *s, 0 )->message, "entry 31" );
    EXPECT_STREQ( pocketos::log_at_age( *s, 23 )->message, "entry 8" );
    EXPECT_TRUE( pocketos::log_at_age( *s, 24 ) == nullptr );

    pocketos::ServiceContext logging( a.get(), "LOG" );
    PocketOSAppContext c( a.get(), "LOG" );

    c.service_set_int( "LOG", "view_offset", INT32_MAX );
    pocketos::service_logging_update( logging );
    EXPECT_EQ( c.service_int( "LOG", "view_offset" ), 23 );
    EXPECT_STREQ( c.service_string( "LOG", "view0" ), "entry 8" );
    EXPECT_STREQ( c.service_string( "LOG", "view1" ), "" );
    EXPECT_STREQ( c.service_string( "LOG", "view1_meta" ), "" );
    c.service_set_int( "LOG", "view_offset", INT32_MIN );
    pocketos::service_logging_update( logging );
    EXPECT_EQ( c.service_int( "LOG", "view_offset" ), 0 );
    EXPECT_STREQ( c.service_string( "LOG", "view0" ), "entry 31" );
    EXPECT_STREQ( c.service_string( "LOG", "view6" ), "entry 25" );
    EXPECT_TRUE( c.console_execute( "log tail 2" ) );
    EXPECT_TRUE( strstr( c.console_output_line( c.console_output_count() - 1 ), "entry 31" ) != nullptr );
    s->log_serial = true;

    pocketos::DriverContext sa( a.get(), "SERIAL" ), sb( b.get(), "SERIAL" );
    pocketos::driver_serial_init( sa );
    pocketos::driver_serial_init( sb );
    pa.serial = 0;
    pb.serial = 0;
    pocketos::service_logging_update( logging );
    EXPECT_EQ( s->log_serial_pending, 23u );
    pocketos::service_logging_update( logging ); // undelivered mailbox must not be overwritten
    EXPECT_EQ( s->log_serial_pending, 23u );
    pocketos::driver_serial_update( sa );
    EXPECT_EQ( pa.serial, 1 );

    // Two OS instances may publish the same sequence without suppressing one.
    sb.push( "tx", PocketOSValue::string( "second" ) );
    sb.push( "tx_seq", PocketOSValue::integer( 1 ) );
    pocketos::driver_serial_update( sb );
    EXPECT_EQ( pb.serial, 1 );
    pocketos::driver_serial_update( sa );
    EXPECT_EQ( pa.serial, 1 );

    for ( int i = 0; i < 23; ++i ) {
        pocketos::service_logging_update( logging );
        pocketos::driver_serial_update( sa );
    }

    EXPECT_EQ( s->log_serial_pending, 0u );
    EXPECT_EQ( pa.serial, 24 );
}

TEST( AppContext_ServiceTypesBoundsAndInstanceStrings ) {
    TestPlatformState pa, pb;
    auto a = make_os( pa ), b = make_os( pb );
    PocketOSAppContext ca( a.get(), "HELLO" ), cb( b.get(), "HELLO" );

    EXPECT_FALSE( ca.service_bool( "TEST", "missing" ) );
    EXPECT_EQ( ca.service_int( "TEST", "missing", -21 ), -21 );
    EXPECT_EQ( ca.service_float( "TEST", "missing", 0.25f ), 0.25f );
    EXPECT_STREQ( ca.service_string( "TEST", "missing", "fallback" ), "fallback" );
    a->state_->service_registry.set( "/TEST/bool", PocketOSValue::boolean( true ), 0 );
    a->state_->service_registry.set( "/TEST/int", PocketOSValue::integer( -42 ), 0 );
    a->state_->service_registry.set( "/TEST/float", PocketOSValue::real( 12.75f ), 0 );
    a->state_->service_registry.set( "/TEST/str", PocketOSValue::string( "Vincent" ), 0 );
    EXPECT_TRUE( ca.service_bool( "TEST", "bool" ) );
    EXPECT_EQ( ca.service_int( "TEST", "bool" ), 1 );
    EXPECT_EQ( ca.service_int( "TEST", "int" ), -42 );
    EXPECT_EQ( ca.service_float( "TEST", "int" ), -42.0f );
    EXPECT_EQ( ca.service_float( "TEST", "float" ), 12.75f );
    EXPECT_EQ( ca.service_int( "TEST", "float" ), 12 );
    EXPECT_EQ( ca.service_int( "TEST", "str", 7 ), 7 );
    EXPECT_STREQ( ca.service_string( "TEST", "str" ), "Vincent" );
    EXPECT_STREQ( ca.service_string( "TEST", "int", "not text" ), "not text" );

    const char* borrowed = ca.service_string( "TEST", "str" );
    b->state_->service_registry.set( "/TEST/str", PocketOSValue::string( "second instance" ), 0 );

    for ( int i = 0; i < 8; ++i )
        EXPECT_STREQ( cb.service_string( "TEST", "str" ), "second instance" );

    EXPECT_STREQ( borrowed, "Vincent" );
    a->state_->service_registry.set( "/TEST/float", PocketOSValue::real( 2147483648.0f ), 0 );
    EXPECT_EQ( ca.service_int( "TEST", "float", 99 ), 99 );
    a->state_->service_registry.set( "/TEST/float", PocketOSValue::real( -2147483648.0f ), 0 );
    EXPECT_EQ( ca.service_int( "TEST", "float", 99 ), INT32_MIN );
    a->state_->service_registry.set( "/TEST/float", PocketOSValue::real( -1.0e30f ), 0 );
    EXPECT_EQ( ca.service_int( "TEST", "float", 99 ), 99 );
    a->state_->service_registry.set( "/TEST/float", PocketOSValue::real( NAN ), 0 );
    EXPECT_EQ( ca.service_int( "TEST", "float", 99 ), 99 );
    a->state_->service_registry.set(
        "/TEST/str", PocketOSValue::string( "1234567890123456789012345678901234567890EXTRA" ), 0 );
    EXPECT_EQ( strlen( ca.service_string( "TEST", "str" ) ), 39u );
    EXPECT_STREQ( ca.service_string( "TEST", "str" ), "123456789012345678901234567890123456789" );
    ca.service_set_string( "TOOLONGSERVICE", "key", "not accepted" );
    EXPECT_STREQ( ca.service_string( "TOOLONGSERVICE", "key", "rejected" ), "rejected" );
    EXPECT_STREQ( ca.service_string( "TEST", "str" ), "123456789012345678901234567890123456789" );
}

TEST( GUI_ListItemLiesOnItsShadowThatShowsBelowAndToTheRight ) {
    // A list item is a rounded box with a bar at its left end. Its shadow is
    // the same box three pixels to the right and down, behind it. Every pixel
    // of the frame is held to that: for an item with room for the rim of its
    // shadow, one that just has that room, one too low for it, a tall one
    // and one in a narrow frame. A pixel lies in a rounded box when it lies
    // in the box and, in a corner, in the circle of that corner.
    TestPlatformState platform;
    auto os = make_os( platform );
    auto& g = os->state_->graphics;
    const auto in_box = []( int px, int py, int x, int y, int w, int h ) {
        constexpr int r = 16;
        if ( px < x || py < y || px >= x + w || py >= y + h ) return false;

        const int cx = px < x + r ? x + r : px > x + w - r - 1 ? x + w - r - 1 : px;
        const int cy = py < y + r ? y + r : py > y + h - r - 1 ? y + h - r - 1 : py;

        return ( px - cx ) * ( px - cx ) + ( py - cy ) * ( py - cy ) <= r * r;
    };
    constexpr uint16_t FRAME = 0x2945;
    const uint16_t item = os->theme_color( pocketos::ThemeBackgroundHigh );
    const uint16_t shadow = pocketos::mix565(
        os->theme_color( pocketos::ThemeBackgroundLow ), os->theme_color( pocketos::ThemeStandardLow ), 18 );
    const uint16_t bar = pocketos::rgb565( 220, 75, 65 );

    EXPECT_TRUE( item != FRAME && shadow != FRAME && shadow != item && bar != item );

    const int cases[][3] = {
        { 368, 448, 74 }, { 368, 448, 43 }, { 368, 448, 40 }, { 368, 448, 120 }, { 68, 200, 74 } };

    for ( const auto& one : cases ) {
        const int W = one[0], H = one[1], row_height = one[2], width = W - 34;
        std::vector<uint16_t> frame( size_t( W ) * H );

        g.attach( frame.data(), frame.size(), W, H );

        PocketOSListViewLayout layout;
        layout.first = 0;
        layout.last = 1;
        layout.top = 40;
        layout.bottom = H;
        layout.row_height = row_height;
        layout.item_count = 2;
        g.clear( FRAME );
        g.begin_frame();
        pocketos::gui_list_item( *os, layout, 1, "", nullptr, nullptr, true );

        const int y = layout.top + row_height, height = row_height - 8;
        std::vector<uint16_t> expected( frame.size(), FRAME );

        for ( int py = 0; py < H; ++py )
            for ( int px = 0; px < W; ++px ) {
                uint16_t& pixel = expected[size_t( py ) * W + px];
                if ( in_box( px, py, 15, y + 3, width, height ) ) pixel = shadow;
                if ( in_box( px, py, 12, y, width, height ) ) pixel = item;
                if ( px >= 12 && px < 16 && py >= y && py < y + height ) pixel = bar;
            }

        EXPECT_TRUE( graphics_test::matches_rgb565(
            frame.data(), frame.size(), W, H, W, expected.data(), expected.size() ) );

        // The damage is the item and its shadow together.
        const auto damage = g.damage();
        EXPECT_TRUE( damage.valid );
        EXPECT_EQ( damage.x, 12 );
        EXPECT_EQ( damage.y, y );
        EXPECT_EQ( damage.w, width + 3 );
        EXPECT_EQ( damage.h, height + 3 );
    }

    g.attach( platform.fb.data(), platform.fb.size(), 368, 448 );
}

TEST( AppContext_ListCallsAndEmptySelectionAreBounded ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSAppContext c( os.get(), "APPMGR" );
    PocketOSListViewState state{};

    os->state_->graphics.begin_frame();

    auto view = c.gui_list_begin( state, "APPS", "TEST", 12, 76 );
    EXPECT_EQ( view.item_count, 12 );
    EXPECT_TRUE( view.first >= 0 && view.last < 12 && view.first <= view.last );

    for ( int i = view.first; i <= view.last; ++i )
        c.gui_list_item( view, i, "ROW", "text", nullptr, false );

    c.gui_list_end( view, state );
    EXPECT_TRUE( os->state_->graphics.damage().valid );

    PocketOSEvent event{};
    event.type = PocketOSEventType::SwipeUp;
    EXPECT_TRUE( c.gui_list_event( state, event, 12 ) );
    EXPECT_EQ( state.selected, 1 );
    view = c.gui_list_begin( state, "EMPTY", "TEST", 0, 76 );
    EXPECT_EQ( view.item_count, 0 );
    EXPECT_EQ( state.selected, 0 );
    EXPECT_EQ( state.scroll, 0.0f );
    c.gui_list_end( view, state );
    EXPECT_FALSE( c.gui_list_event( state, event, 0 ) );
}

TEST( System_VisibleCatalogueResponsiveNavigationAndLegacyIds ) {
    using namespace pocketos_system;
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    const pocketos_launcher::VisibleCatalogue visible(
        static_cast<int>( s->app_count ), [&]( int i ) { return s->apps[i].id; } );

    EXPECT_STREQ( s->apps[visible.at( 1 )].id, "TODO" );
    EXPECT_STREQ( s->apps[visible.at( 2 )].id, "GROVEGUARD" );
    EXPECT_STREQ( s->apps[visible.at( 3 )].id, "SYSTEM" );

    const char* legacy[] = { "CORE", "RAM", "STORAGE", "POWER", "REGISTRY", "LOG", "PERF", "VIDEO", "INPUT",
        "AUDIO", "GYROACCEL", "ORIENTATION", "LEVEL", "AIR", "APPMGR", "HARDWARE", "THEME" };

    for ( const char* id : legacy )
        EXPECT_TRUE( pocketos_launcher::in_system( id ) );

    int hidden = 0;

    for ( size_t i = 1; i < s->app_count; ++i )
        if ( pocketos_launcher::in_system( s->apps[i].id ) ) ++hidden;

    EXPECT_TRUE( hidden >= 14 );
    EXPECT_EQ( visible.count, static_cast<int>( s->app_count ) - hidden );

    for ( int i = 1; i < visible.count; ++i )
        EXPECT_FALSE( pocketos_launcher::in_system( s->apps[visible.at( i )].id ) );

    const int sizes[][2] = {
        { 64, 64 }, { 240, 135 }, { 320, 240 }, { 368, 448 }, { 800, 480 }, { 1280, 720 }, { 1920, 1080 } };

    for ( const auto& size : sizes )
        for ( int rotation = 0; rotation < 2; ++rotation ) {
            const int w = size[rotation], h = size[1 - rotation];
            const Layout l( w, h );

            EXPECT_TRUE( l.body.h > 0 );
            EXPECT_TRUE( l.previous.w > 0 );
            EXPECT_TRUE( l.next.x + l.next.w <= w );
            EXPECT_TRUE( l.previous.y + l.previous.h <= h );
            EXPECT_FALSE( l.previous.contains( l.details.x, l.details.y ) );
            EXPECT_FALSE( l.details.contains( l.next.x, l.next.y ) );

            for ( auto kind : { MeterKind::Battery, MeterKind::Chip, MeterKind::SD } ) {
                const auto m = meter_layout( l.body, kind );
                EXPECT_TRUE( m.shell.w > 0 && m.shell.h > 0 );
                EXPECT_TRUE( m.well.w > 0 && m.well.h > 0 );
                EXPECT_TRUE( m.shell.contains( m.well.x, m.well.y ) );
                EXPECT_TRUE( m.shell.contains( m.well.x + m.well.w - 1, m.well.y + m.well.h - 1 ) );
                EXPECT_TRUE( l.body.contains( m.shell.x, m.shell.y ) );
                EXPECT_TRUE( l.body.contains( m.shell.x + m.shell.w - 1, m.shell.y + m.shell.h - 1 ) );
                EXPECT_FALSE( m.shell.contains( m.label.x, m.label.y ) );
            }
        }

    EXPECT_TRUE( os->app_launch( "SYSTEM" ) );
    s->silk.finish_motion( *os );
    os->set_animations_enabled( false );

    PocketOSAppContext c( os.get(), "SYSTEM" );
    const auto& app = s->apps[s->current_app];
    auto paint = [&] {
        s->graphics.begin_frame();
        app.update( c );

        const auto* pixels = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();
        EXPECT_TRUE( s->graphics.damage().valid );
        return std::vector<uint16_t>( pixels, pixels + c.width() * c.height() );
    };
    const auto first = paint();
    PocketOSEvent e{};

    e.type = PocketOSEventType::SwipeLeft;
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_STREQ( s->apps[s->current_app].id, "SYSTEM" );

    const auto memory = paint();
    EXPECT_TRUE( memory != first );
    e.type = PocketOSEventType::SwipeRight;
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_TRUE( paint() == first );
    e.type = PocketOSEventType::KeyRight;
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_STREQ( s->apps[s->current_app].id, "SYSTEM" );
    EXPECT_TRUE( paint() == memory );
    e.type = PocketOSEventType::KeyActivate;
    pocketos::dispatch_shell_event( *os, e );
    EXPECT_STREQ( s->apps[s->current_app].id, "SYSTEM" ); // Memory stays integrated.
    s->theme_dark = !s->theme_dark;
    EXPECT_TRUE( paint() != memory );
    EXPECT_TRUE( os->app_launch( "REGISTRY" ) );
    EXPECT_TRUE( os->app_launch( "LOG" ) );
    EXPECT_TRUE( os->app_launch( "PERF" ) );
}

TEST( System_ApprovedReferenceFrameAndLiveCorePlate ) {
    using namespace pocketos_system;

    // Hand-specified reference coordinates from the accepted 360x250 sheet.
    constexpr Layout l( 360, 250 );

    EXPECT_EQ( l.header.x, 10 );
    EXPECT_EQ( l.header.y, 8 );
    EXPECT_EQ( l.body.x, 18 );
    EXPECT_EQ( l.body.y, 42 );
    EXPECT_EQ( l.body.w, 324 );
    EXPECT_EQ( l.body.h, 161 );
    EXPECT_EQ( l.previous.x, 10 );
    EXPECT_EQ( l.previous.y, 213 );
    EXPECT_EQ( l.previous.w, 68 );
    EXPECT_EQ( l.next.x, 282 );
    EXPECT_EQ( l.font( 46 ), 46 );

    constexpr Layout hd( 720, 500, 9 );
    EXPECT_EQ( hd.body.x, 45 );
    EXPECT_EQ( hd.body.y, 84 );
    EXPECT_EQ( hd.font( 46 ), 92 );

    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( os->app_launch( "SYSTEM" ) );
    state->silk.finish_motion( *os );

    PocketOSAppContext c( os.get(), "SYSTEM" );
    const auto& app = state->apps[state->current_app];
    std::vector<uint16_t> fb( 360 * 250 + 2, 0xa55a );

    state->graphics.attach( fb.data() + 1, 360 * 250, 360, 250 );
    os->platform_.video_width = 360;
    os->platform_.video_height = 250;
    EXPECT_TRUE( state->service_registry.set( "/SYSINFO/workload_pct", PocketOSValue::real( 27.0f ), 0 ) );

    auto pixel = [&]( int x, int y ) { return fb[1 + y * 360 + x]; };

    for ( bool dark : { false, true } ) {
        state->theme_dark = dark;
        app.init( c );
        state->graphics.begin_frame();
        app.update( c );

        const uint16_t surface = c.theme_color( PocketOSThemeColor::Surface );
        const uint16_t accent = c.theme_color( PocketOSThemeColor::AccentBright );
        const uint16_t background = c.theme_color( PocketOSThemeColor::Background );

        // Approved #2995EE, quantized to RGB565, not an app-derived oracle.
        EXPECT_EQ( accent, 0x2cbd );
        EXPECT_EQ( pixel( 40, 135 ), 0x2cbd );
        EXPECT_EQ( pixel( 300, 135 ), surface );
        EXPECT_EQ( pixel( 94, 194 ), surface );
        EXPECT_EQ( pixel( 99, 180 ), background );
        EXPECT_EQ( pixel( 34, 217 ), surface );
        EXPECT_TRUE( state->service_registry.set( "/SYSINFO/state_bytes", PocketOSValue::integer( 50 ), 0 ) );
        EXPECT_TRUE(
            state->service_registry.set( "/SYSINFO/state_capacity", PocketOSValue::integer( 100 ), 0 ) );
        EXPECT_TRUE( app.event( c, { PocketOSEventType::SwipeLeft } ) );
        state->graphics.begin_frame();
        app.update( c );

        // The approved small plate occupies the centre only, with visible
        // empty and full well immediately outside it.
        EXPECT_EQ( pixel( 152, 93 ), surface );
        EXPECT_EQ( pixel( 152, 110 ), background );
        EXPECT_EQ( pixel( 152, 128 ), 0x2cbd );
        EXPECT_EQ( fb.front(), 0xa55a );
        EXPECT_EQ( fb.back(), 0xa55a );
    }
}

TEST( System_ListTouchScrollAndEdgeHome ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( os->app_launch( "SYSTEM" ) );

    PocketOSAppContext c( os.get(), "SYSTEM" );
    const auto& app = s->apps[s->current_app];

    // Core -> Theme -> Applications (all available on the Foundation profile).
    s->silk.dispatch( *os, { PocketOSEventType::KeyPreviousPage } );
    s->silk.dispatch( *os, { PocketOSEventType::KeyPreviousPage } );
    EXPECT_TRUE( c.service_int( "APPMGR", "count" ) > 7 );

    auto frame = [&] {
        s->graphics.begin_frame();
        app.update( c );

        const auto* p = s->graphics.pixels();
        return std::vector<uint16_t>( p, p + c.width() * c.height() );
    };
    const auto first = frame();
    const int x = c.width() / 2, high = c.height() / 3, low = c.height() * 3 / 4;

    touch_swipe( platform, *os, x, low, x, high );
    EXPECT_STREQ( s->apps[s->current_app].id, "SYSTEM" );
    EXPECT_TRUE( frame() != first );
    touch_swipe( platform, *os, x, high, x, low );
    EXPECT_STREQ( s->apps[s->current_app].id, "SYSTEM" );
    EXPECT_TRUE( frame() == first );
    touch_swipe( platform, *os, x, c.height() - 1, x, high );
    EXPECT_STREQ( s->apps[s->current_app].id, "LAUNCHER" );
}

TEST( System_CatalogueFiltersMissingHardwareWithoutLosingStablePageIdentity ) {
    using namespace pocketos_system;
    Capabilities caps{};
    const auto minimum = catalogue( caps );

    EXPECT_EQ( minimum.count, 2 );
    EXPECT_EQ( minimum.at( 0 ), Page::Core );
    EXPECT_EQ( minimum.at( 1 ), Page::Memory );
    EXPECT_EQ( minimum.index( Page::Power ), -1 );
    caps.power = true;
    caps.storage = true;
    caps.video = true;
    caps.input = true;

    auto partial = catalogue( caps );
    EXPECT_EQ( partial.count, 6 );
    EXPECT_EQ( partial.at( 2 ), Page::Power );
    EXPECT_EQ( partial.at( 3 ), Page::Storage );
    EXPECT_EQ( partial.at( 4 ), Page::Video );
    EXPECT_EQ( partial.at( 5 ), Page::Input );
    EXPECT_EQ( partial.index( Page::Orientation ), -1 );
    EXPECT_EQ( partial.index( Page::Gyroscope ), -1 );
    EXPECT_EQ( partial.index( Page::Accelerometer ), -1 );

    const auto selected = partial.at( 3 );
    caps.audio = true;
    caps.orientation = true;

    const auto expanded = catalogue( caps );
    EXPECT_EQ( expanded.at( expanded.index( selected ) ), Page::Storage );
    EXPECT_EQ( expanded.count, 10 );
    EXPECT_EQ( expanded.at( 7 ), Page::Orientation );
    EXPECT_EQ( expanded.at( 8 ), Page::Gyroscope );
    EXPECT_EQ( expanded.at( 9 ), Page::Accelerometer );
    EXPECT_EQ( expanded.at( -1 ), Page::Core );
    EXPECT_EQ( expanded.at( expanded.count ), Page::Core );
    EXPECT_EQ( fraction_percent( 0, 100 ), 0 );
    EXPECT_EQ( fraction_percent( 1, 2 ), 50 );
    EXPECT_EQ( fraction_percent( 100, 100 ), 100 );
    EXPECT_EQ( fraction_percent( -1, 100 ), -1 );
    EXPECT_EQ( fraction_percent( 101, 100 ), -1 );
    EXPECT_EQ( fraction_percent( 0, 0 ), -1 );
    EXPECT_EQ( fraction_percent( 2147483647, 2147483647 ), 100 );
}

TEST( System_MeterFillHasExactPixelsAtEmptyHalfFullAndClamp ) {
    using namespace pocketos_system;

    // Independent hand-authored complete framebuffer, including margins.
    // 4x4 well is at (1,1) in a 6x6 logical RGB565 screen.
    constexpr uint16_t B = BLACK, G = GREEN;
    constexpr uint16_t empty[36] = { B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B,
        B, B, B, B, B, B, B, B, B, B, B, B };
    constexpr uint16_t half[36] = { B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, G, G, G, G, B, B,
        G, G, G, G, B, B, B, B, B, B, B };
    constexpr uint16_t full[36] = { B, B, B, B, B, B, B, G, G, G, G, B, B, G, G, G, G, B, B, G, G, G, G, B, B,
        G, G, G, G, B, B, B, B, B, B, B };
    PrimitiveFrame<6, 6> f;
    auto draw = [&]( int percentage, const uint16_t( &expected )[36] ) {
        f.reset();

        const auto rect = meter_fill( { 1, 1, 4, 4 }, percentage );
        f.graphics.fill_rect( rect.x, rect.y, rect.w, rect.h, G );
        f.expect( expected );
        if ( percentage <= 0 ) EXPECT_FALSE( f.graphics.damage().valid );
    };

    draw( 0, empty );
    draw( 50, half );
    draw( 100, full );
    draw( -10, empty );
    draw( 130, full );
}

TEST( System_LiveRgb565MeterMatchesIndependentVerticalFillForBothThemes ) {
    using namespace pocketos_system;
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( os->app_launch( "SYSTEM" ) );
    s->silk.finish_motion( *os );

    PocketOSAppContext c( os.get(), "SYSTEM" );
    const auto& app = s->apps[s->current_app];

    // Directly through the production app events and production compositor;
    // no renderer-derived snapshot or regenerated hash oracle.
    const Layout layout( c.width(), c.height() );
    auto service = [&]( const char* path, int value ) {
        EXPECT_TRUE( s->service_registry.set( path, PocketOSValue::integer( value ), 0 ) );
    };
    auto flag = [&]( const char* path, bool value ) {
        EXPECT_TRUE( s->service_registry.set( path, PocketOSValue::boolean( value ), 0 ) );
    };

    service( "/SYSINFO/state_capacity", 100 );
    service( "/STORAGE/total_mb", 100 );
    flag( "/POWER/ready", true );
    flag( "/STORAGE/ready", true );

    for ( const bool dark : { false, true } ) {
        s->theme_dark = dark;
        app.init( c );
        app.update( c );

        for ( auto kind : { MeterKind::Chip, MeterKind::Battery, MeterKind::SD } ) {
            EXPECT_TRUE(
                app.event( c, { PocketOSEventType::SwipeLeft } ) ); // Core -> Memory -> Power -> Storage

            const auto m = meter_layout( layout.body, kind );
            EXPECT_TRUE( m.well.w >= 12 );

            for ( int p : { 0, 30, 50, 100, -1 } ) {
                if ( kind == MeterKind::Chip ) service( "/SYSINFO/state_bytes", p );
                if ( kind == MeterKind::Battery ) service( "/POWER/percent", p );
                if ( kind == MeterKind::SD ) service( "/STORAGE/free_mb", p );
                s->graphics.begin_frame();
                app.update( c );

                const uint16_t surface = c.theme_color( PocketOSThemeColor::Surface );

                // Battery uses green at normal charge, blue follows the
                // active theme for the two other meters.
                const uint16_t accent =
                    kind == MeterKind::Battery ? 0x2488 : c.theme_color( PocketOSThemeColor::AccentBright );

                EXPECT_TRUE( surface != accent );

                const auto* pixels = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();

                // The number label is centered with side padding, so the
                // entire outer well column is an unobstructed exact oracle.
                for ( int y = 0; y < m.well.h; ++y ) {
                    const int fill_rows = m.well.h * ( p < 0 ? 0 : p ) / 100;
                    const uint16_t expected = y >= m.well.h - fill_rows ? accent : surface;
                    EXPECT_EQ( pixels[( m.well.y + y ) * c.width() + m.well.x], expected );
                }
            }
        }
    }
}

TEST( System_AllEnabledViewsRenderAcrossThemesAndTargetProfiles ) {
    using namespace pocketos_system;
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( os->app_launch( "SYSTEM" ) );
    s->silk.finish_motion( *os );

    PocketOSAppContext c( os.get(), "SYSTEM" );
    const auto& app = s->apps[s->current_app];

    for ( const char* path : { "/POWER/ready", "/ORIENT/ready", "/DATETIME/ready", "/STORAGE/ready" } )
        EXPECT_TRUE( s->service_registry.set( path, PocketOSValue::boolean( true ), 0 ) );

    // Fixed illustrative telemetry also makes the optional manual visual
    // review useful. Exported images are not acceptance oracles.
    auto sample = [&]( const char* path, int value ) {
        EXPECT_TRUE( s->service_registry.set( path, PocketOSValue::integer( value ), 0 ) );
    };
    sample( "/SYSINFO/state_bytes", 26624 );
    sample( "/SYSINFO/state_capacity", 65536 );
    sample( "/SYSINFO/framebuffer_bytes", 768000 );
    sample( "/POWER/percent", 76 );
    sample( "/POWER/mv", 3910 );
    sample( "/STORAGE/total_mb", 32000 );
    sample( "/STORAGE/free_mb", 9600 );
    EXPECT_TRUE( s->service_registry.set( "/SYSINFO/workload_pct", PocketOSValue::real( 34.7f ), 0 ) );

    // Full software NULL profile has every System page except the native
    // hardware workstation. The realistic smaller fixtures exercise the
    // production responsive layout independent of platform hardware.
    const int full_pages = static_cast<int>( Page::Count ) - ( POCKET_OS_APP_HARDWARE ? 0 : 1 );
    const int profiles[][2] = { { 240, 135 }, { 135, 240 }, { 368, 448 }, { 800, 480 }, { 720, 1280 } };

    for ( const auto& profile : profiles ) {
        const int w = profile[0], h = profile[1];
        const size_t n = size_t( w ) * h;
        std::vector<uint16_t> guarded( n + 2, 0xa55a );

        s->graphics.attach( guarded.data() + 1, n, w, h );
        os->platform_.video_width = w;
        os->platform_.video_height = h;

        auto paint = [&] {
            s->graphics.begin_frame();
            app.update( c );
            EXPECT_TRUE( s->graphics.damage().valid );
            EXPECT_EQ( guarded.front(), 0xa55a );
            EXPECT_EQ( guarded.back(), 0xa55a );
            EXPECT_TRUE( std::any_of( guarded.begin() + 1, guarded.end() - 1,
                [&]( uint16_t p ) { return p != c.theme_color( PocketOSThemeColor::Background ); } ) );

            uint64_t hash = 1469598103934665603ull;

            for ( size_t i = 1; i <= n; ++i ) {
                hash ^= guarded[i];
                hash *= 1099511628211ull;
            }

            return hash;
        };

        // Optional host-only visual inspection output, never written in a
        // normal run. The caller creates the directory; output is not checked
        // in, and no subsequent assertion is derived from these captures.
        const char* directory = getenv( "POCKETOS_TEST_SYSTEM_SNAPSHOT_DIR" );
        auto capture = [&]( int page, bool dark ) {
            if ( !directory || !*directory || ( w != 800 && w != 720 ) ) return;

            char name[512];
            const int length = snprintf( name, sizeof( name ), "%s/system-%dx%d-%s-%d.ppm", directory, w, h,
                dark ? "dark" : "light", page );

            EXPECT_TRUE( length > 0 && size_t( length ) < sizeof( name ) );
            if ( length < 0 || size_t( length ) >= sizeof( name ) ) return;

            FILE* f = fopen( name, "wb" );
            EXPECT_TRUE( f != nullptr );
            if ( !f ) return;
            fprintf( f, "P6\n%d %d\n255\n", w, h );

            std::vector<uint8_t> rgb( n * 3 );

            for ( size_t i = 0; i < n; ++i ) {
                const auto p = guarded[i + 1];
                rgb[i * 3] = uint8_t( ( ( p >> 11 ) & 31u ) * 255u / 31u );
                rgb[i * 3 + 1] = uint8_t( ( ( p >> 5 ) & 63u ) * 255u / 63u );
                rgb[i * 3 + 2] = uint8_t( ( p & 31u ) * 255u / 31u );
            }

            EXPECT_EQ( fwrite( rgb.data(), 1, rgb.size(), f ), rgb.size() );
            EXPECT_EQ( fclose( f ), 0 );
        };

        for ( bool dark : { false, true } ) {
            s->theme_dark = dark;
            app.init( c );

            const auto first = paint();
            capture( 0, dark );

            std::vector<uint64_t> seen{ first };

            for ( int i = 1; i < full_pages; ++i ) {
                EXPECT_TRUE( app.event( c, { PocketOSEventType::SwipeLeft } ) );

                const auto page = paint();
                capture( i, dark );
                EXPECT_TRUE( std::find( seen.begin(), seen.end(), page ) == seen.end() );
                seen.push_back( page );
            }

            EXPECT_TRUE( app.event( c, { PocketOSEventType::SwipeLeft } ) );
            EXPECT_EQ( paint(), first ); // complete circular catalogue, no extra/missing page
        }
    }

    // Runtime sensor readiness, unlike absent SD media, removes whole pages.
    os->platform_.video_width = 368;
    os->platform_.video_height = 448;
    s->graphics.attach( platform.fb.data(), platform.fb.size(), 368, 448 );

    for ( const char* path : { "/POWER/ready", "/ORIENT/ready", "/DATETIME/ready", "/STORAGE/ready" } )
        EXPECT_TRUE( s->service_registry.set( path, PocketOSValue::boolean( false ), 0 ) );

    app.init( c );
    app.update( c );

    // Inspect the carousel length by its traversal, without touching private
    // state: five absent pages (Power, Orientation, both axes, RTC).
    const auto* pixels = static_cast<const pocketos::Graphics&>( s->graphics ).pixels();
    std::vector<uint16_t> core( pixels, pixels + 368 * 448 );

    for ( int i = 1; i < full_pages - 5; ++i ) {
        EXPECT_TRUE( app.event( c, { PocketOSEventType::SwipeLeft } ) );
        app.update( c );
        EXPECT_FALSE( std::equal( core.begin(), core.end(), pixels ) );
    }

    EXPECT_TRUE( app.event( c, { PocketOSEventType::SwipeLeft } ) );
    app.update( c );
    EXPECT_TRUE( std::equal( core.begin(), core.end(), pixels ) );
}

TEST( DiagnosticApps_IsolateScanCalibrationAndThemePicker ) {
    TestPlatformState first, second;
    auto a = make_os( first ), b = make_os( second );

    // Use the real app callbacks on two independent OS instances. An AIR scan
    // must not be completed (or consumed) by an idle instance's update.
    EXPECT_TRUE( a->app_launch( "AIR" ) );
    EXPECT_TRUE( b->app_launch( "AIR" ) );

    PocketOSAppContext air_a( a.get(), "AIR" ), air_b( b.get(), "AIR" );
    auto& air = a->state_->apps[a->state_->current_app];

    air.quick_actions[0].invoke( air_a );
    b->state_->service_registry.set( "/NETWORK/scanning", PocketOSValue::boolean( false ), 0 );
    air.update( air_b );
    EXPECT_FALSE( b->state_->silk.view().alert_active );
    a->state_->service_registry.set( "/NETWORK/scanning", PocketOSValue::boolean( false ), 0 );
    air.update( air_a );
    EXPECT_TRUE( a->state_->silk.view().alert_active );
    EXPECT_STREQ( a->state_->silk.view().alert_title, "WiFi scan complete" );

    // Calibration must affect only the instance whose ZERO action ran.
    EXPECT_TRUE( a->app_launch( "LEVEL" ) );
    EXPECT_TRUE( b->app_launch( "LEVEL" ) );

    PocketOSAppContext level_a( a.get(), "LEVEL" ), level_b( b.get(), "LEVEL" );
    a->state_->service_registry.set( "/ORIENT/roll", PocketOSValue::real( 12.5f ), 0 );
    b->state_->service_registry.set( "/ORIENT/roll", PocketOSValue::real( 12.5f ), 0 );

    auto& level = a->state_->apps[a->state_->current_app];
    level.update( level_b );

    const auto uncalibrated = second.fb;
    level.quick_actions[0].invoke( level_a );
    level.update( level_b );
    EXPECT_TRUE( second.fb == uncalibrated );
    level.update( level_a );
    EXPECT_FALSE( first.fb == uncalibrated );

    // Opening the colour picker in one instance must not intercept taps on
    // the other instance's ordinary theme selection screen.
    EXPECT_TRUE( a->app_launch( "THEME" ) );
    EXPECT_TRUE( b->app_launch( "THEME" ) );

    auto& theme = a->state_->apps[a->state_->current_app];
    PocketOSAppContext theme_a( a.get(), "THEME" ), theme_b( b.get(), "THEME" );
    PocketOSEvent tap{};

    tap.type = PocketOSEventType::Tap;
    tap.x = 58;
    tap.y = 220;
    EXPECT_TRUE( theme.event( theme_a, tap ) );
    tap.x = 75;
    tap.y = 100;
    EXPECT_TRUE( theme.event( theme_b, tap ) );
    EXPECT_FALSE( theme.event( theme_a, tap ) );
    tap.x = theme_a.width() / 2;
    tap.y = theme_a.height() - 40;
    EXPECT_TRUE( theme.event( theme_a, tap ) );
    EXPECT_TRUE( theme.event( theme_a, PocketOSEvent{ PocketOSEventType::Tap, 75, 100 } ) );
}

TEST( Registry_SchemaProjectionAndEditorSafety ) {
    using namespace pocketos_registry;
    TestPlatformState st;
    auto os = make_os( st );
    auto* state = os->state_;
    PocketOSAppContext c( os.get(), "SYSTEM" );

    for ( int i = 0; i < 75; ++i ) {
        st.ms += 20;
        st.us = st.ms * 1000;
        os->loop();
    }

    auto& registry = state->service_registry;
    const size_t initial = registry.size();

    EXPECT_FALSE( os->app_service_set_checked( "VIDEO", "brighntess", PocketOSValue::integer( 77 ) ) );
    EXPECT_FALSE( os->app_service_set_checked( "VIDEO", "fps", PocketOSValue::real( 7 ) ) );
    EXPECT_FALSE( os->app_service_set_checked( "AUDIO", "volume", PocketOSValue::string( "60" ) ) );
    EXPECT_FALSE( os->app_service_set_checked( "AUDIO", "volume", PocketOSValue::integer( 101 ) ) );
    EXPECT_FALSE( os->app_service_set_checked( "VIDEO", "orientation", PocketOSValue::integer( 45 ) ) );
    EXPECT_EQ( registry.size(), initial );
    EXPECT_TRUE( os->app_service_set_checked( "AUDIO", "volume", PocketOSValue::integer( 65 ) ) );
    EXPECT_EQ( c.service_int( "AUDIO", "volume" ), 65 );
    EXPECT_TRUE( os->app_service_set_checked( "SYSINFO", "target_fps", PocketOSValue::integer( 35 ) ) );
    EXPECT_EQ( os->target_fps(), 35 );
    EXPECT_TRUE( os->app_service_set_checked( "SYSINFO", "animations", PocketOSValue::boolean( false ) ) );
    EXPECT_FALSE( os->animations_enabled() );
    pocketos::publish_core_bridge( *os );
    EXPECT_EQ( c.service_int( "SYSINFO", "target_fps" ), 35 );
    EXPECT_TRUE( c.service_int( "SYSINFO", "registry_rejected" ) >= 5 );
    EXPECT_EQ( c.registry_count(),
        state->core_registry.size() + state->driver_registry.size() + registry.size() +
            state->app_registry.size() );
    EXPECT_EQ( static_cast<size_t>( c.service_int( "SYSREG", "count" ) ), c.registry_count() );
    EXPECT_EQ( registry.size(), initial );
    c.service_set_int( "SYSREG", "view_start", 0 );
    EXPECT_STREQ( c.service_string( "SYSREG", "row0_group" ), "CORE" );
    EXPECT_STREQ( c.service_string( "SYSREG", "row0_path" ), "/version" );
    EXPECT_FALSE( registry.get_int( "/SYSREG/count" ) );

    PocketOSRegistryRow r{};
    bool driver = false, service = false;

    for ( size_t i = 0; i < c.registry_count(); ++i ) {
        EXPECT_TRUE( c.registry_read( i, r ) );
        if ( strcmp( r.path, "/VIDEO/brightness" ) != 0 ) continue;

        if ( r.layer == PocketOSRegistryLayer::Drivers ) {
            driver = true;
            EXPECT_FALSE( c.registry_write( r, PocketOSValue::integer( 70 ) ) );
        }

        if ( r.layer == PocketOSRegistryLayer::Services ) {
            service = true;
            EXPECT_TRUE( c.registry_write( r, PocketOSValue::integer( 70 ) ) );
        }
    }

    EXPECT_TRUE( driver && service );
    EXPECT_EQ( c.service_int( "VIDEO", "brightness" ), 70 );
    EXPECT_FALSE( c.registry_read( c.registry_count(), r ) );
    EXPECT_EQ( registry.size(), initial );
    EXPECT_TRUE( c.service_int( "VIDEO", "width" ) > 0 );
    EXPECT_TRUE( c.service_int( "VIDEO", "height" ) > 0 );
    EXPECT_TRUE( registry.size() + 32u < POCKETOS_SERVICE_REGISTRY_CAPACITY );

    // Each enabled UI-editable schema key must be published with its declared type.
    for ( const auto& spec : controls )
        if ( spec.enabled && spec.editable ) {
            PocketOSValue v{};
            EXPECT_TRUE( c.service_read( spec.service, spec.key, v ) );
            EXPECT_EQ( v.type, spec.type );
        }
}

TEST( ContractRegistry_SensorReadinessAndSIUnits ) {
    TestPlatformState st;
    auto os = make_os( st );
    auto& hw = os->state_->hw;

    hw.imu_ready = true;
    hw.rtc_ready = true;
    hw.power_ready = true;
    hw.accel_x = 0.5f;
    hw.accel_y = -0.25f;
    hw.accel_z = 1.0f;
    hw.rtc_year = 2024;
    hw.rtc_month = 2;
    hw.rtc_day = 29;

    pocketos::DriverContext driver( os.get(), "SENSORS" );
    pocketos::ServiceContext orient( os.get(), "ORIENT" ), date( os.get(), "DATETIME" );

    pocketos::driver_sensors_update( driver );
    pocketos::service_orientation_update( orient );
    pocketos::service_datetime_update( date );

    PocketOSAppContext c( os.get(), "HELLO" );
    EXPECT_TRUE( c.service_bool( "ORIENT", "ready" ) );
    EXPECT_TRUE( c.service_bool( "DATETIME", "calendar_ready" ) );
    EXPECT_TRUE( fabsf( c.service_float( "ORIENT", "ax_mps2" ) -
                     c.service_float( "ORIENT", "ax" ) * 9.80665f ) < 0.0001f );
    EXPECT_TRUE( fabsf( c.service_float( "ORIENT", "ay_mps2" ) -
                     c.service_float( "ORIENT", "ay" ) * 9.80665f ) < 0.0001f );
    EXPECT_TRUE( fabsf( c.service_float( "ORIENT", "az_mps2" ) - 9.80665f ) < 0.0001f );
    EXPECT_FALSE( os->app_service_set_checked( "ORIENT", "az_mps2", PocketOSValue::real( 12.0f ) ) );
    hw.rtc_ready = false;
    hw.power_ready = false;
    hw.imu_ready = false;
    pocketos::driver_sensors_update( driver );
    pocketos::service_orientation_update( orient );
    pocketos::service_datetime_update( date );
    EXPECT_FALSE( os->state_->driver_registry.get_bool( "/SENSORS/rtc_ready", true ) );
    EXPECT_FALSE( os->state_->driver_registry.get_bool( "/SENSORS/power_ready", true ) );
    EXPECT_FALSE( c.service_bool( "ORIENT", "ready", true ) );
    EXPECT_FALSE( c.service_bool( "DATETIME", "calendar_ready", true ) );

    // Legacy values may retain a sample when readiness is false; no new
    // SI sample is invented on a disconnected sensor.
    EXPECT_TRUE( fabsf( c.service_float( "ORIENT", "az_mps2" ) - 9.80665f ) < 0.0001f );
}
#if POCKET_OS_SERVICE_NETWORK
TEST( ContractRegistry_ConnectionStateIsNotDriverReadiness ) {
    namespace hw = pocketos_peripheral;

    struct ProviderFixture {
        hw::Snapshot snapshot{};
        bool fail = false;
    } provider;
    TestPlatformState st;
    auto os = make_os( st );
    PocketOSAppContext c( os.get(), "HELLO" );

    EXPECT_TRUE( c.service_bool( "NETWORK", "ready" ) );
    EXPECT_FALSE( c.service_bool( "NETWORK", "connection_known", true ) );
    EXPECT_FALSE( c.service_bool( "NETWORK", "connected", true ) );
    EXPECT_STREQ( c.service_string( "NETWORK", "ip_address", "missing" ), "" );
    os->state_->peripherals = { hw::Version, &provider,
        []( void* user, const hw::Request& r ) {
            const auto& d = *static_cast<ProviderFixture*>( user );
            if ( d.fail || r.op != hw::Op::Snapshot ) return hw::Result{ hw::Status::NotReady, 0 };
            return hw::output( r, d.snapshot );
        },
        nullptr };

    const auto refresh = [&]() {
        st.ms += 250;
        pocketos::publish_core_bridge( *os );
    };
    provider.snapshot.available = hw::Wifi;
    provider.snapshot.ready = hw::Wifi;
    provider.snapshot.wifi_online = 1;
    snprintf( provider.snapshot.ip, sizeof( provider.snapshot.ip ), "192.0.2.1" );
    refresh();
    EXPECT_TRUE( c.service_bool( "NETWORK", "connection_known" ) );
    EXPECT_TRUE( c.service_bool( "NETWORK", "connected" ) );
    EXPECT_STREQ( c.service_string( "NETWORK", "ip_address" ), "192.0.2.1" );
    EXPECT_FALSE( os->app_service_set_checked( "NETWORK", "connected", PocketOSValue::boolean( false ) ) );
    provider.snapshot.wifi_online = 0;
    refresh();
    EXPECT_TRUE( c.service_bool( "NETWORK", "connection_known" ) );
    EXPECT_FALSE( c.service_bool( "NETWORK", "connected" ) );
    EXPECT_STREQ( c.service_string( "NETWORK", "ip_address" ), "" );
    provider.fail = true;
    refresh();
    EXPECT_FALSE( c.service_bool( "NETWORK", "connection_known", true ) );
    EXPECT_FALSE( c.service_bool( "NETWORK", "connected", true ) );
    EXPECT_STREQ( c.service_string( "NETWORK", "ip_address" ), "" );
    os->state_->peripherals = {};
}
#endif
TEST( ContractTimer_Exact64BitProviderOrExplicitCapabilityMissing ) {
    TestPlatformState st;
    auto os = make_os( st );
    PocketOSAppContext c( os.get(), "HELLO" );
    uint64_t value = 123;

    EXPECT_FALSE( c.micros64( value ) );
    EXPECT_EQ( value, 0u );
    EXPECT_FALSE( c.millis64( value ) );
    EXPECT_EQ( value, 0u );

    const auto a = pocket_os_application_abi( *os, "HELLO" );
    EXPECT_EQ( a.system->micros64( a.handle, &value ), POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( a.system->millis64( a.handle, &value ), POCKETOS_ABI_CAPABILITY_MISSING );
    os->platform_.monotonic_micros = []( void* ) -> uint64_t { return 0x100000005123ull; };
    EXPECT_TRUE( c.micros64( value ) );
    EXPECT_EQ( value, 0x100000005123ull );
    EXPECT_TRUE( c.millis64( value ) );
    EXPECT_EQ( value, 0x100000005123ull / 1000u );
    EXPECT_TRUE( value > UINT32_MAX );
    EXPECT_EQ( a.system->micros64( nullptr, &value ), POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ( value, 0u );
    EXPECT_EQ( a.system->millis64( a.handle, nullptr ), POCKETOS_ABI_INVALID_ARGUMENT );

    // The existing 32-bit callbacks and public timing semantics are unchanged.
    EXPECT_EQ( c.micros(), st.us );
    EXPECT_EQ( c.millis(), st.ms );
}

TEST( ApplicationABI_CanonicalRegistryValueAndNames ) {
    TestPlatformState st;
    auto os = make_os( st );
    auto a = pocket_os_application_abi( *os, "HELLO" );
    PocketOSAbiValue value{};

    value.struct_size = sizeof( value );
    value.type = POCKETOS_ABI_VALUE_BOOL;
    value.int_value = 2;
    EXPECT_EQ(
        a.services->set( a.handle, "SYSINFO", 7, "animations", 10, &value ), POCKETOS_ABI_INVALID_ARGUMENT );
    value.int_value = 0;
    EXPECT_EQ( a.services->set( a.handle, "SYSINFO", 7, "animations", 10, &value ), POCKETOS_ABI_OK );
    EXPECT_FALSE( os->animations_enabled() );

    const char key_with_nul[] = { 'a', 'n', 'i', 'm', 'a', 't', 'i', 'o', 'n', 's', 0, 'x' };
    EXPECT_EQ( a.services->set( a.handle, "SYSINFO", 7, key_with_nul, sizeof( key_with_nul ), &value ),
        POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ( a.services->get( a.handle, "SYSINFO", 7, key_with_nul, sizeof( key_with_nul ), &value ),
        POCKETOS_ABI_INVALID_ARGUMENT );
    value.type = POCKETOS_ABI_VALUE_STRING;
    value.int_value = 12345;
    value.float_value = 1.0f;
    memset( value.string_value, 'x', sizeof( value.string_value ) );
    EXPECT_EQ( a.services->get( a.handle, "SYSINFO", 7, "animations", 10, &value ), POCKETOS_ABI_OK );
    EXPECT_EQ( value.type, POCKETOS_ABI_VALUE_BOOL );
    EXPECT_EQ( value.int_value, 0 );
    EXPECT_EQ( value.float_value, 0.0f );
    EXPECT_EQ( value.string_value[0], 0 );
    EXPECT_EQ( a.services->get( a.handle, "SYSINFO", 7, "missing", 7, &value ), POCKETOS_ABI_NOT_FOUND );
    EXPECT_EQ( value.type, POCKETOS_ABI_VALUE_EMPTY );
}

TEST( Registry_EditorDraftCancelApplyAndReadOnly ) {
    using namespace pocketos_registry_ui;
    TestPlatformState st;
    auto os = make_os( st );
    PocketOSAppContext c( os.get(), "SYSTEM" );
    PocketOSRegistryRow r{};
    const auto* spec = pocketos_registry::find( "AUDIO", "volume" );

    EXPECT_TRUE( spec && control_row( c, *spec, r ) );

    Editor e{};
    EXPECT_TRUE( begin( e, r ) );

    const int original = c.service_int( "AUDIO", "volume" );
    adjust( e, -1 );
    EXPECT_EQ( c.service_int( "AUDIO", "volume" ), original );

    Layout l( c.width(), c.height() );
    EXPECT_TRUE( edit_event( c, l, e,
        { PocketOSEventType::Tap, static_cast<int16_t>( l.previous.x + 1 ),
            static_cast<int16_t>( l.previous.y + 1 ) } ) );
    EXPECT_EQ( e.spec, -1 );
    EXPECT_EQ( c.service_int( "AUDIO", "volume" ), original );
    EXPECT_TRUE( begin( e, r ) );
    adjust( e, -1 );
    EXPECT_TRUE( save( c, e ) );
    EXPECT_EQ( c.service_int( "AUDIO", "volume" ), original - 5 );
    r.layer = PocketOSRegistryLayer::Drivers;
    EXPECT_FALSE( begin( e, r ) );
}

TEST( Registry_RejectionsAreObservableAndDoNotTruncate ) {
    pocketos::FixedRegistry<1> registry;
    char long_path[100];

    memset( long_path, 'x', sizeof( long_path ) );
    long_path[99] = 0;
    EXPECT_FALSE( registry.set( long_path, PocketOSValue::integer( 1 ), 0 ) );
    EXPECT_TRUE( registry.set( "/valid", PocketOSValue::integer( 2 ), 0 ) );
    EXPECT_FALSE( registry.set( "/full", PocketOSValue::integer( 3 ), 0 ) );
    EXPECT_EQ( registry.rejected_writes(), 2u );
    EXPECT_EQ( registry.size(), 1u );

    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    for ( int i = 0; i < 1000 &&
          s->service_registry.set(
              ( "/TEST/fill" + std::to_string( i ) ).c_str(), PocketOSValue::integer( i ), 0 );
          ++i ) {
    }

    EXPECT_FALSE( os->app_service_set_checked( "THEME", "one_more", PocketOSValue::integer( 5 ) ) );
    pocketos::publish_core_bridge( *os );
    EXPECT_TRUE( s->service_registry.get_int( "/SYSINFO/registry_rejected" ) > 0 );

    auto abi = pocket_os_application_abi( *os, "HELLO" );
    PocketOSAbiValue value{};

    value.struct_size = sizeof( value );
    value.type = POCKETOS_ABI_VALUE_INT;
    value.int_value = 1;
    EXPECT_EQ(
        abi.services->set( abi.handle, "THEME", 5, "another", 7, &value ), POCKETOS_ABI_BACKEND_FAILURE );
}

TEST( HelloButton_PostsFiveSecondNotificationBelowQuickActions ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "HELLO" ) );
    state->silk.finish_motion( *os );

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 184;
    tap.y = 274;
    pocketos::dispatch_shell_event( *os, tap );
    EXPECT_TRUE( state->silk.view().alert_active );
    EXPECT_EQ( state->silk.view().alert_duration, 5000u );
    EXPECT_STREQ( state->silk.view().alert_message, "Hello World!" );

    PocketOSEvent down;
    down.type = PocketOSEventType::SwipeDown;
    down.y = 280;
    down.dy = 268;
    pocketos::dispatch_shell_event( *os, down );
    EXPECT_TRUE( state->silk.view().quick_actions_open );
    state->graphics.begin_frame();
    pocketos::render_shell_overlay( *os );
    EXPECT_TRUE( state->graphics.damage().valid );

    platform.ms += 5001;
    state->graphics.begin_frame();
    pocketos::render_shell_overlay( *os );
    EXPECT_FALSE( state->silk.view().alert_active );
}

TEST( CoreQuickAction_RestartsThroughPlatform ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    PocketOSEvent event;

    event.type = PocketOSEventType::SwipeDown;
    event.y = 280;
    event.dy = 268;
    pocketos::dispatch_shell_event( *os, event );
    platform.ms += 240;
    event.type = PocketOSEventType::Tap;
    event.x = os->state_->graphics.width() / 2;
    event.y = os->state_->graphics.height() - 20;
    pocketos::dispatch_shell_event( *os, event );
    EXPECT_EQ( platform.restarts, 1 );
}

TEST( AnimationApp_OffersDirectSmoothAndNoneMotion ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "ANIMATION" ) );
    state->silk.finish_motion( *os );
    platform.ms += 240;
    pocketos::update_animations( *os );

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 184;
    tap.y = 362;
    pocketos::dispatch_shell_event( *os, tap );

    pocketos::Animation* motion = nullptr;

    for ( auto& animation : state->animation_slots ) {
        if ( animation.active ) motion = &animation;
    }

    EXPECT_TRUE( motion != nullptr );
    EXPECT_EQ( motion ? motion->duration_ms : 0u, 900u );

    platform.ms += 225;
    pocketos::update_animations( *os );
    EXPECT_EQ( motion ? static_cast<int>( *motion->property * 100.0f ) : 0, 25 );

    const auto& crown = pocket_os_crown_image();
    const auto* crown_pixels = static_cast<const uint16_t*>( crown.surface->data );
    const uint16_t crown_center = crown_pixels[32 * 64 + 32];
    PocketOSAppContext context( os.get(), "ANIMATION" );

    state->graphics.begin_frame();
    state->apps[state->current_app].update( context );

    const int direct_x = 32 + static_cast<int>( 240.0f * 0.25f );
    EXPECT_EQ( state->graphics.pixels()[140 * 368 + direct_x + 32], crown_center );

    tap.x = 184;
    tap.y = 274;
    pocketos::dispatch_shell_event( *os, tap );
    tap.y = 362;
    pocketos::dispatch_shell_event( *os, tap );
    motion = nullptr;

    for ( auto& animation : state->animation_slots ) {
        if ( animation.active ) motion = &animation;
    }

    platform.ms += 225;
    pocketos::update_animations( *os );
    state->graphics.begin_frame();
    state->apps[state->current_app].update( context );

    const float smooth_quarter = 0.25f * 0.25f * ( 3.0f - 0.5f );
    const int smooth_x = 32 + static_cast<int>( 240.0f * smooth_quarter );

    EXPECT_EQ( state->graphics.pixels()[140 * 368 + smooth_x + 32], crown_center );
    EXPECT_TRUE( smooth_x < direct_x );

    tap.x = 290;
    tap.y = 274;
    pocketos::dispatch_shell_event( *os, tap );
    tap.x = 184;
    tap.y = 362;
    pocketos::dispatch_shell_event( *os, tap );

    for ( const auto& animation : state->animation_slots ) {
        EXPECT_FALSE( animation.active );
    }

    state->graphics.begin_frame();
    state->apps[state->current_app].update( context );

    const int right_x = 272;
    EXPECT_EQ( state->graphics.pixels()[140 * 368 + right_x + 32], crown_center );
}


// Batch 8: RC1 tests/pocket_os_services.cpp and pocket_os_motion.cpp.
TEST( Services_StorageSpaceTelemetryNeverInventsFreeCapacity ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    pocketos::DriverContext driver( os.get(), "STORAGE" );
    pocketos::ServiceContext storage( os.get(), "STORAGE" );
    PocketOSAppContext c( os.get(), "SYSTEM" );
    auto refresh = [&] {
        pocketos::driver_storage_update( driver );
        pocketos::service_storage_update( storage );
    };

    s->hw.storage_ready = true;
    s->hw.storage_mb = 1000;
    s->hw.storage_total_mb = 1000;
    s->hw.storage_free_mb = 300;
    refresh();
    EXPECT_TRUE( c.service_bool( "STORAGE", "ready" ) );
    EXPECT_EQ( c.service_int( "STORAGE", "mb" ), 1000 );
    EXPECT_EQ( c.service_int( "STORAGE", "total_mb" ), 1000 );
    EXPECT_EQ( c.service_int( "STORAGE", "free_mb" ), 300 );
    s->hw.storage_free_mb = 0;
    refresh();
    EXPECT_EQ( c.service_int( "STORAGE", "free_mb" ), 0 );
    s->hw.storage_free_mb = 1001;
    refresh();
    EXPECT_EQ( c.service_int( "STORAGE", "free_mb" ), -1 );
    s->hw.storage_free_mb = -1;
    refresh();
    EXPECT_EQ( c.service_int( "STORAGE", "free_mb" ), -1 );
    s->hw.storage_free_mb = 300;
    s->hw.storage_ready = false;
    refresh();
    EXPECT_FALSE( c.service_bool( "STORAGE", "ready" ) );
    EXPECT_EQ( c.service_int( "STORAGE", "total_mb" ), -1 );
    EXPECT_EQ( c.service_int( "STORAGE", "free_mb" ), -1 );
    EXPECT_EQ( pocket_os_storage_mib( 0 ), 0 );
    EXPECT_EQ( pocket_os_storage_mib( 1048575 ), 0 );
    EXPECT_EQ( pocket_os_storage_mib( 1048576 ), 1 );
    EXPECT_EQ( pocket_os_storage_mib( uint64_t( 2147483648 ) * 1048576 ), -1 );
}

TEST( Services_DateTimeOrientationPower ) {
    TestPlatformState st;
    auto os = make_os( st );
    auto* s = os->state_;

    s->driver_registry.set( "/SENSORS/hour", PocketOSValue::integer( 12 ), 0 );
    s->driver_registry.set( "/SENSORS/minute", PocketOSValue::integer( 34 ), 0 );
    s->driver_registry.set( "/SENSORS/second", PocketOSValue::integer( 56 ), 0 );
    s->driver_registry.set( "/SENSORS/ax", PocketOSValue::real( 0 ), 0 );
    s->driver_registry.set( "/SENSORS/ay", PocketOSValue::real( 0 ), 0 );
    s->driver_registry.set( "/SENSORS/az", PocketOSValue::real( 1 ), 0 );
    s->driver_registry.set( "/SENSORS/percent", PocketOSValue::integer( 88 ), 0 );

    pocketos::ServiceContext dt( os.get(), "DATETIME" );
    pocketos::service_datetime_update( dt );

    PocketOSValue v;
    EXPECT_TRUE( os->app_service_get( "DATETIME", "hhmm", v ) );
    EXPECT_STREQ( v.s, "12:34" );

    pocketos::ServiceContext orc( os.get(), "ORIENT" );
    pocketos::service_orientation_update( orc );
    EXPECT_TRUE( os->app_service_get( "ORIENT", "roll", v ) );
    EXPECT_EQ( (int)v.f, 0 );

    pocketos::ServiceContext pw( os.get(), "POWER" );
    pocketos::service_power_update( pw );
    EXPECT_TRUE( os->app_service_get( "POWER", "percent", v ) );
    EXPECT_EQ( v.i, 88 );
}

TEST( InputService_PropagatesTouchAndGenericButtons ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    state->hw.touch_ready = true;
    state->hw.buttons_ready = true;
    state->hw.touching = true;
    state->hw.touch_x = 123;
    state->hw.touch_y = 234;
    state->hw.button_press_count[0] = 2;
    state->hw.button_press_count[3] = 5;
    os->platform_.button_count = 4;

    pocketos::DriverContext driver( os.get(), "INPUT" );
    pocketos::driver_input_update( driver );

    pocketos::ServiceContext service( os.get(), "INPUT" );
    pocketos::service_input_update( service );
    EXPECT_TRUE( state->service_registry.get_bool( "/INPUT/touching" ) );
    EXPECT_EQ( state->service_registry.get_int( "/INPUT/x" ), 123 );
    EXPECT_EQ( state->service_registry.get_int( "/INPUT/y" ), 234 );
    EXPECT_EQ( state->service_registry.get_int( "/INPUT/button_count" ), 4 );
    EXPECT_EQ( state->service_registry.get_int( "/INPUT/total_presses" ), 7 );
}

TEST( Sensors_PublishesRawGyroscopeAndAccelerometer ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    state->hw.accel_x = 0.25f;
    state->hw.accel_y = -0.5f;
    state->hw.accel_z = 0.75f;
    state->hw.gyro_x = 12.5f;
    state->hw.gyro_y = -25.0f;
    state->hw.gyro_z = 50.0f;

    pocketos::DriverContext driver( os.get(), "SENSORS" );
    pocketos::driver_sensors_update( driver );
    EXPECT_EQ( static_cast<int>( state->driver_registry.get_float( "/SENSORS/ax" ) * 100.0f ), 25 );
    EXPECT_EQ( static_cast<int>( state->driver_registry.get_float( "/SENSORS/gy" ) * 10.0f ), -250 );
    EXPECT_EQ( static_cast<int>( state->driver_registry.get_float( "/SENSORS/gz" ) ), 50 );
}

TEST( Orientation_ExposesRawMotionAndLocksClassifiedMode ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;
    pocketos::ServiceContext orientation( os.get(), "ORIENT" );

    state->driver_registry.set( "/SENSORS/ax", PocketOSValue::real( 0.9f ), 0 );
    state->driver_registry.set( "/SENSORS/ay", PocketOSValue::real( 0.1f ), 0 );
    state->driver_registry.set( "/SENSORS/az", PocketOSValue::real( 0.4f ), 0 );
    state->driver_registry.set( "/SENSORS/gx", PocketOSValue::real( 11.0f ), 0 );
    state->driver_registry.set( "/SENSORS/gy", PocketOSValue::real( 22.0f ), 0 );
    state->driver_registry.set( "/SENSORS/gz", PocketOSValue::real( 33.0f ), 0 );
    pocketos::service_orientation_update( orientation );
    EXPECT_TRUE( state->service_registry.get_bool( "/ORIENT/landscape" ) );
    EXPECT_STREQ( state->service_registry.get_string( "/ORIENT/mode" ), "LANDSCAPE" );
    EXPECT_STREQ( state->service_registry.get_string( "/ORIENT/detail" ), "LANDSCAPE RIGHT" );
    EXPECT_EQ( state->service_registry.get_int( "/ORIENT/rotation" ), 90 );
    EXPECT_EQ( state->service_registry.get_int( "/VIDEO/orientation" ), 90 );
    EXPECT_EQ( static_cast<int>( state->service_registry.get_float( "/ORIENT/gy" ) ), 22 );
    os->app_service_set( "ORIENT", "locked", PocketOSValue::boolean( true ) );
    state->driver_registry.set( "/SENSORS/ax", PocketOSValue::real( 0.1f ), 0 );
    state->driver_registry.set( "/SENSORS/ay", PocketOSValue::real( 0.9f ), 0 );
    pocketos::service_orientation_update( orientation );
    EXPECT_TRUE( state->service_registry.get_bool( "/ORIENT/locked" ) );
    EXPECT_TRUE( state->service_registry.get_bool( "/ORIENT/landscape" ) );
    EXPECT_EQ( state->service_registry.get_int( "/ORIENT/rotation" ), 90 );
    os->app_service_set( "ORIENT", "locked", PocketOSValue::boolean( false ) );
    pocketos::service_orientation_update( orientation );
    EXPECT_FALSE( state->service_registry.get_bool( "/ORIENT/landscape" ) );
    EXPECT_STREQ( state->service_registry.get_string( "/ORIENT/mode" ), "PORTRAIT" );
    EXPECT_STREQ( state->service_registry.get_string( "/ORIENT/detail" ), "PORTRAIT UP" );
    EXPECT_EQ( state->service_registry.get_int( "/ORIENT/rotation" ), 0 );
    EXPECT_EQ( state->service_registry.get_int( "/VIDEO/orientation" ), 0 );
}

TEST( Cardputer_CompactCrownCachePreservesAllMasks ) {
    pocketos_crown::Cache full;
    pocketos_crown::CacheOf<12> small;

    EXPECT_TRUE( sizeof( small ) < sizeof( full ) / 50 );

    for ( int n : { 7, 10, 12 } ) {
        EXPECT_TRUE( full.render( n ) );
        EXPECT_TRUE( small.render( n ) );

        for ( int mask = 0; mask < 4; ++mask )
            EXPECT_TRUE( std::equal( full.masks[mask], full.masks[mask] + n * n, small.masks[mask] ) );
    }

    EXPECT_FALSE( small.render( 13 ) );
}

TEST( Cardputer_MediaGeometryAndSamples ) {
    using namespace cardputer_adv;
    EXPECT_EQ( lcd_rotation( 0 ), 2 );
    EXPECT_EQ( lcd_rotation( 90 ), 3 );
    EXPECT_EQ( lcd_rotation( 180 ), 0 );
    EXPECT_EQ( lcd_rotation( 270 ), 1 );

    for ( int r : { 0, 90, 180, 270 } ) {
        EXPECT_EQ( width( r ) * height( r ), 240 * 135 );
        EXPECT_EQ( width( r ), r == 90 || r == 270 ? 240 : 135 );
    }

    const uint8_t plus[] = { 0x00, 0x40 }, minus[] = { 0x00, 0xc0 };
    EXPECT_EQ( acceleration( plus ), 1.0f );
    EXPECT_EQ( acceleration( minus ), -1.0f );
    EXPECT_EQ( angular_velocity( plus ), 250.0f );
    EXPECT_EQ( angular_velocity( minus ), -250.0f );

    const int16_t pcm[] = { 1000, -1000, 32767, 32767, -32768, -32768 };
    EXPECT_EQ( mono( pcm, 0, 2 ), 0 );
    EXPECT_EQ( mono( pcm, 1, 2 ), 32767 );
    EXPECT_EQ( mono( pcm, 2, 2 ), -32768 );
    EXPECT_EQ( mono( pcm, 1, 1 ), -1000 );
    EXPECT_EQ( gain( -1000, 70 ), -700 );
    EXPECT_EQ( gain( 32767, 0 ), 0 );
    EXPECT_EQ( gain( -32768, 100 ), -32768 );
}

TEST( Orientation_RejectsUnavailableIMU ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    state->hw.imu_ready = false;
    state->hw.accel_x = 1.0f;

    pocketos::DriverContext driver( os.get(), "SENSORS" );
    pocketos::driver_sensors_update( driver );
    EXPECT_FALSE( state->driver_registry.get_bool( "/SENSORS/imu_ready" ) );

    pocketos::ServiceContext orientation( os.get(), "ORIENT" );
    const auto before = state->service_registry.get_int( "/VIDEO/orientation" );

    pocketos::service_orientation_update( orientation );
    EXPECT_FALSE( state->service_registry.get_bool( "/ORIENT/ready" ) );
    EXPECT_EQ( state->service_registry.get_int( "/VIDEO/orientation" ), before );
    state->hw.imu_ready = true;
    pocketos::driver_sensors_update( driver );
    pocketos::service_orientation_update( orientation );
    EXPECT_TRUE( state->service_registry.get_bool( "/ORIENT/ready" ) );
    EXPECT_EQ( state->service_registry.get_int( "/VIDEO/orientation" ), 90 );
}

TEST( Orientation_ClassifiesUpsideDownAndLeftLandscape ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;
    pocketos::ServiceContext orientation( os.get(), "ORIENT" );

    state->driver_registry.set( "/SENSORS/ax", PocketOSValue::real( -0.95f ), 0 );
    state->driver_registry.set( "/SENSORS/ay", PocketOSValue::real( 0.10f ), 0 );
    pocketos::service_orientation_update( orientation );
    EXPECT_TRUE( state->service_registry.get_bool( "/ORIENT/landscape" ) );
    EXPECT_STREQ( state->service_registry.get_string( "/ORIENT/detail" ), "LANDSCAPE LEFT" );
    EXPECT_EQ( state->service_registry.get_int( "/ORIENT/rotation" ), 270 );
    state->driver_registry.set( "/SENSORS/ax", PocketOSValue::real( 0.05f ), 0 );
    state->driver_registry.set( "/SENSORS/ay", PocketOSValue::real( -0.92f ), 0 );
    pocketos::service_orientation_update( orientation );
    EXPECT_TRUE( state->service_registry.get_bool( "/ORIENT/portrait" ) );
    EXPECT_STREQ( state->service_registry.get_string( "/ORIENT/detail" ), "PORTRAIT DOWN" );
    EXPECT_EQ( state->service_registry.get_int( "/ORIENT/rotation" ), 180 );
}

// RC1 tests/pocket_os_quick_actions.cpp; desktop app count updated 28 -> 31.
TEST( VideoHistory_RealAppCallbacksAreInstanceLocal ) {
    using pocketos_app::ScopedAppState;
    using pocketos_app::VideoHistory;
    TestPlatformState pa, pb;
    auto a = make_os( pa ), b = make_os( pb );

    EXPECT_TRUE( a->app_launch( "VIDEO" ) );
    EXPECT_TRUE( b->app_launch( "VIDEO" ) );

    PocketOSAppContext ca( a.get(), "VIDEO" ), cb( b.get(), "VIDEO" );
    const auto& app = a->state_->apps[a->state_->current_app];
    auto sample = [&](
                      PocketOS& os, PocketOSAppContext& c, TestPlatformState& p, uint32_t now, float value ) {
        p.ms = now;
        os.state_->service_registry.set( "/VIDEO/frame_ms", PocketOSValue::real( value ), now );
        app.update( c );
    };

    sample( *a, ca, pa, 0, 10.0f );
    sample( *a, ca, pa, 100, 20.0f );
    sample( *b, cb, pb, 100, 30.0f );

    {
        ScopedAppState<VideoHistory> sa( ca ), sb( cb );
        EXPECT_TRUE( sa && sb );
        EXPECT_EQ( sa.value.head, 1 );
        EXPECT_EQ( sb.value.head, 1 );
        EXPECT_EQ( sa.value.at( VideoHistory::size - 1 ), 10.0f );
        EXPECT_EQ( sb.value.at( VideoHistory::size - 1 ), 30.0f );
    }

    sample( *a, ca, pa, 250, 20.0f );

    {
        ScopedAppState<VideoHistory> sa( ca ), sb( cb );
        EXPECT_EQ( sa.value.head, 2 );
        EXPECT_EQ( sa.value.at( VideoHistory::size - 1 ), 20.0f );
        EXPECT_EQ( sb.value.head, 1 );
    }

    app.init( cb );

    {
        ScopedAppState<VideoHistory> sa( ca ), sb( cb );
        EXPECT_EQ( sa.value.head, 2 );
        EXPECT_FALSE( sb.value.started );
        EXPECT_EQ( sb.value.at( VideoHistory::size - 1 ), 0.0f );
    }

    VideoHistory wrap;
    wrap.sample( UINT32_MAX - 100u, 1.0f );
    wrap.sample( 100u, 2.0f );
    EXPECT_EQ( wrap.head, 1 );
    wrap.sample( 149u, 3.0f );
    EXPECT_EQ( wrap.head, 2 );
    EXPECT_EQ( wrap.at( VideoHistory::size - 1 ), 3.0f );

    for ( int i = 1; i <= VideoHistory::size; ++i )
        wrap.sample( 149u + 250u * i, float( i ) );

    EXPECT_EQ( wrap.at( 0 ), 1.0f );
    EXPECT_EQ( wrap.at( VideoHistory::size - 1 ), float( VideoHistory::size ) );
}

TEST( DomoticaScene_AsyncCompletionAndAppStateIsolation ) {
    using pocketos_app::SceneState;
    using pocketos_app::ScopedAppState;
    TestPlatformState pa, pb;
    auto a = make_os( pa ), b = make_os( pb );

    EXPECT_TRUE( a->app_launch( "DOMOTICA" ) );
    EXPECT_TRUE( b->app_launch( "DOMOTICA" ) );

    PocketOSAppContext ca( a.get(), "DOMOTICA" ), cb( b.get(), "DOMOTICA" );
    const auto& app = a->state_->apps[a->state_->current_app];
    int calls = 0;

    {
        ScopedAppState<SceneState> sa( ca ), sb( cb );
        auto pending = sa.value.start( 0, true, [&]( int i ) {
            ++calls;
            EXPECT_EQ( i, 0 );
            return -2;
        } );

        EXPECT_FALSE( pending.completed );
        EXPECT_EQ( sa.value.pending, 0 );
        EXPECT_EQ( sa.value.selected, -1 );

        auto busy = sa.value.start( 3, true, [&]( int ) {
            ++calls;
            return 200;
        } );
        EXPECT_FALSE( busy.completed );
        EXPECT_EQ( calls, 1 );

        auto result = sb.value.start( 1, false, [&]( int i ) {
            ++calls;
            EXPECT_EQ( i, 1 );
            return 204;
        } );
        EXPECT_TRUE( result.completed );
        EXPECT_EQ( result.status, 204 );
        EXPECT_EQ( sb.value.selected, 1 );
        result = sb.value.start( 2, false, [&]( int ) {
            ++calls;
            return 500;
        } );
        EXPECT_EQ( result.status, 500 );
        EXPECT_EQ( sb.value.selected, 1 );
    }

    {
        ScopedAppState<SceneState> sa( ca ), sb( cb );
        auto result = sa.value.poll( [&]( int i ) {
            ++calls;
            EXPECT_EQ( i, 0 );
            return 200;
        } );

        EXPECT_TRUE( result.completed );
        EXPECT_EQ( sa.value.selected, 0 );
        EXPECT_EQ( sa.value.pending, -1 );
        EXPECT_EQ( sb.value.selected, 1 );
        EXPECT_EQ( sb.value.pending, -1 );
        EXPECT_FALSE( sb.value
                          .start( 4, true,
                              [&]( int ) {
                                  ++calls;
                                  return 200;
                              } )
                          .completed );
        EXPECT_EQ( calls, 4 );
    }

    // Both apps render the actual selected scene from their own memory.
    app.update( ca );
    app.update( cb );

    const int first_x = 30, second_x = 205, y = 105;
    auto pixel = []( const TestPlatformState& p, int x, int y ) { return p.fb[y * 368 + x]; };

    EXPECT_TRUE( pixel( pa, first_x, y ) != pixel( pb, first_x, y ) );
    EXPECT_TRUE( pixel( pa, second_x, y ) != pixel( pb, second_x, y ) );
    EXPECT_EQ( pixel( pa, first_x, y ), pixel( pb, second_x, y ) );

    // The standard native profile has no deployment endpoints. A tap does
    // not select an unconfigured scene or fabricate successful I/O.
    if ( !POCKETOS_DOMOTICA_PAUPER_URL[0] ) {
        PocketOSEvent e{};
        e.type = PocketOSEventType::Tap;
        e.x = 280;
        e.y = 250;
        EXPECT_TRUE( app.event( ca, e ) );

        ScopedAppState<SceneState> sa( ca );
        EXPECT_EQ( sa.value.selected, 0 );
        EXPECT_EQ( sa.value.pending, -1 );
    }
}

TEST( VideoQuickActions_OpenRenderAndControlDriver ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "VIDEO" ) );
    state->silk.finish_motion( *os );

    PocketOSApp& app = state->apps[state->current_app];
    EXPECT_STREQ( app.id, "VIDEO" );
    EXPECT_EQ( app.quick_action_count, 2 );
    EXPECT_TRUE( app.quick_actions[0].kind == PocketOSQuickActionKind::Toggle );
    EXPECT_TRUE( app.quick_actions[1].kind == PocketOSQuickActionKind::Slider );

    PocketOSEvent event;
    event.type = PocketOSEventType::SwipeDown;
    event.y = 280;
    event.dy = 268;
    pocketos::dispatch_shell_event( *os, event );
    EXPECT_TRUE( state->silk.view().quick_actions_open );
    platform.ms += 240;
    pocketos::update_animations( *os );
    state->graphics.begin_frame();
    pocketos::render_shell_overlay( *os );
    EXPECT_TRUE( state->graphics.damage().valid );
    event.type = PocketOSEventType::Tap;

    const int w = state->graphics.width(), h = state->graphics.height();
    const int m = w < 320 ? 6 : 18, gap = w < 320 ? 4 : 12;
    const int top = h < 200 ? 20 : 70, row = ( h - top - 3 * gap ) / 4;

    event.x = w / 2;
    event.y = top + 2 * ( row + gap ) + row / 2;
    pocketos::dispatch_shell_event( *os, event );

    pocketos::ServiceContext theme( os.get(), "THEME" );
    pocketos::service_theme_update( theme );
    EXPECT_TRUE( state->theme_dark );
    platform.brightness = -1;
    event.x = w - m - 1;
    event.y = top + row + gap + row / 2;
    pocketos::dispatch_shell_event( *os, event );

    pocketos::ServiceContext video_service( os.get(), "VIDEO" );
    pocketos::service_video_update( video_service );

    pocketos::DriverContext video_driver( os.get(), "VIDEO" );
    pocketos::driver_video_update( video_driver );
    EXPECT_EQ( state->display_brightness, 100 );
    EXPECT_EQ( platform.brightness, 100 );
    event.type = PocketOSEventType::SwipeUp;
    pocketos::dispatch_shell_event( *os, event );
    EXPECT_FALSE( state->silk.view().quick_actions_open );
}

TEST( LevelQuickAction_RendersAndInvokesButtonCard ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "LEVEL" ) );
    state->silk.finish_motion( *os );

    PocketOSEvent event;
    EXPECT_STREQ( state->apps[state->current_app].id, "LEVEL" );
    event.type = PocketOSEventType::SwipeDown;
    event.y = 280;
    event.dy = 268;
    pocketos::dispatch_shell_event( *os, event );
    EXPECT_TRUE( state->silk.view().quick_actions_open );
    platform.ms += 240;
    pocketos::update_animations( *os );
    state->graphics.begin_frame();
    pocketos::render_shell_overlay( *os );
    EXPECT_TRUE( state->graphics.damage().valid );
    event.type = PocketOSEventType::Tap;
    event.x = 97;
    event.y = 230;
    pocketos::dispatch_shell_event( *os, event );
    EXPECT_EQ( state->service_registry.get_int( "/AUDIO/command" ), 1 );
    event.type = PocketOSEventType::SwipeUp;
    pocketos::dispatch_shell_event( *os, event );
    EXPECT_FALSE( state->silk.view().quick_actions_open );
}

TEST( OrientationQuickAction_TogglesServiceLock ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "ORIENTATION" ) );

    PocketOSApp& app = state->apps[state->current_app];
    EXPECT_STREQ( app.id, "ORIENTATION" );
    EXPECT_EQ( app.quick_action_count, 1 );
    EXPECT_TRUE( app.quick_actions[0].kind == PocketOSQuickActionKind::Toggle );

    PocketOSAppContext context( os.get(), app.id );
    EXPECT_EQ( static_cast<int>( app.quick_actions[0].value( context ) ), 0 );
    app.quick_actions[0].set_value( context, 1.0f );
    EXPECT_TRUE( state->service_registry.get_bool( "/ORIENT/locked" ) );
    EXPECT_EQ( static_cast<int>( app.quick_actions[0].value( context ) ), 1 );
    app.quick_actions[0].set_value( context, 0.0f );
    EXPECT_FALSE( state->service_registry.get_bool( "/ORIENT/locked" ) );
}

TEST( CoreQuickActions_ControlKernelTelemetrySettings ) {
    TestPlatformState platform;
    auto os = make_os( platform );

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "CORE" ) );

    PocketOSApp& app = os->state_->apps[os->state_->current_app];
    EXPECT_EQ( app.quick_action_count, 3 );

    PocketOSAppContext context( os.get(), app.id );
    app.quick_actions[0].invoke( context );
    EXPECT_EQ( platform.restarts, 1 );
    app.quick_actions[1].set_value( context, 0.0f );
    EXPECT_FALSE( os->animations_enabled() );
    app.quick_actions[2].set_value( context, 35.0f );
    EXPECT_EQ( os->target_fps(), 35 );
    pocketos::publish_core_bridge( *os );
    os->state_->graphics.begin_frame();
    app.update( context );
    EXPECT_TRUE( os->state_->graphics.damage().valid );
    EXPECT_EQ( os->state_->service_registry.get_int( "/SYSINFO/app_count" ),
        32 + POCKET_OS_APP_ALARM + POCKET_OS_APP_FENIX + POCKET_OS_APP_TEXT );
}

TEST( AudioQuickActions_RouteMuteVolumeAndTone ) {
    TestPlatformState platform;
    auto os = make_os( platform );

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "AUDIO" ) );

    PocketOSApp& app = os->state_->apps[os->state_->current_app];
    EXPECT_EQ( app.quick_action_count, 3 );

    PocketOSAppContext context( os.get(), app.id );
    app.quick_actions[0].set_value( context, 1.0f );

    pocketos::ServiceContext service( os.get(), "AUDIO" );
    pocketos::service_audio_update( service );
    EXPECT_TRUE( os->state_->audio_muted );
    app.quick_actions[0].set_value( context, 0.0f );
    app.quick_actions[1].set_value( context, 45.0f );
    pocketos::service_audio_update( service );
    EXPECT_FALSE( os->state_->audio_muted );
    EXPECT_EQ( os->state_->audio_volume, 45 );
    EXPECT_EQ( platform.volume, 45 );
    app.quick_actions[2].invoke( context );
    pocketos::service_audio_update( service );
    EXPECT_EQ( platform.tones, 1 );
    EXPECT_EQ( platform.last_hz, 880 );
    EXPECT_EQ( platform.last_ms, 120 );
}


// Batch 9: RC1 pocket_os_repl.cpp, renamed CONSOLE; catalogue 28 -> 31.


namespace {

bool console_has( const PocketOS& os, const char* expected ) {
    for ( size_t index = 0; index < pocket_os_console_output_count( os ); ++index ) {
        const char* line = pocket_os_console_output_line( os, index );
        if ( line && strstr( line, expected ) ) return true;
    }
    return false;
}

} // namespace


TEST( CONSOLE_StartsReadyAndGeneratesCompiledHelp ) {
    TestPlatformState platform;
    auto os = make_booting_os( platform );

    EXPECT_EQ( pocket_os_console_output_count( *os ), static_cast<size_t>( 1 ) );
    EXPECT_STREQ( pocket_os_console_output_line( *os, 0 ), "OK." );
    EXPECT_STREQ( pocket_os_version(), POCKETOS_VERSION_STRING );
    EXPECT_TRUE( pocket_os_console_command_count() > 30 );

    EXPECT_TRUE( pocket_os_console_execute( *os, "?" ) );
    EXPECT_TRUE( console_has( *os, "Core commands:" ) );
    EXPECT_TRUE( console_has( *os, "reset - Resets PocketOS." ) );
    EXPECT_TRUE( console_has( *os, "version - Shows PocketOS version" ) );
    EXPECT_TRUE( console_has( *os, "video orientation" ) );
    EXPECT_TRUE( console_has( *os, "motion get" ) );
    EXPECT_TRUE( console_has( *os, "orientation lock" ) );
    EXPECT_TRUE( console_has( *os, "gfx line" ) );
    EXPECT_TRUE( console_has( *os, "gfx fill_round_rect" ) );
    EXPECT_TRUE( console_has( *os, "gui panel" ) );
    EXPECT_TRUE( console_has( *os, "core status" ) );
    EXPECT_TRUE( console_has( *os, "service set" ) );
    EXPECT_TRUE( console_has( *os, "input status" ) );
    EXPECT_TRUE( console_has( *os, "audio volume" ) );
    EXPECT_TRUE( console_has( *os, "log level" ) );
    EXPECT_TRUE( console_has( *os, "Applications commands:" ) );
}

TEST( CONSOLE_ParsesCommentsColorsAndQuotedLabels ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( pocket_os_console_execute( *os, "# this is a script comment" ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "gfx clear #000000 # black" ) );
    EXPECT_TRUE( state->console_canvas_enabled );
    EXPECT_EQ( state->console_canvas_color, 0 );
    EXPECT_TRUE( pocket_os_console_execute( *os, "gfx line 1 2 30 40 #ffff" ) );
    EXPECT_EQ( state->console_draw_count, static_cast<size_t>( 1 ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "gui label \"Hello World!\"" ) );
    EXPECT_EQ( state->console_draw_count, static_cast<size_t>( 2 ) );
    EXPECT_STREQ( state->console_draw_ops[1].text, "Hello World!" );

    state->graphics.begin_frame();
    pocketos::render_console_overlay( *os );
    EXPECT_TRUE( state->graphics.damage().valid );
}

TEST( CONSOLE_ConsumesPlatformTextAndRendersAuxiliaryDisplay ) {
    TestPlatformState platform;
    auto os = make_booting_os( platform );
    auto* state = os->state_;

    memcpy( state->hw.console_text, "version", 7 );
    state->hw.console_text_length = 7;
    state->hw.console_submit_count = 1;

    pocketos::update_console( *os );
    EXPECT_STREQ( pocket_os_console_input( *os ), "" );

    char expected[32];
    snprintf( expected, sizeof( expected ), "PocketOS %s", POCKETOS_VERSION_STRING );
    EXPECT_TRUE( console_has( *os, expected ) );
    EXPECT_TRUE( platform.console_blits > 0 );
    EXPECT_EQ( platform.console_w, 720 );
    EXPECT_EQ( platform.console_h, 560 );
    EXPECT_TRUE( platform.console_writes > 0 );
}

TEST( CONSOLE_RoutesVideoAndApplicationControls ) {
    TestPlatformState platform;
    auto os = make_os( platform );

    EXPECT_TRUE( pocket_os_console_execute( *os, "video brightness 55" ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "video orientation 90" ) );

    pocketos::ServiceContext video_service( os.get(), "VIDEO" );
    pocketos::service_video_update( video_service );

    pocketos::DriverContext video_driver( os.get(), "VIDEO" );
    pocketos::driver_video_update( video_driver );
    EXPECT_EQ( platform.brightness, 55 );
    EXPECT_EQ( platform.orientation, 90 );

    EXPECT_TRUE( pocket_os_console_execute( *os, "audio mute on" ) );

    pocketos::ServiceContext audio_service( os.get(), "AUDIO" );
    pocketos::service_audio_update( audio_service );
    EXPECT_TRUE( os->state_->audio_muted );
    EXPECT_TRUE( pocket_os_console_execute( *os, "theme dark" ) );

    pocketos::ServiceContext theme_service( os.get(), "THEME" );
    pocketos::service_theme_update( theme_service );
    EXPECT_TRUE( os->state_->theme_dark );

    EXPECT_TRUE( pocket_os_console_execute( *os, "orientation lock on" ) );
    EXPECT_TRUE( os->state_->service_registry.get_bool( "/ORIENT/locked" ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "orientation get" ) );
    EXPECT_TRUE( console_has( *os, "locked" ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "motion get" ) );
    EXPECT_TRUE( console_has( *os, "gyro" ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "orientation lock off" ) );
    EXPECT_FALSE( os->state_->service_registry.get_bool( "/ORIENT/locked" ) );

    EXPECT_TRUE( pocket_os_console_execute( *os, "app quick LEVEL ZERO" ) );
    EXPECT_EQ( os->state_->service_registry.get_int( "/AUDIO/command" ), 1 );
    EXPECT_TRUE( pocket_os_console_execute( *os, "app settings CONSOLE" ) );
    EXPECT_TRUE( console_has( *os, "show_hint = on" ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "app setting CONSOLE show_hint off" ) );
    EXPECT_TRUE( console_has( *os, "show_hint = off" ) );
    EXPECT_TRUE( pocket_os_console_execute( *os, "app launch CONSOLE" ) );
    EXPECT_STREQ( os->state_->apps[os->state_->current_app].id, "CONSOLE" );

    EXPECT_TRUE( pocket_os_console_execute( *os, "core status" ) );

    char counts[64];
    snprintf( counts, sizeof( counts ), "drivers 7, services 10, apps %d",
        32 + POCKET_OS_APP_ALARM + POCKET_OS_APP_FENIX + POCKET_OS_APP_TEXT );
    EXPECT_TRUE( console_has( *os, counts ) );
}


// Batch 10: RC1 tests/pocket_os_scripts.cpp, REPL renamed CONSOLE.
namespace {
bool load_script( const char* name, char* output, size_t capacity ) {
    char path[512];
    snprintf( path, sizeof( path ), "scripts/%s", name );

    FILE* file = fopen( path, "rb" );
    if ( !file ) return false;

    const size_t length = fread( output, 1, capacity - 1, file );
    const bool complete = feof( file ) != 0 && !ferror( file );

    fclose( file );
    output[length] = 0;
    return complete;
}
}


TEST( Scripts_RunRepositoryFilesAndValidateVideoOutput ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    char script[4096] = {};

    EXPECT_TRUE( load_script( "system_smoke.pos", script, sizeof( script ) ) );
    EXPECT_TRUE( pocket_os_console_execute_script( *os, script ) );
    EXPECT_EQ( os->target_fps(), 30 );
    EXPECT_FALSE( os->animations_enabled() );
    EXPECT_STREQ( os->state_->apps[os->state_->current_app].id, "CORE" );
    EXPECT_TRUE( load_script( "acceptance_video.pos", script, sizeof( script ) ) );
    EXPECT_TRUE( pocket_os_console_execute_script( *os, script ) );
    EXPECT_TRUE( os->state_->console_canvas_enabled );
    EXPECT_EQ( os->state_->console_draw_count, static_cast<size_t>( 4 ) );
    os->state_->graphics.begin_frame();
    pocketos::render_console_overlay( *os );

    const uint16_t* pixels = os->state_->graphics.pixels();
    EXPECT_EQ( pixels[0], 0xFFFFu );
    EXPECT_EQ( pixels[12 * os->state_->graphics.width() + 8], pocketos::rgb565( 43, 148, 235 ) );
    EXPECT_TRUE( os->state_->graphics.damage().valid );
    EXPECT_TRUE( load_script( "validation.pos", script, sizeof( script ) ) );
    EXPECT_TRUE( pocket_os_console_execute_script( *os, script ) );
    EXPECT_TRUE( os->state_->console_draw_count > static_cast<size_t>( 20 ) );
    os->state_->graphics.begin_frame();
    pocketos::render_console_overlay( *os );
    EXPECT_TRUE( os->state_->graphics.damage().valid );
}


// Batch 11: RC1 pocket_os_apps_smoke.cpp, pocket_os_release_features.cpp,
// pocket_os_driver_video.cpp. Updated catalogue, icon exceptions and target
// identity are deliberate baseline migrations, not production changes.
TEST( DefaultApps_ContainsAndRendersCompleteCatalogue ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    size_t count = 0;
    PocketOSApp* apps = pocket_os_default_apps( count );
    constexpr const char* EXPECTED_IDS[] = { "LAUNCHER", "GROVEGUARD", "CORE", "VIDEO", "INPUT", "AUDIO",
        "STORAGE",
#if POCKET_OS_APP_ALARM
        "ALARM",
#endif
        "TIME", "LEVEL", "GYROACCEL", "ORIENTATION", "POWER", "AIR", "PERF", "REGISTRY", "LOG", "APPMGR",
        "THEME", "ANIMATION", "FOUNTAIN", "CONSOLE", "HELLO", "RAM", "FULLSCREEN", "DOMOTICA", "APPSTORE",
        "FLAPPY", "POCKETCUBE",
#if POCKET_OS_APP_FENIX
        "FENIX",
#endif
        "TODO",
#if POCKET_OS_APP_TEXT
        "TEXT",
#endif
        "EVENTTX", "EVENTRX", "SYSTEM" };
    constexpr size_t expected_count = sizeof( EXPECTED_IDS ) / sizeof( EXPECTED_IDS[0] );
    EXPECT_EQ( count, expected_count );
    EXPECT_EQ( os->state_->app_count, count );
    EXPECT_EQ( os->state_->current_app, 0 );
    if ( count != expected_count ) return;
    EXPECT_STREQ( os->state_->apps[0].id, "LAUNCHER" );
    EXPECT_EQ( apps[2].quick_action_count, 3 );
    EXPECT_EQ( apps[3].quick_action_count, 2 );

    for ( size_t i = 0; i < count; ++i ) {
        EXPECT_STREQ( apps[i].id, EXPECTED_IDS[i] );
        EXPECT_TRUE( apps[i].description != nullptr );
        EXPECT_TRUE( apps[i].icon.surface != nullptr );
        if ( !apps[i].icon.surface ) continue;

        // New games own their icon masks; historical apps retain shared masks.
        if ( strcmp( apps[i].id, "GROVEGUARD" ) == 0 || strcmp( apps[i].id, "POCKETCUBE" ) == 0 ) {
            EXPECT_TRUE( apps[i].icon.surface != pocket_os_app_icon( apps[i].id ).surface );
            EXPECT_EQ( apps[i].icon.surface->data_size, 128u );
            EXPECT_TRUE( apps[i].icon.surface->data != nullptr );
        } else {
            EXPECT_TRUE( apps[i].icon.surface == pocket_os_app_icon( apps[i].id ).surface );
        }

        EXPECT_TRUE( apps[i].icon.surface->format == PocketOSSurfaceFormat::Mask1Bpp );
        EXPECT_EQ( apps[i].icon.surface->width, 32 );
        EXPECT_EQ( apps[i].icon.surface->height, 32 );

        PocketOSAppContext context( os.get(), apps[i].id );

        for ( bool dark : { false, true } ) {
            os->state_->theme_dark = dark;
            os->state_->graphics.clear( 0x1234 );
            os->state_->graphics.begin_frame();
            if ( apps[i].init ) apps[i].init( context );
            if ( apps[i].update ) apps[i].update( context );
            EXPECT_TRUE( os->state_->graphics.damage().valid );

            const auto* pixels = static_cast<const pocketos::Graphics&>( os->state_->graphics ).pixels();
            EXPECT_TRUE( std::any_of( pixels, pixels + context.width() * context.height(),
                [&]( uint16_t pixel ) { return pixel != pixels[0]; } ) );
            if ( apps[i].exit ) apps[i].exit( context );
        }

        os->state_->theme_dark = false;
    }

    PocketOSAppContext context( os.get(), "HELLO" );
    EXPECT_EQ( context.text_width( "Hello World!", PocketOSTextSize::Normal ), 84 );
    EXPECT_EQ( context.text_height(), 16 );

    for ( size_t i = 0; i < os->state_->driver_count; ++i ) {
        const auto& driver = os->state_->drivers[i];
        EXPECT_TRUE( driver.description != nullptr );
        EXPECT_TRUE( driver.icon.surface == pocket_os_driver_icon( driver.id ).surface );
    }
    for ( size_t i = 0; i < os->state_->service_count; ++i ) {
        const auto& service = os->state_->services[i];
        EXPECT_TRUE( service.description != nullptr );
        EXPECT_TRUE( service.icon.surface == pocket_os_service_icon( service.id ).surface );
    }
}

TEST( DefaultApps_HardwareNavigationWrapsCompleteCatalogue ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    EXPECT_TRUE( pocketos::shell_launch_app( *os, state->apps[1].id ) );
    state->silk.finish_motion( *os );

    for ( size_t i = 2; i < state->app_count; ++i ) {
        ++state->hw.button_right_count;
        pocketos::update_shell( *os );
        EXPECT_EQ( state->current_app, static_cast<int>( i ) );
    }

    ++state->hw.button_right_count;
    pocketos::update_shell( *os );
    EXPECT_EQ( state->current_app, 0 );
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "SYSTEM" ) );
    state->silk.finish_motion( *os );

    for ( int i = static_cast<int>( state->app_count ) - 2; i >= 0; --i ) {
        ++state->hw.button_left_count;
        pocketos::update_shell( *os );
        EXPECT_EQ( state->current_app, i );
    }
}

TEST( DefaultApps_HardwareButtonsNavigateCatalogue ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;

    ++state->hw.button_right_count;
    pocketos::update_shell( *os );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
    ++state->hw.button_left_count;
    pocketos::update_shell( *os );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "GROVEGUARD" ) );
    state->silk.finish_motion( *os );
    ++state->hw.button_right_count;
    pocketos::update_shell( *os );
    EXPECT_STREQ( state->apps[state->current_app].id, "CORE" );
    ++state->hw.button_left_count;
    pocketos::update_shell( *os );
    EXPECT_STREQ( state->apps[state->current_app].id, "GROVEGUARD" );
    ++state->hw.button_left_count;
    pocketos::update_shell( *os );
    EXPECT_STREQ( state->apps[state->current_app].id, "LAUNCHER" );
}

TEST( Release_CoreModesIdentityAndIPC ) {
    TestPlatformState platform;
    auto os = make_os( platform );

    os->set_core_mode( PocketOSCoreMode::NoBrakes );
    EXPECT_TRUE( os->core_mode() == PocketOSCoreMode::NoBrakes );
    os->set_core_mode( PocketOSCoreMode::OneTick );
    EXPECT_TRUE( os->core_mode() == PocketOSCoreMode::OneTick );
    EXPECT_STREQ( os->state_->core_registry.get_string( "/IDENTITY/owner" ), "unclaimed" );
    EXPECT_STREQ( os->state_->service_registry.get_string( "/IDENTITY/address" ), "linux_sdl-0001" );

    PocketOSAppContext tx( os.get(), "EVENTTX" );
    PocketOSAppContext rx( os.get(), "EVENTRX" );

    EXPECT_TRUE( tx.private_memory() != nullptr );
    EXPECT_TRUE( rx.private_memory() != nullptr );
    EXPECT_TRUE( tx.private_memory() != rx.private_memory() );
    EXPECT_TRUE( tx.private_memory( 257 ) == nullptr );

    PocketOSAppContext sender( os.get(), "EVENTTX" ), receiver( os.get(), "EVENTRX" );
    EXPECT_TRUE( sender.publish( "EVENTRX", "hello", "HelloEvent" ) );

    PocketOSIPCMessage message;
    EXPECT_TRUE( receiver.read_message( 0, message ) );
    EXPECT_STREQ( message.sender, "EVENTTX" );
    EXPECT_STREQ( message.payload, "HelloEvent" );

    PocketOSAppContext untrusted( os.get(), "HELLO" );
    EXPECT_FALSE( untrusted.publish( "EVENTRX", "hello", "denied" ) );
}

TEST( ABI_HandlesKeepIdentityAndInstance ) {
    TestPlatformState first, second;
    auto os = make_os( first );
    auto other = make_os( second );
    auto denied = pocket_os_application_abi( *os, "HELLO" );
    auto allowed = pocket_os_application_abi( *os, "EVENTTX" );

    for ( int i = 0; i < 8; ++i ) {
        auto unrelated = pocket_os_application_abi( *other, "APPSTORE" );
        EXPECT_TRUE( unrelated.handle != allowed.handle );
    }

    EXPECT_TRUE( allowed.handle == pocket_os_application_abi( *os, "EVENTTX" ).handle );
    EXPECT_EQ(
        denied.io->publish( denied.handle, "EVENTRX", 7, "t", 1, "p", 1 ), POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( denied.io->storage_write( denied.handle, "x", 1, "p", 1 ), POCKETOS_ABI_PERMISSION_DENIED );

    auto todo = pocket_os_application_abi( *os, "TODO" );
    EXPECT_EQ( todo.io->storage_write( todo.handle, "x", 1, "p", 1 ), POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( allowed.io->publish( allowed.handle, "EVENTRX", 7, "t", 1, "p", 1 ), POCKETOS_ABI_OK );

    auto rx = pocket_os_application_abi( *os, "EVENTRX" );
    PocketOSAbiMessage message{};

    message.struct_size = sizeof( message );
    EXPECT_EQ( rx.io->read_message( rx.handle, 0, &message ), POCKETOS_ABI_OK );
    EXPECT_STREQ( message.sender, "EVENTTX" );
    EXPECT_EQ( rx.system->millis( nullptr ), 0u );
    EXPECT_EQ( rx.system->invalidate( nullptr ), POCKETOS_ABI_INVALID_ARGUMENT );

    auto unknown = pocket_os_application_abi( *os, "UNKNOWN" );
    EXPECT_EQ(
        unknown.io->publish( unknown.handle, "EVENTRX", 7, "t", 1, "p", 1 ), POCKETOS_ABI_PERMISSION_DENIED );

    char out[8] = {};
    size_t size = 0;
    int32_t status = 0;

    EXPECT_EQ( denied.io->http( denied.handle, "GET", 3, "http://example.invalid", 22, nullptr, 0, out,
                   sizeof( out ), &size, &status ),
        POCKETOS_ABI_PERMISSION_DENIED );
}

TEST( IPC_SequenceWrapIsBounded ) {
    TestPlatformState platform;
    auto os = make_os( platform );

    os->state_->ipc_sequence = UINT32_MAX - 1;
    EXPECT_TRUE( os->app_ipc_publish( "EVENTTX", "EVENTRX", "wrap", "before" ) );
    EXPECT_TRUE( os->app_ipc_publish( "EVENTTX", "EVENTRX", "wrap", "zero" ) );
    EXPECT_TRUE( os->app_ipc_publish( "EVENTTX", "EVENTRX", "wrap", "after" ) );

    PocketOSIPCMessage message{};
    EXPECT_TRUE( os->app_ipc_read( "EVENTRX", UINT32_MAX - 1, message ) );
    EXPECT_EQ( message.sequence, UINT32_MAX );
    EXPECT_TRUE( os->app_ipc_read( "EVENTRX", UINT32_MAX, message ) );
    EXPECT_EQ( message.sequence, 0u );
    EXPECT_TRUE( os->app_ipc_read( "EVENTRX", 0, message ) );
    EXPECT_EQ( message.sequence, 1u );
    EXPECT_FALSE( os->app_ipc_read( "EVENTRX", 1, message ) );
    EXPECT_FALSE( os->app_ipc_read( "EVENTRX", 2, message ) );
}

TEST( Text_DocumentBoundariesAndSafeLoad ) {
    using namespace pocketos_text;
    Document d;
    EXPECT_TRUE( d.insert( 'a' ) );
    EXPECT_TRUE( d.insert( '\n' ) );
    EXPECT_TRUE( d.insert( 'b' ) );
    d.move( -1 );
    EXPECT_TRUE( d.insert( 'X' ) );
    EXPECT_STREQ( d.bytes, "a\nXb" );
    EXPECT_TRUE( d.erase() );
    EXPECT_STREQ( d.bytes, "a\nb" );
    EXPECT_FALSE( d.clear() );
    EXPECT_FALSE( d.load( "bad\0data", 8, "okay" ) );
    EXPECT_FALSE( d.load( "abc", 3, "../escape" ) );
    EXPECT_STREQ( d.bytes, "a\nb" );
    EXPECT_FALSE( valid_name( "" ) );
    EXPECT_FALSE( valid_name( "a/b" ) );
    EXPECT_FALSE( valid_name( "foo.txt" ) );
    EXPECT_TRUE( valid_name( "my-notes_1" ) );
    EXPECT_TRUE( d.load( "hello", 5, "notes" ) );
    EXPECT_FALSE( d.dirty );
    EXPECT_EQ( d.cursor, 0u );
    EXPECT_FALSE( d.erase() );

    for ( size_t i = d.length; i < capacity; ++i )
        EXPECT_TRUE( d.insert( 'z' ) );

    EXPECT_EQ( d.length, capacity );
    EXPECT_FALSE( d.insert( '!' ) );
    EXPECT_EQ( d.bytes[capacity], 0 );
    EXPECT_FALSE( d.insert( 0x80 ) );
}

#if POCKET_OS_APP_TEXT
TEST( Text_FullscreenPulseFileActionsAndRawInput ) {
    using namespace pocketos;
    using Type = PocketOSEventType;
    using Read = PocketOSStorageReadResult;
    TestPlatformState hooks;
    static std::string stored, path;
    static bool exists = false, write_fail = false;
    static unsigned writes = 0;
    stored.clear();
    path.clear();
    exists = write_fail = false;
    writes = 0;

    auto p = make_platform( hooks );
    p.storage_read_checked = []( void*, const char* name, void* out, size_t cap, size_t* n ) {
        *n = 0;
        if ( !exists || path != name ) return Read::Missing;
        if ( stored.size() > cap ) return Read::BufferTooSmall;
        memcpy( out, stored.data(), stored.size() );
        *n = stored.size();
        return Read::Ok;
    };
    p.storage_write = []( void*, const char* name, const void* data, size_t n ) {
        if ( write_fail ) return false;
        stored.assign( static_cast<const char*>( data ), n );
        path = name;
        exists = true;
        ++writes;
        return true;
    };

    PocketOS os( p );
    EXPECT_TRUE( os.init() );
    finish_boot( hooks, os );
    os.set_animations_enabled( false );
    EXPECT_TRUE( os.app_launch( "TEXT" ) );
    auto* s = os.state_;
    auto& silk = s->silk;
    auto& app = s->apps[s->current_app];
    PocketOSAppContext c( &os, "TEXT" );

    EXPECT_TRUE( app.fullscreen );
    s->hw.hardware_keyboard = true;
    silk.update( os );
    EXPECT_TRUE( s->hw.field_text_focus );
    EXPECT_TRUE( s->hw.document_text_focus );
    EXPECT_FALSE( silk.text_editing() );

    // Empty fullscreen reference: the entire frame is white except the
    // manually calculated accent caret, with no title bar or other chrome.
    const int w = c.width(), h = c.height();
    const int edge = w < h ? w : h;
    const int margin = edge / 20;
    const int font = edge / 26 < 12 ? 12 : edge / 26;
    constexpr uint16_t accent = 0x2cbd;
    std::vector<uint16_t> expected( size_t( w ) * h, 0xffff );

    for ( int y = margin; y < margin + font; ++y )
        expected[size_t( y ) * w + margin] = accent;

    app.update( c );
    silk.render( os );
    EXPECT_TRUE( graphics_test::matches_rgb565(
        s->graphics.pixels(), expected.size(), w, h, w, expected.data(), expected.size() ) );

    // Independent dark-mode framebuffer including an edited theme caret.
    s->theme_dark = true;
    s->dark.color[ThemeAccentHigh] = 0x07e0;
    s->service_registry.set( "/THEME/dark", PocketOSValue::boolean( true ), 0 );
    std::fill( expected.begin(), expected.end(), 0x0000 );

    for ( int y = margin; y < margin + font; ++y )
        expected[size_t( y ) * w + margin] = 0x07e0;

    app.update( c );
    silk.render( os );
    EXPECT_TRUE( graphics_test::matches_rgb565(
        s->graphics.pixels(), expected.size(), w, h, w, expected.data(), expected.size() ) );

    // Enter is a newline, not completion of a single-line SILK edit.
    for ( uint16_t key : { uint16_t( 'a' ), uint16_t( TextKeySubmit ), uint16_t( 'b' ) } )
        EXPECT_TRUE( s->hw.enqueue_text_key( key ) );
    silk.update( os );

    // Cursor navigation through the same ordered transport, not the console.
    for ( uint16_t key : { uint16_t( TextKeyLeft ), uint16_t( 'x' ), uint16_t( TextKeyErase ),
              uint16_t( TextKeyRight ), uint16_t( TextKeyUp ), uint16_t( TextKeyDown ) } )
        EXPECT_TRUE( s->hw.enqueue_text_key( key ) );
    silk.update( os );

    silk.toggle_pulse( os );
    EXPECT_TRUE( silk.view().quick_actions_open );
    EXPECT_TRUE( silk.view().quick_actions_page > 0 );
    EXPECT_FALSE( s->hw.field_text_focus );
    PocketOSEvent rejected{ Type::TextInsert };
    rejected.character = 'x';
    EXPECT_EQ( silk.dispatch( os, rejected ), SilkDispatchResult::Ignored );

    // Text's first PULSE page has HOME/RESTART above SAVE/OPEN.
    PocketOSEvent save_tap{ Type::Tap };
    save_tap.x = w / 4;
    save_tap.y = 230;
    EXPECT_EQ( silk.dispatch( os, save_tap ), SilkDispatchResult::Handled );
    silk.toggle_pulse( os );
    app.update( c );
    EXPECT_TRUE( silk.text_editing() );
    for ( char ch : std::string( "notes" ) )
        EXPECT_TRUE( s->hw.enqueue_text_key( uint16_t( ch ) ) );
    EXPECT_TRUE( s->hw.enqueue_text_key( TextKeySubmit ) );
    silk.update( os );
    EXPECT_EQ( writes, 1u );
    EXPECT_STREQ( path.c_str(), "apps/text-notes.txt" );
    EXPECT_STREQ( stored.c_str(), "a\nb" );

    // Save As must not overwrite an existing name.
    app.quick_actions[3].invoke( c );
    app.update( c );
    EXPECT_TRUE( silk.text_editing() );
    for ( char ch : std::string( "notes" ) )
        s->hw.enqueue_text_key( uint16_t( ch ) );
    s->hw.enqueue_text_key( TextKeySubmit );
    silk.update( os );
    EXPECT_EQ( writes, 1u );
    EXPECT_STREQ( stored.c_str(), "a\nb" );

    // A failed save does not clear the dirty draft, and NEW cannot discard it.
    silk.update( os );
    EXPECT_TRUE( s->hw.enqueue_text_key( 'c' ) );
    silk.update( os );
    write_fail = true;
    app.quick_actions[0].invoke( c );
    app.quick_actions[2].invoke( c );
    EXPECT_EQ( writes, 1u );
    write_fail = false;
    app.quick_actions[0].invoke( c );
    EXPECT_STREQ( stored.c_str(), "a\nbc" );

    // Re-open by name via the actual single-line filename session.
    app.quick_actions[2].invoke( c );
    app.quick_actions[1].invoke( c );
    app.update( c );
    EXPECT_TRUE( silk.text_editing() );
    for ( char ch : std::string( "notes" ) )
        s->hw.enqueue_text_key( uint16_t( ch ) );
    s->hw.enqueue_text_key( TextKeySubmit );
    silk.update( os );
    app.quick_actions[0].invoke( c );
    EXPECT_STREQ( stored.c_str(), "a\nbc" );
    app.quick_actions[2].invoke( c );
    silk.home( os );
    EXPECT_FALSE( s->hw.field_text_focus );
    EXPECT_FALSE( s->hw.document_text_focus );
}
#endif


TEST( TODO_CorruptDatabaseIsNotOverwritten ) {
    TestPlatformState hooks;
    PocketOSPlatform platform = make_platform( hooks );

    platform.storage_read = []( void*, const char*, void* out, size_t cap, size_t* n ) {
        memset( out, 0xCC, cap );
        *n = cap;
        return true;
    };
    platform.storage_write = []( void* u, const char*, const void*, size_t ) {
        ++fixture( u ).restarts;
        return true;
    };

    PocketOS os( platform );
    EXPECT_TRUE( os.init() );
    EXPECT_TRUE( os.app_launch( "TODO" ) );
    os.state_->boot_active = false;
    EXPECT_EQ( hooks.restarts, 0 );

    auto& app = os.state_->apps[os.state_->current_app];
    PocketOSAppContext todo( &os, "TODO" );
    const int w = todo.width(), h = todo.height();
    const auto kb = os.state_->silk.keyboard_bounds( os );
    auto center = [&]( int row ) { return kb.y + kb.h * ( 2 * row + 1 ) / 12; };
    PocketOSEvent tap{};

    tap.type = PocketOSEventType::Tap;

    auto press = [&]( int x, int y ) {
        tap.x = x;
        tap.y = y;
        EXPECT_EQ( pocketos::dispatch_shell_event( os, tap ), pocketos::SilkDispatchResult::Handled );
    };
    app.update( todo );
    press( w / 2, h - 30 );
    app.update( todo );
    press( w / 20, center( 2 ) ); // Q
    press( 9 * w / 10, center( 5 ) ); // Done
    EXPECT_EQ( hooks.restarts, 0 );
}

TEST( TODO_PortableCodecMigrationAndCalendar ) {
    using namespace pocketos_todo;
    Database db{}, decoded{};
    uint8_t bytes[encoded_bytes] = {};
    auto& item = db.items[0];

    item.used = 1;
    item.bucket = Bucket::Delegated;
    item.reminder_days = 3;
    strcpy( item.text, "Delegated task" );

    const int day = pocketos_calendar::day_number( 2026, 12, 30 );
    EXPECT_EQ( pocketos_calendar::day_number( 2027, 1, 2 ), day + 3 );
    EXPECT_EQ( pocketos_calendar::day_number( 2026, 2, 29 ), -1 );
    EXPECT_TRUE( pocketos_calendar::day_number( 2028, 2, 29 ) > 0 );
    EXPECT_FALSE( arm( item, -1 ) );
    EXPECT_TRUE( arm( item, day ) );
    EXPECT_FALSE( arm( item, day + 1 ) );
    EXPECT_FALSE( due( item, day + 2 ) );
    EXPECT_TRUE( due( item, day + 3 ) );
    EXPECT_FALSE( due( item, -1 ) );
    EXPECT_EQ( remaining( item, day + 2 ), 1 );
    encode( db, bytes );
    EXPECT_EQ( bytes[4], 2 );
    EXPECT_TRUE( decode( decoded, bytes, sizeof( bytes ) ) );
    EXPECT_EQ( decoded.items[0].deadline, item.deadline );
    EXPECT_STREQ( decoded.items[0].text, "Delegated task" );
    bytes[8 + 8] ^= 1;
    EXPECT_FALSE( decode( decoded, bytes, sizeof( bytes ) ) );
    bytes[8 + 8] ^= 1;
    EXPECT_FALSE( decode( decoded, bytes, sizeof( bytes ) - 1 ) );
    bytes[4] = 1;
    write32( bytes + 12, 0xdeadbeefu );
    write32( bytes + encoded_bytes - 4, checksum( bytes ) );
    EXPECT_TRUE( decode( decoded, bytes, sizeof( bytes ) ) );
    EXPECT_EQ( decoded.items[0].deadline, 0u );
    EXPECT_STREQ( decoded.items[0].text, "Delegated task" );
    EXPECT_TRUE( arm( decoded.items[0], day ) );
    EXPECT_FALSE( due( decoded.items[0], day ) );
    bytes[9] = 255;
    write32( bytes + encoded_bytes - 4, checksum( bytes ) );
    EXPECT_FALSE( decode( decoded, bytes, sizeof( bytes ) ) );
}

TEST( TODO_CheckedStorageAndBackgroundReminder ) {
    using R = PocketOSStorageReadResult;
    TestPlatformState hooks;
    PocketOSPlatform platform = make_platform( hooks );

    platform.storage_read_checked = []( void*, const char*, void* out, size_t cap, size_t* n ) {
        using namespace pocketos_todo;
        if ( cap < encoded_bytes ) return R::BufferTooSmall;

        Database db{};
        auto& item = db.items[0];

        item.used = 1;
        item.bucket = Bucket::Delegated;
        item.reminder_days = 1;
        strcpy( item.text, "Background task" );
        arm( item, pocketos_calendar::day_number( 2026, 12, 18 ) );
        encode( db, static_cast<uint8_t*>( out ) );
        *n = encoded_bytes;
        return R::Ok;
    };
    platform.storage_write = []( void* u, const char*, const void*, size_t ) {
        ++fixture( u ).restarts;
        return true;
    };

    PocketOS os( platform );
    EXPECT_TRUE( os.init() );

    auto& hw = os.state_->hw;
    hw.rtc_ready = true;
    hw.rtc_year = 2026;
    hw.rtc_month = 12;
    hw.rtc_day = 19;

    pocketos::ServiceContext dt( &os, "DATETIME" );
    pocketos::service_datetime_update( dt );
    EXPECT_STREQ( os.state_->apps[os.state_->current_app].id, "LAUNCHER" );
    EXPECT_TRUE( os.state_->silk.view().alert_active );
    EXPECT_STREQ( os.state_->silk.view().alert_title, "WAITING DUE" );
    EXPECT_EQ( hooks.restarts, 0 );
    hooks.ms += 6000;
    os.state_->graphics.begin_frame();
    os.state_->silk.render( os );
    EXPECT_FALSE( os.state_->silk.view().alert_active );
    pocketos::service_datetime_update( dt );
    EXPECT_FALSE( os.state_->silk.view().alert_active );

    uint8_t buf[8];
    size_t n = 0;

    EXPECT_EQ(
        os.app_storage_read_checked( "HELLO", "apps/todo.dat", buf, sizeof( buf ), &n ), R::AccessDenied );
    EXPECT_EQ(
        os.app_storage_read_checked( "TODO", "apps/todo.dat", buf, sizeof( buf ), &n ), R::BufferTooSmall );
}

TEST( TODO_AmbiguousReadFailureNeverOverwrites ) {
    TestPlatformState hooks;
    PocketOSPlatform platform = make_platform( hooks );

    platform.storage_read = []( void*, const char*, void*, size_t, size_t* n ) {
        *n = 0;
        return false;
    };
    platform.storage_write = []( void* u, const char*, const void*, size_t ) {
        ++fixture( u ).restarts;
        return true;
    };

    PocketOS os( platform );
    EXPECT_TRUE( os.init() );
    EXPECT_TRUE( os.app_launch( "TODO" ) );
    os.state_->boot_active = false;

    auto& app = os.state_->apps[os.state_->current_app];
    PocketOSAppContext todo( &os, "TODO" );
    const int w = todo.width(), h = todo.height();
    const auto kb = os.state_->silk.keyboard_bounds( os );
    auto center = [&]( int row ) { return kb.y + kb.h * ( 2 * row + 1 ) / 12; };
    PocketOSEvent tap{};

    tap.type = PocketOSEventType::Tap;

    auto press = [&]( int x, int y ) {
        tap.x = x;
        tap.y = y;
        EXPECT_EQ( pocketos::dispatch_shell_event( os, tap ), pocketos::SilkDispatchResult::Handled );
    };
    app.update( todo );
    press( w / 2, h - 30 );
    app.update( todo );
    press( w / 20, center( 2 ) );
    press( 9 * w / 10, center( 5 ) );
    EXPECT_EQ( hooks.restarts, 0 );

    size_t n = 0;
    EXPECT_EQ( todo.read_file_checked( "apps/todo.dat", &tap, sizeof( tap ), n ),
        PocketOSStorageReadResult::IoError );
}

TEST( Release_ColorKeySpriteAndHomeGesture ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;
    const uint16_t pixels[] = { 0xF81F, 0xFFFF, 0x0000, 0x07E0 };
    const PocketOSSurface surface = { PocketOSSurfaceFormat::RGB565, 2, 2, sizeof( pixels ), pixels };
    const PocketOSImage image = { PocketOSImageType::RGB565, &surface };

    s->graphics.begin_frame();
    s->graphics.clear( 0x1234 );
    s->graphics.image_colorkey( image, 10, 10, 8, 8, 0xF81F, false, false, 20 );
    EXPECT_EQ( s->graphics.pixels()[10 * s->graphics.width() + 10], 0x1234 );

    // Isolate the same color-key mechanism from lifecycle and rotation.
    // Transparent magenta must preserve the initial background, including
    // outside the destination rectangle; black is not transparent.
    constexpr uint16_t B = 0x1234, W = 0xFFFF, K = 0x0000, G = 0x07E0;
    constexpr uint16_t expected[] = { B, B, B, B, B, B, W, B, B, K, G, B, B, B, B, B };
    uint16_t fb[16] = {};
    pocketos::Graphics sprite;

    sprite.attach( fb, 16, 4, 4 );
    sprite.clear( B );
    sprite.image_colorkey( image, 1, 1, 2, 2, 0xF81F );
    EXPECT_TRUE( graphics_test::matches_rgb565( fb, 16, 4, 4, 4, expected ) );

    constexpr uint16_t flipped[] = { B, B, B, B, B, W, B, B, B, G, K, B, B, B, B, B };
    sprite.clear( B );
    sprite.image_colorkey( image, 1, 1, 2, 2, 0xF81F, true );
    EXPECT_TRUE( graphics_test::matches_rgb565( fb, 16, 4, 4, 4, flipped ) );
    EXPECT_TRUE( pocketos::shell_launch_app( *os, "CORE" ) );
    s->silk.finish_motion( *os );

    PocketOSEvent home;
    home.type = PocketOSEventType::SwipeUp;
    home.y = 100;
    home.dy = home.y - ( s->graphics.height() - 1 );
    pocketos::dispatch_shell_event( *os, home );
    EXPECT_STREQ( s->apps[s->current_app].id, "LAUNCHER" );
}

TEST( DriverVideo_CoreGraphicsBlitsRGB565 ) {
    TestPlatformState st;
    auto os = make_os( st );

    st.blits = 0;

    auto& s = *os->state_;
    s.graphics.begin_frame();
    s.graphics.pixel( 10, 11, 0xF800 );
    pocketos::driver_video_present( *os );
    EXPECT_EQ( st.blits, 1 );
    EXPECT_EQ( st.last_x, 10 );
    EXPECT_EQ( st.last_y, 11 );
    EXPECT_EQ( st.last_w, 1 );
    EXPECT_EQ( st.last_h, 1 );
    EXPECT_EQ( st.last_stride, 368 );
    EXPECT_EQ( s.hw.video_bytes_last, 2u );

    // The entire transmitted rectangle, not only its damage metadata.
    // Use a deliberately padded source stride, like every partial scanout.
    constexpr uint16_t B = 0x0000, R = 0xF800, G = 0x07E0;
    constexpr uint16_t expected[] = { R, R, G, R, R, G };
    auto& g = s.graphics;

    g.clear( B );
    g.begin_frame();
    g.fill_rect( 1, 1, 2, 2, R );
    g.fill_rect( 3, 1, 1, 2, G );
    st.blits = 0;
    EXPECT_TRUE( pocketos::driver_video_present( *os ) );
    EXPECT_EQ( st.blits, 1 );
    EXPECT_EQ( st.last_x, 1 );
    EXPECT_EQ( st.last_y, 1 );
    EXPECT_EQ( st.last_w, 3 );
    EXPECT_EQ( st.last_h, 2 );
    EXPECT_EQ( st.last_stride, 368 );
    EXPECT_EQ( s.hw.video_bytes_last, 12u );

    constexpr size_t offset = 368 + 1;
    EXPECT_TRUE( st.last_pixels == st.fb.data() + offset );

    if ( st.last_pixels == st.fb.data() + offset )
        EXPECT_TRUE(
            graphics_test::matches_rgb565( st.last_pixels, st.fb.size() - offset, 3, 2, 368, expected ) );
}

TEST( DriverVideo_PublishesFpsAndLastFrameTime ) {
    TestPlatformState st;
    auto os = make_os( st );

    for ( int i = 0; i < 60; ++i ) {
        st.ms += 20;
        st.us = st.ms * 1000;
        os->loop();
    }

    auto* s = os->state_;
    EXPECT_EQ( (int)( s->driver_registry.get_float( "/VIDEO/fps" ) + 0.5f ), 50 );
    EXPECT_EQ( (int)( s->driver_registry.get_float( "/VIDEO/frame_ms" ) + 0.5f ), 20 );
    EXPECT_EQ( (int)( s->service_registry.get_float( "/VIDEO/fps" ) + 0.5f ), 50 );
    EXPECT_EQ( (int)( s->service_registry.get_float( "/VIDEO/frame_ms" ) + 0.5f ), 20 );
}

TEST( RenderProfiler_ExclusiveStagesAndTimerWrap ) {
    using namespace pocketos;
    using P = ProfileStage;
    RenderProfiler recorder;

    recorder.begin( UINT32_MAX - 100 );
    recorder.accumulate( P::Platform, 5 );
    recorder.accumulate( P::Platform, 6 );
    recorder.accumulate( P::Console, 2 );
    recorder.accumulate( P::Driver, 3 );
    recorder.accumulate( P::Service, 4 );
    recorder.accumulate( P::PreDraw, 5 );
    recorder.accumulate( P::App, 20 );
    recorder.accumulate( P::Silk, 6 );
    recorder.accumulate( P::Present, 30 );
    recorder.note( PocketOSRenderStage::Fenix, 999 ); // ignored outside app update
    recorder.begin_app();
    recorder.note( PocketOSRenderStage::Rasta, 7 );
    recorder.note( PocketOSRenderStage::Fenix, 9 );

    auto& d = recorder.present;
    d.valid_mask = PocketOSPresentProfile::Rotate | PocketOSPresentProfile::Copy |
        PocketOSPresentProfile::Submit | PocketOSPresentProfile::Fence;
    d.rotate_us = 5;
    d.rotate_path = 2;
    d.submit_us = 10;
    d.fence_us = 12;

    static constexpr char APP[] = "FENIX";
    recorder.complete( RenderProfiler::LastApp, APP, 270, 100, 50 );

    const auto& w = recorder.selected( 0 );
    auto last = [&]( P p ) { return w.stages[profile_index( p )].last; };

    EXPECT_EQ( w.samples, 1u );
    EXPECT_EQ( w.orientation, 270 );
    EXPECT_EQ( w.rotate_path, 2 );
    EXPECT_EQ( last( P::Total ), 151 );
    EXPECT_EQ( last( P::Platform ), 11 );
    EXPECT_EQ( last( P::AppOther ), 4 );
    EXPECT_EQ( last( P::Other ), 70 );
    EXPECT_EQ( last( P::PresentOther ), 3 );
    EXPECT_EQ( last( P::Cache ), -1 );
    EXPECT_EQ( last( P::Copy ), 0 );
    EXPECT_EQ( last( P::Kehmra ), -1 );
    EXPECT_EQ( last( P::Fenix ), 9 );

    // Invalid child timings cannot exceed the measured parent.
    ProfileSample invalid;
    invalid[P::Present] = 10;
    invalid.present( d );
    EXPECT_EQ( invalid[P::Rotate], -1 );
    EXPECT_EQ( invalid[P::PresentOther], -1 );

    // A held capture is separate from ongoing SYSTEM and launcher frames.
    recorder.begin_app();
    recorder.accumulate( P::App, 8 );
    recorder.complete( RenderProfiler::Launcher, "LAUNCHER", 0, 200, 70 );
    recorder.begin_app();
    recorder.accumulate( P::App, 2 );
    recorder.complete( RenderProfiler::SystemOrBoot, "SYSTEM", 0, 220, 90 );
    EXPECT_STREQ( recorder.selected( 0 ).app, "SYSTEM" );
    EXPECT_STREQ( recorder.selected( 1 ).app, "FENIX" );
    EXPECT_STREQ( recorder.selected( 2 ).app, "LAUNCHER" );
    EXPECT_EQ( recorder.selected( 1 ).stages[profile_index( P::Total )].last, 151 );
}

TEST( RenderProfiler_StatsAndPathChangeStartFreshWindow ) {
    using namespace pocketos;
    using P = ProfileStage;
    ProfileWindow w;
    ProfileSample a, b;
    static constexpr char APP[] = "FENIX";

    a[P::Total] = 100;
    a[P::App] = 40;
    a.rotate_path = 2;
    b = a;
    b[P::Total] = 130;
    b[P::App] = 70;
    w.add( APP, 0, 100, a, true, 1 );
    w.add( APP, 0, 200, b, false, 2 );

    auto& total = w.stages[profile_index( P::Total )];
    EXPECT_EQ( w.samples, 2u );
    EXPECT_EQ( total.last, 130 );
    EXPECT_EQ( total.average( w.samples ), 115 );
    EXPECT_EQ( total.maximum(), 130 );
    b.rotate_path = 1;
    w.add( APP, 0, 300, b, false, 3 );
    EXPECT_EQ( w.samples, 1u );
    EXPECT_EQ( total.average( w.samples ), 130 );
    w.add( APP, 90, 350, a, false, 4 );
    EXPECT_EQ( w.samples, 1u );
    EXPECT_EQ( total.maximum(), 100 );
    w.add( APP, 90, 1400, b, false, 5 );
    EXPECT_EQ( w.samples, 1u ); // reset on path/window
    EXPECT_EQ( w.stages[profile_index( P::Rotate )].maximum(), -1 );
}

TEST( RenderProfiler_CoreAndVideoRegistryPreserveCaptureAndRejectInvalidWrites ) {
    using namespace pocketos;
    using P = ProfileStage;
    TestPlatformState st;
    auto p = make_platform( st );

    p.update = []( void* u, PocketOSPlatformState* ) { fixture( u ).us += 11; };
    p.video_blit_rgb565 = []( void* u, int, int, int, int, const uint16_t*, int ) {
        fixture( u ).us += 100;
        ++fixture( u ).blits;
    };
    p.video_present_profile = []( void* u, PocketOSPresentProfile* d ) {
        if ( !fixture( u ).accept_pcm ) return false;
        d->valid_mask =
            PocketOSPresentProfile::Rotate | PocketOSPresentProfile::Submit | PocketOSPresentProfile::Fence;
        d->rotate_path = 2;
        d->rotate_us = 20;
        d->submit_us = 30;
        d->fence_us = 40;
        return true;
    };

    PocketOS os( p );
    EXPECT_TRUE( os.init() );
    os.state_->boot_active = false;
    os.set_animations_enabled( false );
    os.set_core_mode( PocketOSCoreMode::NoBrakes );
    EXPECT_TRUE( os.app_launch( "HELLO" ) );
    os.state_->silk.finish_motion( os );
    st.ms = 20;
    st.us = 20000;
    os.loop();

    const auto& w = os.state_->render_profiler.selected( 1 );
    EXPECT_STREQ( w.app, "HELLO" );

    auto last = [&]( P stage ) { return w.stages[profile_index( stage )].last; };
    int sum = 0;

    for ( unsigned i = profile_index( P::Platform ); i <= profile_index( P::Other ); ++i )
        sum += w.stages[i].last;

    EXPECT_EQ( last( P::Total ), sum );
    EXPECT_EQ( last( P::Platform ), 11 );
    EXPECT_TRUE( last( P::Present ) >= 100 );
    EXPECT_EQ( last( P::Rotate ), 20 );
    EXPECT_EQ( last( P::DmaWait ), 40 );
    EXPECT_EQ( last( P::Cache ), -1 );
    EXPECT_EQ( last( P::PresentOther ), last( P::Present ) - 90 );

    PocketOSAppContext c( &os, "SYSTEM" );
    EXPECT_FALSE( os.app_service_set_checked( "VIDEO", "profile_rotate_us", PocketOSValue::integer( 0 ) ) );
    EXPECT_FALSE( os.app_service_set_checked( "VIDEO", "profile_mode", PocketOSValue::integer( 3 ) ) );
    EXPECT_TRUE( os.app_service_set_checked( "VIDEO", "profile_mode", PocketOSValue::integer( 1 ) ) );

    // Setting controls doesn't fake publication of the captured source.
    EXPECT_EQ( c.service_int( "VIDEO", "profile_snapshot_mode" ), 0 );

    ServiceContext service( &os, "VIDEO" );
    service_video_update( service );
    EXPECT_EQ( c.service_int( "VIDEO", "profile_snapshot_mode" ), 1 );
    EXPECT_STREQ( c.service_string( "VIDEO", "profile_app" ), "HELLO" );
    EXPECT_EQ( c.service_int( "VIDEO", "profile_rotate_us" ), 20 );
    EXPECT_EQ( c.service_int( "VIDEO", "profile_rotate_avg_us" ), 20 );
    EXPECT_EQ( c.service_int( "VIDEO", "profile_rotate_peak_us" ), 20 );

    const auto count = os.state_->frame_count;
    st.accept_pcm = false;
    st.ms += 20;
    st.us += 20000;
    os.loop();
    EXPECT_EQ( os.state_->frame_count, count ); // failed qualified submission not counted
    EXPECT_EQ( last( P::Rotate ), -1 );

    // Launch through HOME with the inverse reveal enabled. The logical
    // destination is CORE, but only SILK/outgoing launcher pixels are drawn.
    // The last measured app must remain HELLO, not a fictitious CORE sample.
    st.accept_pcm = true;
    EXPECT_TRUE( os.app_launch( "LAUNCHER" ) );
    st.ms += 20;
    st.us += 20000;
    os.loop();
    EXPECT_STREQ( os.state_->render_profiler.selected( 0 ).app, "LAUNCHER" );
    os.set_animations_enabled( true );
    EXPECT_TRUE( os.app_launch( "CORE" ) );
    EXPECT_TRUE( os.state_->silk.view().launcher_departure );
    st.ms += 20;
    st.us += 20000;
    os.loop();
    EXPECT_STREQ( os.state_->render_profiler.selected( 0 ).app, "SILK" );
    EXPECT_STREQ( os.state_->render_profiler.selected( 1 ).app, "HELLO" );
    EXPECT_EQ( os.state_->service_registry.rejected_writes(), 0u );
}

TEST( DriverVideo_LandscapeReattachesFramebufferWithLogicalDimensions ) {
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* state = os->state_;
    pocketos::DriverContext video( os.get(), "VIDEO" );

    state->driver_registry.set( "/VIDEO/orientation", PocketOSValue::integer( 90 ), platform.ms );
    pocketos::driver_video_update( video );
    EXPECT_EQ( state->graphics.width(), 448 );
    EXPECT_EQ( state->graphics.height(), 368 );
    EXPECT_EQ( platform.orientation, 90 );

    state->graphics.begin_frame();
    state->graphics.clear( 0x1234 );
    EXPECT_TRUE( pocketos::driver_video_present( *os ) );
    EXPECT_EQ( platform.last_w, 448 );
    EXPECT_EQ( platform.last_h, 368 );
    EXPECT_EQ( platform.last_stride, 448 );

    state->driver_registry.set( "/VIDEO/orientation", PocketOSValue::integer( 0 ), platform.ms );
    pocketos::driver_video_update( video );
    EXPECT_EQ( state->graphics.width(), 368 );
    EXPECT_EQ( state->graphics.height(), 448 );
    EXPECT_EQ( platform.orientation, 0 );
}


// Batch 13: final two RC1 tests/pocket_os_performance.cpp.
// Original assertions retained, REPL output renamed CONSOLE.
namespace {
uint32_t PERFORMANCE_CLOCK = 0;

uint32_t benchmark_clock( void* ) {
    PERFORMANCE_CLOCK += 2500;
    return PERFORMANCE_CLOCK;
}

bool performance_output_has( const PocketOS& os, const char* expected ) {
    for ( size_t index = 0; index < pocket_os_console_output_count( os ); ++index ) {
        const char* line = pocket_os_console_output_line( os, index );
        if ( line && strstr( line, expected ) ) return true;
    }
    return false;
}
}


TEST( PerformanceSuite_ProfilesCompleteManifestAndFormatsRates ) {
    static PocketOSPerformanceSuite suite;
    PERFORMANCE_CLOCK = 0;
    suite.reset();
    EXPECT_EQ( suite.total_count(), static_cast<size_t>( 31 ) );

    while ( suite.run_next( benchmark_clock ) ) {
    }

    EXPECT_TRUE( suite.finished() );
    EXPECT_EQ( suite.result_count(), suite.total_count() );
    EXPECT_STREQ( suite.result( 0 )->category, "Memory" );
    EXPECT_STREQ( suite.result( 0 )->name, "alloc" );
    EXPECT_STREQ( suite.result( 1 )->name, "free" );
    EXPECT_STREQ( suite.result( 12 )->name, "draw_pixel" );
    EXPECT_STREQ( suite.result( 13 )->name, "draw_line" );

    for ( size_t index = 0; index < suite.result_count(); ++index ) {
        const PocketOSPerformanceResult* result = suite.result( index );
        EXPECT_TRUE( result != nullptr );
        EXPECT_TRUE( result->operations > 0 );
        EXPECT_TRUE( result->elapsed_us > 0 );
        EXPECT_TRUE( result->per_second > 0.0f );
    }

    char line[80];
    pocket_os_performance_format( *suite.result( 12 ), line, sizeof( line ) );
    EXPECT_TRUE( strstr( line, "draw_pixel" ) != nullptr );
    EXPECT_TRUE( strstr( line, "/ sec." ) != nullptr );
}

TEST( PerformanceApp_RunsOnTargetAndPrintsCompletedReport ) {
    TestPlatformState platform;
    auto os = make_os( platform );

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "PERF" ) );

    PocketOSApp& app = os->state_->apps[os->state_->current_app];
    EXPECT_STREQ( app.id, "PERF" );
    EXPECT_EQ( app.quick_action_count, 2 );

    PocketOSAppContext context( os.get(), app.id );

    for ( int index = 0; index < 31; ++index ) {
        platform.us += 100;
        os->state_->graphics.begin_frame();
        app.update( context );
    }

    EXPECT_TRUE( performance_output_has( *os, "PocketOS performance results:" ) );
    EXPECT_TRUE( performance_output_has( *os, "Memory:" ) );
    EXPECT_TRUE( performance_output_has( *os, "Gfx:" ) );
    EXPECT_TRUE( performance_output_has( *os, "draw_pixel" ) );
    EXPECT_TRUE( performance_output_has( *os, "Benchmarks: 31 / 31" ) );
}

#define POCKETOS_VM_INSTANCE_EMBEDDED_TESTS
#include "../vm_instance.cpp"
#undef POCKETOS_VM_INSTANCE_EMBEDDED_TESTS

int main() {
    return run_tests();
}

TEST( DisplayProfiles_RotationAndTypography ) {
    using namespace pocketos;
    const int widths[] = { 128, 240, 320, 800, 1280, 1920 };
    const int heights[] = { 64, 135, 240, 480, 720, 1080 };
    const int normal[] = { 8, 10, 12, 16, 30, 24 };
    const int tiles[] = { 16, 40, 56, 96, 168, 144 };

    for ( int i = 0; i < 6; ++i ) {
        const auto a = display_tokens( widths[i], heights[i] );
        const auto b = display_tokens( heights[i], widths[i] );

        EXPECT_EQ( a.normal_font, normal[i] );
        EXPECT_EQ( a.tile, tiles[i] );
        EXPECT_EQ( a.tile, b.tile );
        EXPECT_EQ( a.normal_font, b.normal_font );
        EXPECT_EQ( a.titlebar, b.titlebar );
    }
}

TEST( StorageStreams_PolicyAndUnsupportedBackend ) {
    TestPlatformState hooks;
    PocketOSPlatform platform = make_platform( hooks );
    PocketOS os( platform );

    EXPECT_TRUE( os.init() );

    PocketOSAppContext store( &os, "APPSTORE" ), denied( &os, "HELLO" );
    File* file = nullptr;
    using R = File::Result;
    using M = File::Mode;

    EXPECT_TRUE( pocket_os_open_file( denied, "x", M::Read, file ) == R::AccessDenied );
    EXPECT_TRUE( file == nullptr );
    EXPECT_TRUE( pocket_os_open_file( store, "x", M::Read, file ) == R::NotSupported );
    EXPECT_TRUE( file == nullptr );

    const char* invalid[] = { "", "/x", "../x", "a/../x", "a//x", "a/", "a\\x", "C:x", ".", "a/." };

    for ( const char* path : invalid ) {
        EXPECT_TRUE( pocket_os_open_file( store, path, M::Read, file ) == R::InvalidArgument );
        EXPECT_TRUE( file == nullptr );
    }

    EXPECT_TRUE( pocket_os_open_file( store, "x", static_cast<M>( 255 ), file ) == R::InvalidArgument );
}

#include "apps/app_store/layout.h"
#include "apps/app_store/catalog_snapshot.h"
TEST( Store_SnapshotAndResponsiveGeometry ) {
    using namespace pocketos_store;
    namespace data = pocketos_store_snapshot;
    EXPECT_TRUE( data::app_count >= 1u );
    EXPECT_TRUE( data::chapter_count >= 1u );
    EXPECT_EQ( strlen( data::revision ), 40u );
    EXPECT_STREQ( data::apps[0].format, "raith-web-v1" );
    EXPECT_TRUE( data::chapters[0].length > 1000u );
    EXPECT_TRUE( strstr( data::chapters[0].body, "Vincent Teuben." ) != nullptr );

    const int widths[] = { 128, 240, 320, 368, 448, 480, 800, 1280, 1920 };
    const int heights[] = { 64, 135, 240, 448, 368, 800, 480, 720, 1080 };

    for ( size_t i = 0; i < sizeof( widths ) / sizeof( widths[0] ); ++i ) {
        Layout l( widths[i], heights[i] );
        const Rect boxes[] = { l.hero(), l.section(), l.card(), l.open(), l.create(), l.chronicles(),
            l.footer(), l.back(), l.screen_title(), l.chapter_title(), l.chapter_meta(), l.text(), l.prev(),
            l.next(), l.position(), l.details_text(), l.diagnostics(), l.diagnostics_status(), l.fetch(),
            l.run() };

        for ( const auto r : boxes ) {
            EXPECT_TRUE( r.x >= 0 && r.y >= l.top && r.w > 0 && r.h > 0 );
            EXPECT_TRUE( r.x + r.w <= l.w && r.y + r.h <= l.h );
        }

        EXPECT_FALSE( l.create().contains( l.chronicles().x, l.chronicles().y ) );
        EXPECT_FALSE( l.text().contains( l.next().x, l.next().y ) );
        EXPECT_TRUE( l.card().contains( l.open().x, l.open().y ) );
    }
}

TEST( Store_DisabledCreateAndReadOnlyNativeChronicles ) {
    TestPlatformState st;
    auto os = make_os( st );

    EXPECT_TRUE( pocketos::shell_launch_app( *os, "APPSTORE" ) );

    PocketOSApp& app = os->state_->apps[os->state_->current_app];
    PocketOSAppContext context( os.get(), app.id );

    EXPECT_STREQ( app.manifest.display_name, "Store" );

    const pocketos_store::Layout l( context.width(), context.height() );
    const auto render = [&]() {
        os->state_->graphics.begin_frame();
        app.update( context );
        return st.fb;
    };
    const auto tap = [&]( pocketos_store::Rect r, int16_t dy = 0 ) {
        PocketOSEvent e{};
        e.type = PocketOSEventType::Tap;
        e.x = static_cast<int16_t>( r.x + r.w / 2 );
        e.y = static_cast<int16_t>( r.y + r.h / 2 );
        e.dy = dy;
        return app.event( context, e );
    };
    const auto home = render();

    EXPECT_FALSE( tap( l.create() ) );
    EXPECT_TRUE( home == render() );
    EXPECT_TRUE( tap( l.chronicles() ) );

    const auto first = render();
    EXPECT_TRUE( first != home );
    EXPECT_TRUE( tap( l.next() ) );

    const auto next = render();
    EXPECT_TRUE( next != first );
    EXPECT_TRUE( tap( l.prev() ) );
    EXPECT_TRUE( first == render() );

    // Dragging/releasing across a page button cannot activate it.
    EXPECT_FALSE( tap( l.next(), static_cast<int16_t>( l.next().h + 1 ) ) );
    EXPECT_TRUE( first == render() );
    EXPECT_TRUE( tap( l.back() ) );
    EXPECT_TRUE( home == render() );
    EXPECT_TRUE( tap( l.open() ) );

    const auto details = render();
    EXPECT_TRUE( details != home );
    EXPECT_STREQ( os->state_->apps[os->state_->current_app].id, "APPSTORE" );
    EXPECT_TRUE( tap( l.diagnostics() ) );
    EXPECT_TRUE( render() != details );
    EXPECT_TRUE( tap( l.back() ) );
    EXPECT_TRUE( details == render() );
    EXPECT_TRUE( tap( l.back() ) );
    EXPECT_TRUE( home == render() );
    os->state_->theme_dark = true;

    auto black = render();
    EXPECT_TRUE( black != home );

    // Sample app content outside cards; stock dark Store body is pure black.
    EXPECT_EQ( black[0], 0u );
    os->state_->dark.color[pocketos::ThemeBackgroundLow] = 0x1234;

    const auto custom = render();
    EXPECT_EQ( custom[0], 0x1234u );
}

#include "boot_wordmark_cases.h"

TEST( Graphics_FilteredGlyphCacheEvictionPreservesCompleteFrame ) {
    using namespace pocketos;
    constexpr int W = 240, H = 120;
    constexpr uint16_t BG = 0x9d73, INK = 0x18e3;
    uint16_t first[W * H] = {}, again[W * H] = {};
    Graphics g;

    g.attach( first, W * H, W, H );
    g.clear( BG );
    g.text_at_height( 2, 2, PocketOSTextSize::Normal, 16, INK, "PocketOS 800x480" );
    g.text_at_height( 3, 27, PocketOSTextSize::Normal, 24, INK, "Hello World!" );
    g.text_at_height( 3, 55, PocketOSTextSize::Big, 40, INK, "123" );
    g.attach( again, W * H, W, H );

    // Exercise cache eviction and cross-height/font key collisions first.
    for ( int h : { 12, 16, 20, 24, 40, 48 } ) {
        g.clear( BG );
        g.text_at_height( 0, 0, PocketOSTextSize::Small, h, INK,
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789" );
    }

    g.clear( BG );
    g.text_at_height( 2, 2, PocketOSTextSize::Normal, 16, INK, "PocketOS 800x480" );
    g.text_at_height( 3, 27, PocketOSTextSize::Normal, 24, INK, "Hello World!" );
    g.text_at_height( 3, 55, PocketOSTextSize::Big, 40, INK, "123" );

    // This is a cache consistency integration check, not an independent glyph
    // oracle; exact raster tests above separately verify the renderer.
    EXPECT_TRUE( graphics_test::matches_rgb565( again, W * H, W, H, W, first ) );
}

TEST( Graphics_FilteredGlyphCacheStaysExactOverFramesWithMoreGlyphsThanSlots ) {
    using namespace pocketos;

    // Two pictures take turns. The first has 186 glyphs of three heights,
    // more than any cache profile has slots. The second has 73, some with the
    // height and the characters of the first in the other font. Over the
    // frames glyphs share slots, move to idle ones and come back after frames
    // of other text. Every frame must equal the first frame of its picture.
    // A consistency check like the one above, not a glyph oracle.
    constexpr int W = 768, H = 64;
    constexpr uint16_t BG = 0x9d73, INK = 0x18e3;
    const char* line = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    std::vector<uint16_t> expected[2], frame( W * H );
    Graphics g;
    const auto draw = [&]( int picture ) {
        // Cleared before the frame begins: its damage is that of the text.
        g.clear( BG );
        g.begin_frame();

        if ( picture == 0 ) {
            g.text_at_height( 1, 1, PocketOSTextSize::Small, 12, INK, line );
            g.text_at_height( 1, 15, PocketOSTextSize::Small, 16, INK, line );
            g.text_at_height( 1, 33, PocketOSTextSize::Normal, 20, INK, line );
        } else {
            g.text_at_height( 1, 1, PocketOSTextSize::Big, 40, INK, "0123456789:" );
            g.text_at_height( 1, 44, PocketOSTextSize::Normal, 16, INK, line );
        }

        // The longest line ends before the right edge: every glyph is whole.
        EXPECT_TRUE( g.damage().valid );
        EXPECT_TRUE( g.damage().x + g.damage().w < W );
    };

    // Whatever earlier text left in the cache has been idle for two frames.
    g.begin_frame();
    g.begin_frame();

    for ( int picture = 0; picture < 2; ++picture ) {
        expected[picture].resize( W * H );
        g.attach( expected[picture].data(), expected[picture].size(), W, H );
        draw( picture );
    }

    g.attach( frame.data(), frame.size(), W, H );

    const int order[] = { 0, 0, 1, 1, 1, 0, 1, 0, 0 };

    for ( const int picture : order ) {
        draw( picture );
        EXPECT_TRUE( graphics_test::matches_rgb565(
            frame.data(), frame.size(), W, H, W, expected[picture].data(), expected[picture].size() ) );
    }
}

TEST( Graphics_NativeHeightGlyphClipsAtEveryEdgeFirstAndRepeated ) {
    using namespace pocketos;

    // One glyph at the height of its atlas cell, so that the expected pixels
    // are the packed atlas samples themselves. Each position is drawn twice:
    // with a glyph cache the second drawing comes from the cache.
    const auto& font = pocket_os_system_font( PocketOSTextSize::Small );

    EXPECT_EQ( font.atlas->format == PocketOSSurfaceFormat::Mask2Bpp, true );

    const int cw = font.cell_width, ch = font.cell_height;
    const int W = cw + 4, H = ch + 4;
    constexpr uint16_t BG = 0x1234, INK = 0xFFFF, FRONT = 0xA55A, BACK = 0x5AA5;
    const int index = 'W' - font.char_start;
    const int ax = ( index % font.atlas_columns ) * cw, ay = ( index / font.atlas_columns ) * ch;
    const auto* atlas = static_cast<const uint8_t*>( font.atlas->data );
    const auto sample = [&]( int x, int y ) {
        const size_t p = static_cast<size_t>( ay + y ) * font.atlas->width + ax + x;
        return unsigned( ( atlas[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3u ) * 85u;
    };
    std::vector<uint16_t> memory( static_cast<size_t>( W ) * H + 2, BG );

    memory.front() = FRONT;
    memory.back() = BACK;

    Graphics g;
    g.attach( memory.data() + 1, memory.size() - 2, W, H );

    const int positions[][2] = { { 2, 2 }, { -3, 2 }, { W - 4, 1 }, { 1, -5 }, { 2, H - 6 }, { -2, -3 },
        { W - 3, H - 4 }, { -cw, 1 }, { W, 1 }, { 1, -ch }, { 1, H } };

    for ( const auto& position : positions ) {
        const int x = position[0], y = position[1];
        std::vector<uint16_t> expected( static_cast<size_t>( W ) * H, BG );

        for ( int dy = 0; dy < ch; ++dy )
            for ( int dx = 0; dx < cw; ++dx ) {
                const int px = x + dx, py = y + dy;
                if ( px < 0 || py < 0 || px >= W || py >= H ) continue;
                expected[static_cast<size_t>( py ) * W + px] =
                    reference_blend_rgb565( BG, INK, sample( dx, dy ) );
            }

        const int left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
        const int right = x + cw < W ? x + cw : W, bottom = y + ch < H ? y + ch : H;

        for ( int pass = 0; pass < 2; ++pass ) {
            g.clear( BG );
            g.begin_frame();
            g.text_at_height( x, y, PocketOSTextSize::Small, ch, INK, "W" );
            EXPECT_TRUE( graphics_test::matches_rgb565(
                memory.data() + 1, memory.size() - 2, W, H, W, expected.data(), expected.size() ) );
            EXPECT_EQ( memory.front(), FRONT );
            EXPECT_EQ( memory.back(), BACK );

            const auto damage = g.damage();

            if ( right <= left || bottom <= top ) {
                EXPECT_FALSE( damage.valid );
            } else {
                EXPECT_TRUE( damage.valid );
                EXPECT_EQ( damage.x, left );
                EXPECT_EQ( damage.y, top );
                EXPECT_EQ( damage.w, right - left );
                EXPECT_EQ( damage.h, bottom - top );
            }
        }
    }
}


namespace {
// A frame with guard rows before and after it, for drawings that are
// clipped: a row that is drawn above or below the frame lands in a guard row.
struct GuardedFrame {
    static constexpr uint16_t GUARD = 0xA55A;
    const int width, height;
    const size_t guard, pixels;
    std::vector<uint16_t> memory;
    pocketos::Graphics graphics;

    GuardedFrame( int w, int h, int guard_rows )
        : width( w ), height( h ), guard( static_cast<size_t>( w ) * guard_rows ),
          pixels( static_cast<size_t>( w ) * h ), memory( guard + pixels + guard, GUARD ) {
        graphics.attach( memory.data() + guard, pixels, w, h );
    }

    // The frame is the expected image and every guard word is as it was.
    bool shows( const std::vector<uint16_t>& expected ) const {
        for ( size_t i = 0; i < guard; ++i ) {
            if ( memory[i] == GUARD && memory[guard + pixels + i] == GUARD ) continue;
            std::fprintf( stderr, "A guard row around the frame has changed\n" );
            return false;
        }
        return graphics_test::matches_rgb565(
            memory.data() + guard, pixels, width, height, width, expected.data(), expected.size() );
    }
};
}


TEST( Graphics_GlyphAtTwiceItsCellHeightIsTheCellWithTheMeansBetween ) {
    using namespace pocketos;

    // A glyph at twice the height of its atlas cell can be worked out by
    // hand: every other pixel is a cell pixel, and a pixel between is the
    // mean of the two or four cell pixels around it, halves rounded up. Past
    // the last cell pixel the edge of the cell repeats. The small font fits
    // a glyph cache slot at this size and the big font does not, so with a
    // cache the cached and the direct drawing are held to the same rule.
    // Each position is drawn twice: the second drawing of a cached glyph
    // comes from the cache. The first position leaves half of the glyph
    // outside the frame, so that a cache entry is first filled for a glyph
    // that is only partly visible. The guard rows are as many as the glyph
    // is high, so every row of it that is drawn outside the frame shows.
    struct Glyph {
        PocketOSTextSize size;
        char character;
    };

    const Glyph glyphs[] = {
        { PocketOSTextSize::Small, 'W' }, { PocketOSTextSize::Big, '8' }, { PocketOSTextSize::Big, ':' } };
    constexpr uint16_t BG = 0x1234, INK = 0xFFFF;

    for ( const auto& glyph : glyphs ) {
        const auto& font = pocket_os_system_font( glyph.size );
        EXPECT_EQ( font.atlas->format == PocketOSSurfaceFormat::Mask2Bpp, true );

        const int cw = font.cell_width, ch = font.cell_height, w = 2 * cw, h = 2 * ch;
        const int W = w + 5, H = h + 3;
        const int index = glyph.character - font.char_start;
        const int ax = ( index % font.atlas_columns ) * cw, ay = ( index / font.atlas_columns ) * ch;
        const auto* atlas = static_cast<const uint8_t*>( font.atlas->data );

        // The cell pixel at (x,y); past the right and the lower edge, the edge.
        const auto cell = [&]( int x, int y ) {
            if ( x >= cw ) x = cw - 1;
            if ( y >= ch ) y = ch - 1;

            const size_t p = static_cast<size_t>( ay + y ) * font.atlas->width + ax + x;
            return unsigned( ( atlas[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3u ) * 85u;
        };
        const auto alpha = [&]( int dx, int dy ) {
            const int x = dx / 2, y = dy / 2;
            if ( dx % 2 == 0 && dy % 2 == 0 ) return cell( x, y );
            if ( dy % 2 == 0 ) return ( cell( x, y ) + cell( x + 1, y ) + 1 ) / 2;
            if ( dx % 2 == 0 ) return ( cell( x, y ) + cell( x, y + 1 ) + 1 ) / 2;
            return ( cell( x, y ) + cell( x + 1, y ) + cell( x, y + 1 ) + cell( x + 1, y + 1 ) + 2 ) / 4;
        };
        GuardedFrame frame( W, H, h );
        auto& g = frame.graphics;
        const char text[] = { glyph.character, 0 };
        const int positions[][2] = { { -w / 2, -h / 2 }, { 2, 1 }, { -3, 2 }, { W - 4, 1 }, { 1, -5 },
            { 2, H - 6 }, { -2, -3 }, { W - 3, H - 4 }, { -w, 1 }, { W, 1 }, { 1, -h }, { 1, H } };

        for ( const auto& position : positions ) {
            const int x = position[0], y = position[1];
            std::vector<uint16_t> expected( static_cast<size_t>( W ) * H, BG );

            for ( int dy = 0; dy < h; ++dy )
                for ( int dx = 0; dx < w; ++dx ) {
                    const int px = x + dx, py = y + dy;
                    if ( px < 0 || py < 0 || px >= W || py >= H ) continue;
                    expected[static_cast<size_t>( py ) * W + px] =
                        reference_blend_rgb565( BG, INK, alpha( dx, dy ) );
                }

            const int left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
            const int right = x + w < W ? x + w : W, bottom = y + h < H ? y + h : H;

            for ( int pass = 0; pass < 2; ++pass ) {
                g.clear( BG );
                g.begin_frame();
                g.text_at_height( x, y, glyph.size, h, INK, text );
                EXPECT_TRUE( frame.shows( expected ) );

                const auto damage = g.damage();

                if ( right <= left || bottom <= top ) {
                    EXPECT_FALSE( damage.valid );
                } else {
                    EXPECT_TRUE( damage.valid );
                    EXPECT_EQ( damage.x, left );
                    EXPECT_EQ( damage.y, top );
                    EXPECT_EQ( damage.w, right - left );
                    EXPECT_EQ( damage.h, bottom - top );
                }
            }
        }
    }
}

TEST( Graphics_EnlargedGlyphIsTheBilinearBlendOfItsCell ) {
    using namespace pocketos;

    // Glyphs taller than their atlas cell, at heights that are no multiple of
    // it. Pixel (dx,dy) of a glyph lies at (dx*cw/w, dy*ch/h) in its cell,
    // counted down to a whole 1/256 of a cell pixel, and takes the bilinear
    // blend of the four cell pixels around that point, rounded to the
    // nearest alpha with halves up. The reference works that out per pixel
    // in floating point, which is exact here: the weights are multiples of
    // 1/256. It never divides its work over rows, steps or an ink box. The
    // first position leaves part of the glyph outside the frame, and the
    // frame has guard rows, as above.
    struct Case {
        PocketOSTextSize size;
        int height;
        char character;
    };

    const Case cases[] = {
        { PocketOSTextSize::Small, 18, 'W' }, // one more than the cell height
        { PocketOSTextSize::Small, 24, 'g' }, // the Tab5's small text
        { PocketOSTextSize::Small, 61, '@' },
        { PocketOSTextSize::Big, 34, '8' }, // one more than the cell height
        { PocketOSTextSize::Big, 48, '0' }, // the Tab5's big text
        { PocketOSTextSize::Big, 77, 'j' }, { PocketOSTextSize::Big, 116, '7' }, // the Alarm digits on a Tab5
        { PocketOSTextSize::Big, 116, '-' }, { PocketOSTextSize::Big, 116, ' ' }, // no ink at all
        { PocketOSTextSize::Normal, 84, '8' }, // System Video on Tab5 portrait
        { PocketOSTextSize::Normal, 121, '3' }, // landscape
        { PocketOSTextSize::Normal, 128, 'W' }, // large tier boundary
        { PocketOSTextSize::Normal, 129, 'W' }, // uncached fallback
    };
    constexpr uint16_t BG = 0x1234, INK = 0xFFFF;

    for ( const auto& item : cases ) {
        const auto& font = pocket_os_system_font( item.size );
        EXPECT_EQ( font.atlas->format == PocketOSSurfaceFormat::Mask2Bpp, true );

        const int cw = font.cell_width, ch = font.cell_height, h = item.height;
        const int w = ( cw * h + ch - 1 ) / ch;

        EXPECT_TRUE( h > ch );

        const int W = w + 6, H = h + 4;
        const int index = item.character - font.char_start;
        const int ax = ( index % font.atlas_columns ) * cw, ay = ( index / font.atlas_columns ) * ch;
        const auto* atlas = static_cast<const uint8_t*>( font.atlas->data );
        const auto cell = [&]( int x, int y ) {
            const size_t p = static_cast<size_t>( ay + y ) * font.atlas->width + ax + x;
            return double( ( ( atlas[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3u ) * 85u );
        };
        const auto alpha = [&]( int dx, int dy ) {
            const double u = ( dx * cw * 256 / w ) / 256.0, v = ( dy * ch * 256 / h ) / 256.0;
            const int x0 = static_cast<int>( u ), y0 = static_cast<int>( v );
            const int x1 = x0 + 1 < cw ? x0 + 1 : x0, y1 = y0 + 1 < ch ? y0 + 1 : y0;
            const double tx = u - x0, ty = v - y0;
            const double upper = cell( x0, y0 ) * ( 1.0 - tx ) + cell( x1, y0 ) * tx;
            const double lower = cell( x0, y1 ) * ( 1.0 - tx ) + cell( x1, y1 ) * tx;

            return static_cast<unsigned>( upper * ( 1.0 - ty ) + lower * ty + 0.5 );
        };
        GuardedFrame frame( W, H, h );
        auto& g = frame.graphics;
        const char text[] = { item.character, 0 };
        const int positions[][2] = {
            { -w / 2, -h / 3 }, { 3, 2 }, { W - w / 3, H - h / 2 }, { -w + 1, H - 1 }, { W - 1, -h + 1 } };
        bool ink = false;

        for ( const auto& position : positions ) {
            const int x = position[0], y = position[1];
            std::vector<uint16_t> expected( static_cast<size_t>( W ) * H, BG );

            for ( int dy = 0; dy < h; ++dy )
                for ( int dx = 0; dx < w; ++dx ) {
                    const int px = x + dx, py = y + dy;
                    if ( px < 0 || py < 0 || px >= W || py >= H ) continue;

                    const unsigned coverage = alpha( dx, dy );
                    ink |= coverage != 0;
                    expected[static_cast<size_t>( py ) * W + px] =
                        reference_blend_rgb565( BG, INK, coverage );
                }

            for ( int pass = 0; pass < 2; ++pass ) {
                g.clear( BG );
                g.begin_frame();
                g.text_at_height( x, y, item.size, h, INK, text );
                EXPECT_TRUE( frame.shows( expected ) );
            }
        }

        EXPECT_EQ( ink, item.character != ' ' );
    }
}

TEST( Graphics_GlyphThatTakesOverACacheSlotIsDrawnWhole ) {
    using namespace pocketos;

    // A glyph cache slot notes which part of its glyph holds ink, and only
    // that part is drawn. When another glyph takes the slot over, the note
    // must become that of the new glyph. A small '`' and a big '@' at the
    // height of their atlas cells have the same usual slot in a cache of 64
    // or of 128 slots, and a glyph gives its slot up once it has been idle
    // for two frames. So the '@' takes the slot of the '`', whose ink is a
    // corner of its cell, and after that the '`' takes it back. At the height
    // of its cell a glyph is the packed atlas samples themselves. Without a
    // cache, and with one that has no slot this large, the drawings are held
    // to the same pixels.
    struct Glyph {
        PocketOSTextSize size;
        char character;
    };

    const Glyph order[] = { { PocketOSTextSize::Small, '`' }, { PocketOSTextSize::Big, '@' },
        { PocketOSTextSize::Big, '@' }, { PocketOSTextSize::Small, '`' }, { PocketOSTextSize::Small, '`' } };
    const auto& small = pocket_os_system_font( PocketOSTextSize::Small );
    const auto& big = pocket_os_system_font( PocketOSTextSize::Big );

    // The usual slot of a glyph follows from its character, its height and
    // the height of its cell: here the last two are the same number.
    EXPECT_EQ( ( '`' * 37 + small.cell_height * 18 ) % 128, ( '@' * 37 + big.cell_height * 18 ) % 128 );

    constexpr uint16_t BG = 0x1234, INK = 0xFFFF;
    constexpr int X = 2, Y = 1;
    const int W = big.cell_width + 5, H = big.cell_height + 3;
    GuardedFrame frame( W, H, 1 );
    auto& g = frame.graphics;

    for ( const auto& glyph : order ) {
        const auto& font = pocket_os_system_font( glyph.size );
        EXPECT_EQ( font.atlas->format == PocketOSSurfaceFormat::Mask2Bpp, true );

        const int cw = font.cell_width, ch = font.cell_height;
        const int index = glyph.character - font.char_start;
        const int ax = ( index % font.atlas_columns ) * cw, ay = ( index / font.atlas_columns ) * ch;
        const auto* atlas = static_cast<const uint8_t*>( font.atlas->data );
        std::vector<uint16_t> expected( static_cast<size_t>( W ) * H, BG );
        bool ink_at_the_cell_edge = false;

        for ( int dy = 0; dy < ch; ++dy )
            for ( int dx = 0; dx < cw; ++dx ) {
                const size_t p = static_cast<size_t>( ay + dy ) * font.atlas->width + ax + dx;
                const unsigned alpha = ( ( atlas[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3u ) * 85u;

                ink_at_the_cell_edge |= alpha && ( dx == 0 || dx == cw - 1 );
                expected[static_cast<size_t>( Y + dy ) * W + X + dx] =
                    reference_blend_rgb565( BG, INK, alpha );
            }

        // Each of the two has ink where the other has none: the '`' in the
        // first column of its cell, the '@' in the last column of its own.
        EXPECT_TRUE( ink_at_the_cell_edge );

        const char text[] = { glyph.character, 0 };
        g.clear( BG );
        g.begin_frame();
        g.begin_frame();
        g.text_at_height( X, Y, glyph.size, ch, INK, text );
        EXPECT_TRUE( frame.shows( expected ) );

        const auto damage = g.damage();
        EXPECT_TRUE( damage.valid );
        EXPECT_EQ( damage.x, X );
        EXPECT_EQ( damage.y, Y );
        EXPECT_EQ( damage.w, cw );
        EXPECT_EQ( damage.h, ch );
    }
}

TEST( Graphics_PartlyCoveredTextPixelBlendsWithTheColourUnderIt ) {
    using namespace pocketos;

    // A partly covered pixel of a glyph is the blend of the ink with the
    // colour that lies under that pixel, whatever was drawn before. A
    // renderer may keep blends for an ink on a background, so this test
    // makes it hard to keep them well. The frame has two colours, left and
    // right of a line through the middle of the glyphs. The steps change the
    // ink and swap the two colours, come back to a pair that was drawn
    // before, and use more pairs than a renderer is likely to keep.
    // Two 'W's under each other in one call, at twice the cell height of the
    // small font: there the coverage can be worked out by hand, as above,
    // and with a glyph cache the glyph is drawn from it.
    const auto& font = pocket_os_system_font( PocketOSTextSize::Small );

    EXPECT_EQ( font.atlas->format == PocketOSSurfaceFormat::Mask2Bpp, true );

    const int cw = font.cell_width, ch = font.cell_height, w = 2 * cw, h = 2 * ch;
    constexpr int X = 3, Y = 1;
    const int W = w + 7, H = 2 * h + 3, SPLIT = X + w / 2;
    const int index = 'W' - font.char_start;
    const int ax = ( index % font.atlas_columns ) * cw, ay = ( index / font.atlas_columns ) * ch;
    const auto* atlas = static_cast<const uint8_t*>( font.atlas->data );
    const auto cell = [&]( int x, int y ) {
        if ( x >= cw ) x = cw - 1;
        if ( y >= ch ) y = ch - 1;

        const size_t p = static_cast<size_t>( ay + y ) * font.atlas->width + ax + x;
        return unsigned( ( atlas[p / 4] >> ( 6 - 2 * ( p % 4 ) ) ) & 3u ) * 85u;
    };
    const auto alpha = [&]( int dx, int dy ) {
        const int x = dx / 2, y = dy / 2;
        if ( dx % 2 == 0 && dy % 2 == 0 ) return cell( x, y );
        if ( dy % 2 == 0 ) return ( cell( x, y ) + cell( x + 1, y ) + 1 ) / 2;
        if ( dx % 2 == 0 ) return ( cell( x, y ) + cell( x, y + 1 ) + 1 ) / 2;
        return ( cell( x, y ) + cell( x + 1, y ) + cell( x, y + 1 ) + cell( x + 1, y + 1 ) + 2 ) / 4;
    };
    constexpr uint16_t inks[] = { 0xFFFF, 0x0000, 0xF800, 0x07E0, 0x001F, 0x8410 };
    constexpr uint16_t grounds[][2] = { { 0x1234, 0xCDEF }, { 0xCDEF, 0x1234 }, { 0x0000, 0x1234 } };

    // Each step: the ink, and the colours left and right of the line.
    constexpr int steps[][2] = {
        { 0, 0 }, { 0, 0 }, // a pair, and the same pair again
        { 1, 0 }, // another ink on the same colours
        { 0, 1 }, // the first ink with the colours swapped
        { 0, 0 }, // the first pair once more
        { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 }, // more pairs than the first ones
        { 0, 0 }, { 1, 0 }, { 0, 1 }, { 5, 1 }, // and earlier pairs after those
        { 0, 2 }, { 1, 2 }, { 1, 2 } // black under the ink, and black on black
    };
    GuardedFrame frame( W, H, 1 );
    auto& g = frame.graphics;
    uint16_t* pixels = frame.memory.data() + frame.guard;

    for ( const auto& step : steps ) {
        const uint16_t ink = inks[step[0]];
        std::vector<uint16_t> expected( static_cast<size_t>( W ) * H );

        for ( int py = 0; py < H; ++py )
            for ( int px = 0; px < W; ++px ) {
                const uint16_t under = grounds[step[1]][px < SPLIT ? 0 : 1];
                pixels[static_cast<size_t>( py ) * W + px] = under;

                const int dx = px - X, dy = ( py - Y ) % h;
                const bool glyph = dx >= 0 && dx < w && py >= Y && py < Y + 2 * h;

                expected[static_cast<size_t>( py ) * W + px] =
                    glyph ? reference_blend_rgb565( under, ink, alpha( dx, dy ) ) : under;
            }

        g.begin_frame();
        g.text_at_height( X, Y, PocketOSTextSize::Small, h, ink, "W\nW" );
        EXPECT_TRUE( frame.shows( expected ) );

        const auto damage = g.damage();
        EXPECT_TRUE( damage.valid );
        EXPECT_EQ( damage.x, X );
        EXPECT_EQ( damage.y, Y );
        EXPECT_EQ( damage.w, w );
        EXPECT_EQ( damage.h, 2 * h );
    }
}

TEST( Graphics_FadeToBlendsRunsAndSinglePixelsAlike ) {
    // Equal neighbours, lone pixels, a run over a row end and a run that
    // ends the frame: every pixel receives the blend of its own value.
    PrimitiveFrame<4, 3> f;
    auto& g = f.graphics;

    // 1/3 and 2/3 white, as in the font cases above. Literal on purpose.
    constexpr uint16_t THIRD = 0x52AA, TWO_THIRDS = 0xA554;
    const uint16_t before[] = {
        WHITE, WHITE, BLACK, WHITE, WHITE, BLACK, BLACK, BLACK, BLACK, WHITE, WHITE, WHITE };
    const auto load = [&] {
        for ( int i = 0; i < 4 * 3; ++i )
            f.storage[1 + i] = before[i];
        g.begin_frame();
    };

    load();

    const uint16_t darker[] = { TWO_THIRDS, TWO_THIRDS, BLACK, TWO_THIRDS, TWO_THIRDS, BLACK, BLACK, BLACK,
        BLACK, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS };
    g.fade_to( BLACK, 85 );
    f.expect( darker );
    EXPECT_TRUE( g.damage().valid );
    EXPECT_EQ( g.damage().x, 0 );
    EXPECT_EQ( g.damage().y, 0 );
    EXPECT_EQ( g.damage().w, 4 );
    EXPECT_EQ( g.damage().h, 3 );
    load();

    const uint16_t lighter[] = {
        WHITE, WHITE, THIRD, WHITE, WHITE, THIRD, THIRD, THIRD, THIRD, WHITE, WHITE, WHITE };
    g.fade_to( WHITE, 85 );
    f.expect( lighter );
    load();

    const uint16_t all_red[] = { RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED };
    g.fade_to( RED, 255 );
    f.expect( all_red );
    load();
    g.fade_to( RED, 0 );
    f.expect( before );
    EXPECT_FALSE( g.damage().valid );

    // Colours with every channel in play, against the scalar reference. The
    // second pixel already holds what the first becomes, and is blended too.
    const uint16_t mixed[] = { RED, reference_blend_rgb565( RED, 0x39E7, 96 ), GREEN, 0x1234, BLUE, BLUE,
        BLUE, 0x1234, GREEN, 0xFFE0, 0xFFE0, RED };

    for ( int i = 0; i < 4 * 3; ++i )
        f.storage[1 + i] = mixed[i];

    uint16_t expected[4 * 3];

    for ( int i = 0; i < 4 * 3; ++i )
        expected[i] = reference_blend_rgb565( mixed[i], 0x39E7, 96 );

    g.begin_frame();
    g.fade_to( 0x39E7, 96 );
    f.expect( expected );
}

TEST( Graphics_FadeToLeavesTheBackgroundAndBlendsLongRuns ) {
    // A run of fifteen that crosses the row end, one lone pixel, a run of
    // eight that ends the frame. White fading to white stays white; the lone
    // black pixel becomes 1/3 white. Then the same frame towards black: both
    // long runs are blended, the black pixel stays.
    PrimitiveFrame<12, 2> f;
    auto& g = f.graphics;
    constexpr uint16_t THIRD = 0x52AA, TWO_THIRDS = 0xA554;
    const uint16_t before[] = { WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE,
        WHITE, WHITE, WHITE, WHITE, BLACK, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE };
    const uint16_t to_white[] = { WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE,
        WHITE, WHITE, WHITE, WHITE, THIRD, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE };
    const uint16_t to_black[] = { TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS,
        TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS,
        TWO_THIRDS, BLACK, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS, TWO_THIRDS,
        TWO_THIRDS };

    for ( int i = 0; i < 12 * 2; ++i )
        f.storage[1 + i] = before[i];

    g.begin_frame();
    g.fade_to( WHITE, 85 );
    f.expect( to_white );
    EXPECT_TRUE( g.damage().valid );
    EXPECT_EQ( g.damage().x, 0 );
    EXPECT_EQ( g.damage().y, 0 );
    EXPECT_EQ( g.damage().w, 12 );
    EXPECT_EQ( g.damage().h, 2 );

    for ( int i = 0; i < 12 * 2; ++i )
        f.storage[1 + i] = before[i];

    g.begin_frame();
    g.fade_to( BLACK, 85 );
    f.expect( to_black );
}

TEST( Graphics_FadeToEveryRunAndDitherAtBothAlignments ) {
    using namespace pocketos;

    // Pixels are taken a pair per load, four pairs per step, once the
    // address is on a four-byte boundary. One run of every length from 0 to
    // 26 at every offset, flat and as a dither of two colours, in a frame
    // that starts on such a boundary and in one that starts two bytes after
    // it, with pixels that all differ around it. Each pixel must be the
    // scalar blend of its own value, and the guard words before and behind
    // the frame must survive, also when the two behind it repeat the last
    // pair of the frame and so look like more of its last run.
    constexpr int N = 34;
    alignas( 4 ) uint16_t memory[N + 4];
    constexpr uint16_t FRONT = 0xA55A, BACK = 0x5AA5, FLAT = 0x39E7, OTHER = 0xC618;

    // The run fades to itself, to the colour next to it, to another colour,
    // is replaced, is too little to change a pixel, or fades until both its
    // colours are black.
    struct Fade {
        uint16_t color;
        uint8_t amount;
    };

    const Fade fades[] = {
        { FLAT, 96 }, { FLAT - 1, 96 }, { 0xF81F, 96 }, { 0xF81F, 255 }, { WHITE, 1 }, { BLACK, 254 } };

    for ( int shift = 1; shift <= 2; ++shift )
        for ( int dither = 0; dither < 2; ++dither )
            for ( int length = 0; length <= 26; ++length )
                for ( int start = 0; start + length <= N; ++start )
                    for ( const Fade& fade : fades )
                        for ( int echo = 0; echo < 2; ++echo ) {
                            uint16_t* frame = memory + shift;
                            uint16_t before[N];

                            for ( int i = 0; i < N; ++i ) {
                                const bool run = i >= start && i < start + length;
                                before[i] = !run                      ? uint16_t( 0x0841 * ( i + 1 ) )
                                    : dither && ( ( i - start ) & 1 ) ? OTHER
                                                                      : FLAT;
                            }

                            const uint16_t behind[2] = {
                                echo ? before[N - 2] : BACK, echo ? before[N - 1] : BACK };
                            frame[-1] = FRONT;
                            frame[N] = behind[0];
                            frame[N + 1] = behind[1];

                            for ( int i = 0; i < N; ++i )
                                frame[i] = before[i];

                            Graphics g;
                            g.attach( frame, N, N, 1 );
                            g.begin_frame();
                            g.fade_to( fade.color, fade.amount );

                            bool same =
                                frame[-1] == FRONT && frame[N] == behind[0] && frame[N + 1] == behind[1];

                            for ( int i = 0; i < N && same; ++i )
                                same =
                                    frame[i] == reference_blend_rgb565( before[i], fade.color, fade.amount );

                            if ( !same ) {
                                std::fprintf( stderr,
                                    "fade_to: shift %d, %s of %d at %d, to %04x by %d, echo %d\n", shift,
                                    dither ? "dither" : "run", length, start, unsigned( fade.color ),
                                    int( fade.amount ), echo );
                                EXPECT_TRUE( same );
                                return;
                            }
                        }

    // The two colours of the dither keep their places: the blend of a pair
    // is not the blend of its first pixel twice. And the fades do what the
    // list above says of them.
    EXPECT_TRUE( reference_blend_rgb565( FLAT, 0xF81F, 96 ) != reference_blend_rgb565( OTHER, 0xF81F, 96 ) );
    EXPECT_EQ( reference_blend_rgb565( FLAT, FLAT - 1, 96 ), FLAT - 1 );
    EXPECT_EQ( reference_blend_rgb565( FLAT, BLACK, 254 ), BLACK );
    EXPECT_EQ( reference_blend_rgb565( OTHER, BLACK, 254 ), BLACK );
    EXPECT_EQ( reference_blend_rgb565( FLAT, WHITE, 1 ), FLAT );
    EXPECT_EQ( reference_blend_rgb565( OTHER, WHITE, 1 ), OTHER );
}

TEST( Graphics_FullFrameImageCopiesFromOverlappingPixels ) {
    using namespace pocketos;

    // A full-frame RGB565 image may lie over the frame it is drawn into. The
    // frame must receive the pixels the image held before the copy began.
    constexpr int W = 3, H = 2, N = W * H;
    const uint16_t original[N + 2] = { 0x1111, 0x2222, 0x3333, 0x4444, 0x5555, 0x6666, 0x7777, 0x8888 };
    uint16_t memory[N + 2];
    const auto reload = [&] {
        for ( int i = 0; i < N + 2; ++i )
            memory[i] = original[i];
    };
    const auto draw = [&]( uint16_t* frame, const uint16_t* pixels ) {
        Graphics g;
        g.attach( frame, N, W, H );
        g.begin_frame();

        const PocketOSSurface surface{ PocketOSSurfaceFormat::RGB565, W, H, N * sizeof( uint16_t ), pixels };
        const PocketOSImage image{ PocketOSImageType::RGB565, &surface };

        g.image( image, 0, 0, 1, 0 );
        EXPECT_TRUE( g.damage().valid );
        EXPECT_EQ( g.damage().x, 0 );
        EXPECT_EQ( g.damage().y, 0 );
        EXPECT_EQ( g.damage().w, W );
        EXPECT_EQ( g.damage().h, H );
    };

    // The image begins two pixels before the frame.
    reload();
    draw( memory + 2, memory );

    const uint16_t moved_up[N + 2] = { 0x1111, 0x2222, 0x1111, 0x2222, 0x3333, 0x4444, 0x5555, 0x6666 };
    EXPECT_TRUE( graphics_test::matches_rgb565( memory, N + 2, N + 2, 1, N + 2, moved_up ) );

    // The image begins two pixels after the frame.
    reload();
    draw( memory, memory + 2 );

    const uint16_t moved_down[N + 2] = { 0x3333, 0x4444, 0x5555, 0x6666, 0x7777, 0x8888, 0x7777, 0x8888 };
    EXPECT_TRUE( graphics_test::matches_rgb565( memory, N + 2, N + 2, 1, N + 2, moved_down ) );

    // The image is the frame.
    reload();
    draw( memory + 1, memory + 1 );
    EXPECT_TRUE( graphics_test::matches_rgb565( memory, N + 2, N + 2, 1, N + 2, original ) );

    // The image is elsewhere; the words around the frame stay as they were.
    reload();

    const uint16_t pixels[N] = { RED, GREEN, BLUE, WHITE, BLACK, 0x1234 };
    draw( memory + 1, pixels );

    const uint16_t copied[N + 2] = { 0x1111, RED, GREEN, BLUE, WHITE, BLACK, 0x1234, 0x8888 };
    EXPECT_TRUE( graphics_test::matches_rgb565( memory, N + 2, N + 2, 1, N + 2, copied ) );
}

#include "render_quality_cases.h"

TEST( DesktopAudio_PrimesAndRefillsRatherThanLosingElapsedFrames ) {
    using namespace pocketos;

    // Model an initially empty 4096-frame device queue. Scheduler jitter
    // under the queue horizon never leaves it empty after a refill.
    uint32_t queued = 0;

    EXPECT_EQ( desktop_audio_fill( desktop_audio_capacity - queued ), 4096u );
    queued += desktop_audio_fill( desktop_audio_capacity - queued );

    for ( const uint32_t consumed : { 89u, 882u, 1764u, 3000u, 132u, 4095u } ) {
        EXPECT_TRUE( queued >= consumed );
        queued -= consumed;
        EXPECT_EQ( desktop_audio_fill( desktop_audio_capacity - queued ), consumed );
        queued += desktop_audio_fill( desktop_audio_capacity - queued );
        EXPECT_EQ( queued, 4096u );
    }

    EXPECT_EQ( desktop_audio_fill( 0 ), 0u );
    EXPECT_EQ( desktop_audio_fill( UINT32_MAX ), 4096u );

    PcmEdgeRamp ramp;
    ramp.begin( 16000, -16000 );

    int16_t left = -16000, right = 16000;
    ramp.apply( left, right );
    EXPECT_EQ( left, 15750 );
    EXPECT_EQ( right, -15750 );

    for ( int i = 1; i < 64; ++i ) {
        left = -16000;
        right = 16000;
        ramp.apply( left, right );
    }

    EXPECT_EQ( left, 0 );
    EXPECT_EQ( right, 0 );

    for ( int i = 64; i < 128; ++i ) {
        left = -16000;
        right = 16000;
        ramp.apply( left, right );
    }

    EXPECT_EQ( left, -16000 );
    EXPECT_EQ( right, 16000 );
    left = 123;
    right = -234;
    ramp.apply( left, right );
    EXPECT_EQ( left, 123 );
    EXPECT_EQ( right, -234 );
}

#include "system_video_cases.h"
#include "tab5_rotation_cases.h"

#include "video_rate_cases.h"
