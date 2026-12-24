//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - native graphics
//

// Includes
#include "graphics/rgb565_display.h"
#include "graphics/rasta/include/rasta.h"
#include "graphics/kehmra/include/kehmra.h"
#include "apps/fenix/scene.h"
#include "apps/fenix/island.h"
#include "graphics_fixture.h"
#include <algorithm>
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <vector>
#include <chrono>
#include <fstream>
#include <string>

using namespace pocketos_graphics::native;
constexpr uint16_t B = 0x0000, R = 0xf800, G = 0x07e0, W = 0xffff, Guard = 0xa55a;

static void raster_fixture() {
    uint16_t storage[22];

    for ( auto& x : storage )
        x = Guard;

    pocketos_graphics::RGB565Display d( storage + 1, 20, 4, 4, 5 );
    Rasta r( d );

    r.clear( B );
    r.fill_rect( -1, 1, 3, 2, R );

    const uint16_t expected[] = { B, B, B, B, R, R, B, B, R, R, B, B, B, B, B, B };
    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, expected ) );

    for ( int i = 0; i < 4; ++i )
        assert( storage[i * 5 + 5] == Guard );

    assert( storage[0] == Guard && storage[21] == Guard );
}

static void native_rectangle_fixture() {
    // Test the contiguous span fast path without deriving expected pixels
    // from the implementation. Odd aligned storage and no row padding.
    alignas( 4 ) uint16_t tight[14];

    for ( auto& x : tight )
        x = Guard;

    pocketos_graphics::RGB565Display d( tight + 1, 12, 3, 4, 3 );
    d.clear( B );
    d.fill_rect( -2, 1, 7, 2, R );
    d.fill_rect( 1, 2, 1, 8, G );

    constexpr uint16_t expected[] = { B, B, B, R, R, R, R, G, R, B, G, B };
    assert( graphics_test::matches_rgb565( tight + 1, 12, 3, 4, 3, expected ) );
    assert( tight[0] == Guard && tight[13] == Guard );

    // The RGBA adapter's rectangle is clipped once, and must leave the
    // RGB565 row padding and the unchanged pixels intact.
    uint16_t padded[17];

    for ( auto& x : padded )
        x = Guard;

    pocketos_graphics::RGB565Display rgba( padded + 1, 15, 3, 3, 5, true );
    rgba.clear( 0x000000ff );
    rgba.fill_rect( 2, -1, 8, 3, 0x00ff00ff );

    constexpr uint16_t expected_padded[] = { B, B, G, B, B, G, B, B, B };
    assert( graphics_test::matches_rgb565( padded + 1, 15, 3, 3, 5, expected_padded ) );
    assert( padded[0] == Guard && padded[16] == Guard );

    for ( int y = 0; y < 3; ++y )
        assert( padded[1 + y * 5 + 3] == Guard && padded[1 + y * 5 + 4] == Guard );
}

static void raster_coverage_fixture() {
    uint16_t storage[32];

    for ( auto& x : storage )
        x = Guard;

    pocketos_graphics::RGB565Display d( storage + 1, 30, 5, 5, 6 );
    Rasta r( d );

    r.clear( B );
    r.fill_circle_aa( 2, 2, 1, R );

    constexpr uint16_t A = 0x7800, C = 0x1800;

    // Original 8x8 grid, independent axis and corner coverage.
    const uint16_t disk[] = { B, B, B, B, B, B, C, A, C, B, B, A, R, A, B, B, C, A, C, B, B, B, B, B, B };

    assert( graphics_test::matches_rgb565( storage + 1, 30, 5, 5, 6, disk ) );
    r.clear( B );
    r.line_aa( 1, 2, 3, 2, R );

    constexpr uint16_t E = 0xe000;
    const uint16_t stroke[] = { B, B, B, B, B, B, B, B, B, B, B, E, R, E, B, B, B, B, B, B, B, B, B, B, B };

    assert( graphics_test::matches_rgb565( storage + 1, 30, 5, 5, 6, stroke ) );

    for ( int y = 0; y < 5; ++y )
        assert( storage[6 + y * 6] == Guard );

    assert( storage[0] == Guard && storage[31] == Guard );

    // Qualify span acceleration structurally, not with a flaky wall-clock
    // threshold. The filled interior must not fall back to per-pixel drawing.
    struct CountingDisplay : Display {
        int spans = 0, pixel_writes = 0, covered = 0;

        CountingDisplay() : Display( 128, 128, PixelFormat::RGB565 ) {}

        void set_pixel( int x, int y, uint32_t ) override {
            assert( x >= 0 && x < 128 && y >= 0 && y < 128 );
            ++pixel_writes;
        }

        uint32_t get_pixel( int, int ) const override { return B; }

        const void* pixels() const override { return nullptr; }

        void fill_span( int x, int y, int width, uint32_t ) override {
            assert( x >= 0 && width > 0 && x + width <= 128 && y >= 0 && y < 128 );
            ++spans;
            covered += width;
        }
    } counted;
    Rasta( counted ).fill_circle_aa( 64, 64, 50, R );
    assert( counted.spans >= 90 && counted.covered > 7300 && counted.pixel_writes < 1000 );
}

static void vector_fixture() {
    uint16_t storage[22];

    for ( auto& x : storage )
        x = Guard;

    pocketos_graphics::RGB565Display r( storage + 1, 20, 4, 4, 5 );
    Rasta raster( r );

    raster.clear( B );

    pocketos_graphics::RGB565Display d( storage + 1, 20, 4, 4, 5, true );
    Kehmra k( d );
    KehmraPaint p;

    p.fill = 0x00ff00ff;
    k.rect( 1, 1, 2, 2, p );
    assert( k.status() == KehmraStatus::ok );

    // Geometry covers exactly four whole pixel cells, no antialiased edge fraction.
    const uint16_t expected[] = { B, B, B, B, B, G, G, B, B, G, G, B, B, B, B, B };
    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, expected ) );
    assert( d.get_pixel( 1, 1 ) == 0x00ff00ff );

    for ( int i = 0; i < 4; ++i )
        assert( storage[i * 5 + 5] == Guard );

    assert( storage[0] == Guard && storage[21] == Guard );
}

static void packed_rgb565_pattern_fixture() {
    // Odd base, odd count, alternating native colors; unchanged guards.
    alignas( 4 ) uint16_t data[10];

    for ( auto& p : data )
        p = Guard;

    pocketos_graphics::fill_rgb565_pattern( data + 1, 7, R, G );

    const uint16_t expected[] = { Guard, R, G, R, G, R, G, R, Guard, Guard };
    assert( graphics_test::matches_rgb565( data, 10, 10, 1, 10, expected ) );
    pocketos_graphics::fill_rgb565_pattern( data + 8, 0, B, W );
    assert( graphics_test::matches_rgb565( data, 10, 10, 1, 10, expected ) );

    // Every count up to 40 from an even and from an odd base: the first
    // colour at the base, then the two in turn, and nothing outside.
    for ( int base = 2; base <= 3; ++base )
        for ( int count = 0; count <= 40; ++count ) {
            alignas( 4 ) uint16_t row[46];

            for ( auto& p : row )
                p = Guard;

            pocketos_graphics::fill_rgb565_pattern( row + base, size_t( count ), R, G );

            for ( int i = 0; i < 46; ++i ) {
                const int at = i - base;
                assert( row[i] == ( at < 0 || at >= count ? Guard : at & 1 ? G : R ) );
            }
        }
}

static void fenix_fixture() {
    uint16_t storage[22];

    for ( auto& x : storage )
        x = Guard;

    for ( int y = 0; y < 4; ++y )
        for ( int x = 0; x < 4; ++x )
            storage[1 + y * 5 + x] = B;

    const fenix::triangle_face_t face{
        { { -1, 1, 0 }, { 0, 0 } }, { { 1, 1, 0 }, { 1, 0 } }, { { -1, -1, 0 }, { 0, 1 } }, { 0, 0, -1 } };
    fenix::model_t model{ 1, &face, {} };
    fenix::surface_t s{ storage + 1, 20, 4, 4, 5 };
    fenix::camera_t cam{ { 0, 0, -1 }, 2, 2, .05f };
    const fenix::texture_t tex{ &W, 1, 1, 1 };
    fenix::config_t cfg{};

    cfg.flat_shading = false;

    fenix::render_stats_t stats{};
    float depth[16];

    assert( fenix::fenix3d_render_model( cfg, s, model, &tex, cam, depth, 16, &stats ) );
    assert( stats.triangles_rendered == 1 && stats.triangles_skipped == 0 );

    // Pixel centers with x+y <= 3 lie within the triangle.
    const uint16_t expected[] = { W, W, W, W, W, W, W, B, W, W, B, B, W, B, B, B };
    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, expected ) );

    // The prepared path must independently match the same hand-written
    // image, including a non-tight stride across two depth bands.
    fenix::prepared_face_t scratch[1];
    fenix::prepared_model_t prepared{ scratch, 1 };

    assert( fenix::fenix3d_prepare_model( cfg, 4, 4, model, cam, prepared ) );
    assert( prepared.count == 1 && prepared.view_width == 4 && prepared.view_height == 4 );

    for ( int y = 0; y < 4; ++y )
        for ( int x = 0; x < 4; ++x )
            storage[1 + y * 5 + x] = B;

    for ( int y = 0; y < 4; y += 2 )
        assert( fenix::fenix3d_render_prepared(
            cfg, { storage + 1 + y * 5, 10, 4, 2, 5, 4, 4, 0, y }, prepared, &tex, depth, 8 ) );

    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, expected ) );
    assert( !fenix::fenix3d_render_prepared( cfg, s, prepared, &tex, depth, 15 ) );
    assert( !fenix::fenix3d_render_prepared(
        cfg, { storage + 1, 20, 4, 4, 5, 5, 4 }, prepared, &tex, depth, 16 ) );

    fenix::prepared_model_t insufficient{ scratch, 0 };
    assert( !fenix::fenix3d_prepare_model( cfg, 4, 4, model, cam, insufficient ) && insufficient.count == 0 );
    assert( !fenix::fenix3d_render_model( cfg, s, model, &tex, cam, depth, 15 ) );
    assert( !fenix::fenix3d_render_model( cfg, { storage + 1, 19, 4, 4, 5 }, model, &tex, cam ) );

    for ( int i = 0; i < 4; ++i )
        assert( storage[i * 5 + 5] == Guard );

    assert( storage[0] == Guard && storage[21] == Guard );

    // A translated triangle behind the near plane does not draw.
    model.trans.translate.z = -2;
    assert( fenix::fenix3d_render_model( cfg, s, model, &tex, cam, nullptr, 0, &stats ) );
    assert( stats.triangles_skipped == 1 );

    // Near red versus pre-ordered far white: depth is tested independently
    // using different 1x2 texture rows, constant UV per face.
    auto near = face, far = face;
    near.v0.tc = near.v1.tc = near.v2.tc = { 0, 0 };
    far.v0.tc = far.v1.tc = far.v2.tc = { 0, 1 };
    far.v0.pos = { -2, 2, 1 };
    far.v1.pos = { 2, 2, 1 };
    far.v2.pos = { -2, -2, 1 };

    const fenix::triangle_face_t pair[] = { near, far };
    const uint16_t texels[] = { R, W };
    fenix::texture_t colors{ texels, 2, 1, 2 };

    model = { 2, pair, {} };
    assert( fenix::fenix3d_render_model( cfg, s, model, &colors, cam, depth, 16 ) );

    const uint16_t expected_depth[] = { R, R, R, R, R, R, R, B, R, R, B, B, R, B, B, B };
    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, expected_depth ) );
}

static void fenix_near_clip_fixture() {
    uint16_t storage[22];

    for ( auto& x : storage )
        x = Guard;

    pocketos_graphics::RGB565Display d( storage + 1, 20, 4, 4, 5 );
    d.clear( B );

    // With focal scale 2 and near Z=1, the retained vertices project to
    // (0,0),(4,0),(4,2),(0,2). The behind-near vertex is discarded.
    fenix::triangle_face_t face{
        { { -2, 2, 2 }, { 0, 0 } }, { { 2, 2, 2 }, { 1, 0 } }, { { 0, -2, 0 }, { .5f, 1 } }, { 0, 0, -1 } };
    fenix::model_t m{ 1, &face, {} };
    fenix::surface_t surf{ storage + 1, 20, 4, 4, 5 };
    fenix::camera_t cam{ { 0, 0, 0 }, 2, 2, 1 };
    fenix::config_t cfg{};

    cfg.flat_shading = false;
    cfg.backface_culling = false;

    const uint16_t texels[] = { R, G, W, B, W };
    fenix::texture_t tex{ texels, 5, 1, 5 };
    float depth[16];
    fenix::render_stats_t stats{};

    assert( fenix::fenix3d_render_model( cfg, surf, m, &tex, cam, depth, 16, &stats ) );

    // At the two pixel-center rows, reciprocal-Z interpolation gives V=.2
    // and V=3/7. The sampled rows of a 5-high texture are therefore 0 and 1.
    const uint16_t expected[] = { R, R, R, R, G, G, G, G, B, B, B, B, B, B, B, B };
    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, expected ) );
    assert( stats.triangles_rendered == 1 && stats.triangles_skipped == 0 );

    for ( int x = 0; x < 4; ++x )
        assert( depth[x] > depth[4 + x] && depth[4 + x] >= 1 );

    fenix::prepared_face_t scratch[1];
    fenix::prepared_model_t prepared{ scratch, 1 };

    assert( fenix::fenix3d_prepare_model( cfg, 4, 4, m, cam, prepared ) );
    assert( prepared.count == 1 && scratch[0].count == 4 );
    d.clear( B );

    for ( int y = 0; y < 4; y += 2 )
        assert( fenix::fenix3d_render_prepared(
            cfg, { storage + 1 + y * 5, 10, 4, 2, 5, 4, 4, 0, y }, prepared, &tex, depth, 8 ) );

    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, expected ) );

    // One retained and two rejected vertices: retained triangular polygon.
    d.clear( B );
    face = {
        { { 0, -2, 2 }, { 0, 0 } }, { { -2, 2, 0 }, { 0, 0 } }, { { 2, 2, 0 }, { 0, 0 } }, { 0, 0, -1 } };

    fenix::texture_t white{ &W, 1, 1, 1 };
    assert( fenix::fenix3d_render_model( cfg, surf, m, &white, cam, nullptr, 0, &stats ) );

    const uint16_t triangle[] = { B, B, B, B, B, B, B, B, W, W, W, W, B, W, W, B };
    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, triangle ) );
    assert( stats.triangles_rendered == 1 );

    d.clear( B );
    m.trans.translate.z = -3;
    assert( fenix::fenix3d_render_model( cfg, surf, m, &white, cam, nullptr, 0, &stats ) );

    const uint16_t blank[16] = {};
    assert( graphics_test::matches_rgb565( storage + 1, 20, 4, 4, 5, blank ) );
    assert( stats.triangles_skipped == 1 );

    for ( int y = 0; y < 4; ++y )
        assert( storage[5 + y * 5] == Guard );

    assert( storage[0] == Guard && storage[21] == Guard );
}

// Two faces that fill the whole 4x4 view: (-1,1)..(1,-1) at focal scale 2.
static const fenix::triangle_face_t square[] = {
    { { { -1, 1, 0 }, { 0, 0 } }, { { 1, 1, 0 }, { 0, 0 } }, { { -1, -1, 0 }, { 0, 0 } }, { 0, 0, -1 } },
    { { { 1, 1, 0 }, { 0, 0 } }, { { 1, -1, 0 }, { 0, 0 } }, { { -1, -1, 0 }, { 0, 0 } }, { 0, 0, -1 } } };

static void fenix_camera_fixture() {
    uint16_t pixels[16] = {};
    const fenix::surface_t s{ pixels, 16, 4, 4, 4 };
    const fenix::texture_t white{ &W, 1, 1, 1 };
    fenix::config_t cfg{};

    cfg.flat_shading = false;

    // Screen corner (0,0), legs 4.2 pixels: no pixel centre lies on an edge.
    fenix::triangle_face_t face{ { { -1, 1, 0 }, { 0, 0 } }, { { 1.1f, 1, 0 }, { 0, 0 } },
        { { -1, -1.1f, 0 }, { 0, 0 } }, { 0, 0, 1 } };

    // Half a turn around Y, from the far side: left and right swap.
    fenix::camera_t cam{ { 0, 0, 1 }, 2, 2, .05f, { 0, 3.14159265f, 0 } };

    assert( fenix::fenix3d_render_model( cfg, s, { 1, &face, {} }, &white, cam ) );

    const uint16_t mirrored[] = { W, W, W, W, B, W, W, W, B, B, W, W, B, B, B, W };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, mirrored ) );

    // World and camera turned together about all three axes: nothing moves.
    for ( auto& p : pixels )
        p = B;

    face.v0.pos.z = face.v1.pos.z = face.v2.pos.z = 1;
    face.normal = { 0, 0, -1 };

    fenix::model_t model{ 1, &face, {} };
    model.trans.rotate = { .7f, -1.1f, 2.3f };
    cam = { { 0, 0, 0 }, 2, 2, .05f, { .7f, -1.1f, 2.3f } };
    assert( fenix::fenix3d_render_model( cfg, s, model, &white, cam ) );

    const uint16_t upright[] = { W, W, W, W, W, W, W, B, W, W, B, B, W, B, B, B };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, upright ) );
}

static void fenix_light_fixture() {
    uint16_t pixels[16];
    const fenix::surface_t s{ pixels, 16, 4, 4, 4 };
    const fenix::texture_t white{ &W, 1, 1, 1 };
    const fenix::camera_t cam{ { 0, 0, -1 }, 2, 2, .05f };
    const auto check = [&]( fenix::vertex_3d_t light, float ambient, uint16_t color ) {
        for ( auto& p : pixels )
            p = B;

        fenix::config_t cfg{};
        cfg.light = light;
        cfg.ambient = ambient;
        assert( fenix::fenix3d_render_model( cfg, s, { 2, square, {} }, &white, cam ) );

        uint16_t expected[16];

        for ( auto& p : expected )
            p = color;

        assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, expected ) );
    };

    check( { 0, 0, 0 }, 0, W ); // original headlight, face-on
    check( { 0, 0, -2 }, 0, W ); // length of the direction is irrelevant
    check( { 0, 0, 1 }, 0, B ); // lit from behind
    check( { 0, 0, 1 }, .5f, 0x7bef ); // half of 31/63/31 is 15/31/15
    check( { -3, 0, -4 }, 0, 0xc658 ); // cosine .8: 24/50/24
    check( { 0, 0, -1e20f }, 0, W ); // squares would overflow
    check( { 0, 0, 1e-23f }, 0, B ); // squares would vanish

    // Headlight on a normal at cosine .8 to the view.
    auto slanted = std::vector<fenix::triangle_face_t>( square, square + 2 );

    for ( auto& face : slanted )
        face.normal = { .6f, 0, -.8f };

    assert( fenix::fenix3d_render_model( {}, s, { 2, slanted.data(), {} }, &white, cam ) );

    for ( const auto p : pixels )
        assert( p == 0xc658 );

    // The headlight turns with the camera: a wall seen straight on is bright.
    const fenix::triangle_face_t wall[] = {
        { { { 1, 2, -2 }, { 0, 0 } }, { { 1, 2, 2 }, { 0, 0 } }, { { 1, -2, -2 }, { 0, 0 } }, { -1, 0, 0 } },
        { { { 1, 2, 2 }, { 0, 0 } }, { { 1, -2, 2 }, { 0, 0 } }, { { 1, -2, -2 }, { 0, 0 } },
            { -1, 0, 0 } } };
    assert( fenix::fenix3d_render_model(
        {}, s, { 2, wall, {} }, &white, { { 0, 0, 0 }, 2, 2, .05f, { 0, 1.57079633f, 0 } } ) );

    for ( const auto p : pixels )
        assert( p == W );
}

static void fenix_shared_depth_fixture( int step ) {
    uint16_t pixels[16] = {};
    float depth[16];
    const fenix::surface_t s{ pixels, 16, 4, 4, 4 };
    const fenix::texture_t red{ &R, 1, 1, 1 }, white{ &W, 1, 1, 1 };
    const fenix::camera_t cam{ { 0, 0, -1 }, 2, 2, .05f };
    fenix::config_t cfg{};

    cfg.flat_shading = false;
    cfg.perspective_step = step;

    const fenix::model_t near{ 1, square, {} };
    fenix::model_t far{ 2, square, {} };

    far.trans.translate.z = 1;
    far.trans.scale = { 2, 2, 1 };
    assert( fenix::fenix3d_render_model( cfg, s, near, &red, cam, depth, 16 ) );
    cfg.clear_depth = false;
    assert( fenix::fenix3d_render_model( cfg, s, far, &white, cam, depth, 16 ) );

    const uint16_t shared[] = { R, R, R, R, R, R, R, W, R, R, W, W, R, W, W, W };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, shared ) );
    cfg.clear_depth = true;
    assert( fenix::fenix3d_render_model( cfg, s, far, &white, cam, depth, 16 ) );

    for ( const auto p : pixels )
        assert( p == W );
}

static void fenix_last_pixel_fixture() {
    // Faces that begin inside the last column or row, before its centre.
    uint16_t pixels[16] = {};
    const fenix::surface_t s{ pixels, 16, 4, 4, 4 };
    const fenix::texture_t red{ &R, 1, 1, 1 };
    fenix::config_t cfg{};

    cfg.flat_shading = false;

    const fenix::camera_t cam{ { 0, 0, -1 }, 2, 2, .05f };

    // Both start at 3.2 on screen; their other corners are off screen.
    const fenix::triangle_face_t column{
        { { .6f, 2, 0 }, { 0, 0 } }, { { 4, 2, 0 }, { 0, 0 } }, { { .6f, -4, 0 }, { 0, 0 } }, { 0, 0, -1 } };
    const fenix::triangle_face_t line{ { { -2, -.6f, 0 }, { 0, 0 } }, { { 4, -.6f, 0 }, { 0, 0 } },
        { { -2, -4, 0 }, { 0, 0 } }, { 0, 0, -1 } };

    assert( fenix::fenix3d_render_model( cfg, s, { 1, &column, {} }, &red, cam ) );

    const uint16_t last_column[] = { B, B, B, R, B, B, B, R, B, B, B, R, B, B, B, R };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, last_column ) );

    for ( auto& p : pixels )
        p = B;

    assert( fenix::fenix3d_render_model( cfg, s, { 1, &line, {} }, &red, cam ) );

    const uint16_t last_row[] = { B, B, B, B, B, B, B, B, B, B, B, B, R, R, R, R };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, last_row ) );
}

static void fenix_band_fixture() {
    // The lower-right 2x2 tile of the diagonal triangle, in a guarded buffer.
    uint16_t tile[] = { Guard, B, B, Guard, B, B, Guard };
    const fenix::texture_t white{ &W, 1, 1, 1 };
    fenix::config_t cfg{};

    cfg.flat_shading = false;

    const fenix::camera_t cam{ { 0, 0, -1 }, 2, 2, .05f };
    fenix::surface_t s{ tile + 1, 6, 2, 2, 3, 4, 4, 1, 1 };

    assert( fenix::fenix3d_render_model( cfg, s, { 1, square, {} }, &white, cam ) );

    const uint16_t expected[] = { W, W, W, B };
    assert( graphics_test::matches_rgb565( tile + 1, 6, 2, 2, 3, expected ) );
    assert( tile[0] == Guard && tile[3] == Guard && tile[6] == Guard );
    s.origin_x = ( 1 << 25 ) - 3;
    s.view_width = 1 << 26;
    assert( !fenix::fenix3d_render_model( cfg, s, { 1, square, {} }, &white, cam ) );
    s.origin_x = 1;
    s.view_width = 4;
    s.origin_y = -1;
    assert( !fenix::fenix3d_render_model( cfg, s, { 1, square, {} }, &white, cam ) );

    // Property: bands with one small depth buffer reproduce the full frame.
    constexpr int w = 96, h = 64, band = 16;
    fenix::model_t cube{ 12, fenix::crown_cube_faces, {} };

    cube.trans.rotate = { .9f, .8f, .3f };
    cfg = fenix::config_t{};
    cfg.backface_culling = false;

    for ( const int step : { 1, 8 } ) {
        cfg.perspective_step = step;

        std::vector<uint16_t> full( w * h ), parts( w * h );
        std::vector<float> depth( w * h ), strip( w * band );

        assert( fenix::fenix3d_render_model( cfg, { full.data(), full.size(), w, h, w }, cube,
            &fenix::crown_texture, {}, depth.data(), depth.size() ) );

        for ( int y = 0; y < h; y += band )
            assert( fenix::fenix3d_render_model( cfg,
                { parts.data() + y * w, size_t( w * band ), w, band, w, w, h, 0, y }, cube,
                &fenix::crown_texture, {}, strip.data(), strip.size() ) );

        assert( full == parts );

        // Prepared geometry is independent of the order/number of bands.
        fenix::prepared_face_t scratch[12];
        fenix::prepared_model_t prepared{ scratch, 12 };

        assert( fenix::fenix3d_prepare_model( cfg, w, h, cube, {}, prepared ) );
        assert( prepared.count > 0 && prepared.count <= 12 );
        std::fill( parts.begin(), parts.end(), 0 );

        for ( int y = h - band; y >= 0; y -= band )
            assert( fenix::fenix3d_render_prepared( cfg,
                { parts.data() + y * w, size_t( w * band ), w, band, w, w, h, 0, y }, prepared,
                &fenix::crown_texture, strip.data(), strip.size() ) );

        assert( full == parts );
    }
}

static void fenix_depth_clear_fixture() {
    // The depth still holds a frame that is nearer than anything. A white
    // square that is larger than the view must cover every pixel, for every
    // number of pixels from 1 to 27, and the next float of the depth, which
    // has room to spare, must stay.
    const fenix::texture_t white{ &W, 1, 1, 1 };
    const fenix::camera_t cam{ { 0, 0, -1 }, 2, 2, .05f };
    fenix::config_t cfg{};

    cfg.flat_shading = false;

    fenix::model_t wall{ 2, square, {} };
    wall.trans.scale = { 64, 64, 1 };

    constexpr float Kept = -123;

    for ( int h = 1; h <= 3; ++h )
        for ( int w = 1; w <= 9; ++w ) {
            uint16_t pixels[29];
            float depth[28];

            for ( auto& p : pixels )
                p = Guard;

            for ( int i = 0; i < w * h; ++i )
                pixels[1 + i] = B;

            for ( auto& d : depth )
                d = 0;

            depth[w * h] = Kept;
            assert( fenix::fenix3d_render_model(
                cfg, { pixels + 1, size_t( w * h ), w, h, w }, wall, &white, cam, depth, 28 ) );

            for ( int i = 0; i < w * h; ++i )
                assert( pixels[1 + i] == W );

            assert( pixels[0] == Guard && pixels[1 + w * h] == Guard && depth[w * h] == Kept );
        }
}

static void fenix_perspective_step_fixture() {
    // Same slanted face as the near-clip fixture. Depth is constant along each
    // row, so linear steps must give the hand-computed exact image.
    uint16_t pixels[16] = {};
    float depth[16];
    const fenix::triangle_face_t face{
        { { -2, 2, 2 }, { 0, 0 } }, { { 2, 2, 2 }, { 1, 0 } }, { { 0, -2, 0 }, { .5f, 1 } }, { 0, 0, -1 } };
    fenix::config_t cfg{};

    cfg.flat_shading = false;
    cfg.backface_culling = false;
    cfg.perspective_step = 3;

    const uint16_t texels[] = { R, G, W, B, W };
    const fenix::texture_t tex{ texels, 5, 1, 5 };

    assert( fenix::fenix3d_render_model(
        cfg, { pixels, 16, 4, 4, 4 }, { 1, &face, {} }, &tex, { { 0, 0, 0 }, 2, 2, 1 }, depth, 16 ) );

    const uint16_t expected[] = { R, R, R, R, G, G, G, G, B, B, B, B, B, B, B, B };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, expected ) );

    // Texels between two divides. U runs from 0 to 1 across four pixels at one
    // depth, so the centres select texel .375, 1.125, 1.875 and 2.625.
    fenix::triangle_face_t strip[] = { square[0], square[1] };
    strip[0].v1.tc.u = strip[1].v0.tc.u = strip[1].v1.tc.u = 1;

    const uint16_t ramp[] = { R, G, W, B };
    const fenix::texture_t row{ ramp, 4, 4, 1 };

    assert( fenix::fenix3d_render_model(
        cfg, { pixels, 16, 4, 4, 4 }, { 2, strip, {} }, &row, { { 0, 0, -1 }, 2, 2, .05f } ) );

    const uint16_t columns[] = { R, G, G, W, R, G, G, W, R, G, G, W, R, G, G, W };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, columns ) );

    // Depth between two divides. The green wall recedes from Z 1 to Z 3; its
    // pixel centres lie at 1.09, 1.33, 1.71 and 2.4. The red one stays at 1.6.
    const fenix::triangle_face_t receding[] = {
        { { { -1, 1, 1 }, { 0, 0 } }, { { 3, 3, 3 }, { 0, 0 } }, { { -1, -1, 1 }, { 0, 0 } }, { 0, 0, -1 } },
        { { { 3, 3, 3 }, { 0, 0 } }, { { 3, -3, 3 }, { 0, 0 } }, { { -1, -1, 1 }, { 0, 0 } },
            { 0, 0, -1 } } };
    fenix::model_t flat{ 2, square, {} };

    flat.trans.translate.z = 1.6f;
    flat.trans.scale = { 2, 2, 1 };

    const fenix::texture_t green{ &G, 1, 1, 1 }, red{ &R, 1, 1, 1 };
    const fenix::camera_t origin{ { 0, 0, 0 }, 2, 2, .05f };

    assert( fenix::fenix3d_render_model(
        cfg, { pixels, 16, 4, 4, 4 }, { 2, receding, {} }, &green, origin, depth, 16 ) );
    cfg.clear_depth = false;
    assert( fenix::fenix3d_render_model( cfg, { pixels, 16, 4, 4, 4 }, flat, &red, origin, depth, 16 ) );

    const uint16_t crossing[] = { G, G, R, R, G, G, R, R, G, G, R, R, G, G, R, R };
    assert( graphics_test::matches_rgb565( pixels, 16, 4, 4, 4, crossing ) );
}

static void fenix_texel_run_fixture() {
    // Texels that repeat along a row and texels that change, in half light.
    // U runs from 0 to 1 across eight pixels at one depth, so the centres
    // select texel .25, .75, 1.25 up to 3.75 of a row of five: each of the
    // first four, twice. Black comes first and comes again after white, so
    // a lit colour that is kept from one pixel to the next has to follow
    // the texel. The view starts out green: black here is drawn black.
    uint16_t pixels[64];

    for ( auto& p : pixels )
        p = G;

    fenix::triangle_face_t strip[] = { square[0], square[1] };
    strip[0].v1.tc.u = strip[1].v0.tc.u = strip[1].v1.tc.u = 1;

    const uint16_t ramp[] = { B, R, W, B, W };
    const fenix::texture_t row{ ramp, 5, 5, 1 };

    // Lit from behind with half ambient light: half of every channel.
    fenix::config_t cfg{};

    cfg.light = { 0, 0, 1 };
    cfg.ambient = .5f;
    assert( fenix::fenix3d_render_model(
        cfg, { pixels, 64, 8, 8, 8 }, { 2, strip, {} }, &row, { { 0, 0, -1 }, 2, 2, .05f } ) );

    constexpr uint16_t HalfR = 0x7800, HalfW = 0x7bef; // 15/0/0 and 15/31/15
    const uint16_t line[] = { B, B, HalfR, HalfR, HalfW, HalfW, B, B };
    uint16_t expected[64];

    for ( int i = 0; i < 64; ++i )
        expected[i] = line[i % 8];

    assert( graphics_test::matches_rgb565( pixels, 64, 8, 8, 8, expected ) );
}

static void fenix_texture_edge_fixture() {
    // Texture coordinates beyond the texture show its edge. U and V run from
    // -.5 to 1.5 across and down eight pixels at one depth, so the centres
    // lie at -.375, -.125, .125 up to 1.375: kept within 0 to 1 that is 0, 0,
    // .125, .375, .625, .875, 1 and 1. Across five texels, times 4, they
    // select texel 0, 0, 0, 1, 2, 3, 4 and 4; down four rows, times 3, they
    // select row 0, 0, 0, 1, 1, 2, 3 and 3.
    uint16_t pixels[64];

    for ( auto& p : pixels )
        p = B;

    fenix::triangle_face_t wide[] = { square[0], square[1] };

    for ( auto& face : wide )
        for ( auto* p : { &face.v0, &face.v1, &face.v2 } )
            p->tc = { p->pos.x > 0 ? 1.5f : -.5f, p->pos.y < 0 ? 1.5f : -.5f };

    // Every texel has a colour of its own, the blues from 1 to 20: the next
    // texel in a row is one step of blue on.
    uint16_t texels[20];

    for ( int i = 0; i < 20; ++i )
        texels[i] = uint16_t( i + 1 );

    const fenix::texture_t tex{ texels, 20, 5, 4 };
    fenix::config_t cfg{};

    cfg.flat_shading = false;
    assert( fenix::fenix3d_render_model(
        cfg, { pixels, 64, 8, 8, 8 }, { 2, wide, {} }, &tex, { { 0, 0, -1 }, 2, 2, .05f } ) );

    const int column[] = { 0, 0, 0, 1, 2, 3, 4, 4 }, line[] = { 0, 0, 0, 1, 1, 2, 3, 3 };
    uint16_t expected[64];

    for ( int y = 0; y < 8; ++y )
        for ( int x = 0; x < 8; ++x )
            expected[y * 8 + x] = texels[line[y] * 5 + column[x]];

    assert( graphics_test::matches_rgb565( pixels, 64, 8, 8, 8, expected ) );
}

static void fenix_texture_nan_fixture( int step ) {
    // A texture coordinate that is not a number shows the first texel. U is
    // 3e38 at one corner and -3e38 at another: their difference is beyond
    // the largest float, and times the slope of zero along the level edge
    // between the other two corners it is not a number, at every pixel.
    // The face is the lower left half of the view, its long edge included.
    uint16_t pixels[18];

    for ( auto& p : pixels )
        p = Guard;

    for ( int i = 0; i < 16; ++i )
        pixels[1 + i] = B;

    const fenix::triangle_face_t face{ { { -1, 1, 0 }, { 3e38f, 0 } }, { { 1, -1, 0 }, { 0, 0 } },
        { { -1, -1, 0 }, { -3e38f, 0 } }, { 0, 0, -1 } };
    const uint16_t row[] = { R, G, W, G, W };
    const fenix::texture_t tex{ row, 5, 5, 1 };
    fenix::config_t cfg{};

    cfg.flat_shading = false;
    cfg.perspective_step = step;
    assert( fenix::fenix3d_render_model(
        cfg, { pixels + 1, 16, 4, 4, 4 }, { 1, &face, {} }, &tex, { { 0, 0, -1 }, 2, 2, .05f } ) );

    const uint16_t expected[] = { R, B, B, B, R, R, B, B, R, R, R, B, R, R, R, R };
    assert( graphics_test::matches_rgb565( pixels + 1, 16, 4, 4, 4, expected ) );
    assert( pixels[0] == Guard && pixels[17] == Guard );
}

static void fenix_depth_range_property() {
    // The depth of a pixel of a face lies between the depths of the corners
    // of that face. Every corner here lies on the centre of a pixel, where
    // the depth of the pixel is that of the corner but for rounding, and
    // rounding must not carry it past. The view is 32 high with a focal scale
    // of 16 pixels and the depths are eighths, so the corners project exactly.
    // Seen from the origin without a turn, the depth of a corner is its Z.
    // The bounds go through 1/Z and back, as the depth of a pixel does.
    constexpr int w = 32, h = 32;
    uint16_t pixels[w * h];
    float depth[w * h];
    fenix::config_t cfg{};

    cfg.backface_culling = false;
    cfg.flat_shading = false;
    cfg.show_textures = false;

    const fenix::camera_t cam{ { 0, 0, 0 }, 1, 1, .05f };
    uint32_t seed = 1;
    const auto pick = [&]( int count ) {
        seed = seed * 1664525u + 1013904223u;
        return int( ( seed >> 8 ) % uint32_t( count ) );
    };
    int drawn = 0;

    for ( int k = 0; k < 2000; ++k ) {
        fenix::triangle_face_t face{ {}, {}, {}, { 0, 0, -1 } };
        float nearest = FLT_MAX, farthest = 0;

        for ( auto* p : { &face.v0, &face.v1, &face.v2 } ) {
            const float z = 1 + pick( 25 ) / 8.f;
            p->pos = { ( pick( w ) + .5f - w / 2 ) / 16 * z, ( h / 2 - ( pick( h ) + .5f ) ) / 16 * z, z };
            nearest = fminf( nearest, z );
            farthest = fmaxf( farthest, z );
        }

        const float low = 1.f / ( 1.f / nearest ), high = 1.f / ( 1.f / farthest );
        assert( fenix::fenix3d_render_model( cfg, { pixels, size_t( w * h ), w, h, w }, { 1, &face, {} },
            nullptr, cam, depth, size_t( w * h ) ) );

        for ( const float z : depth ) {
            if ( z == FLT_MAX ) continue;
            assert( z >= low && z <= high );
            ++drawn;
        }
    }

    assert( drawn > 100000 );
}

static void fenix_seam_property() {
    // A bumpy sheet larger than the view. The sheet has no openings, so any
    // background pixel is a crack between two faces that share an edge.
    constexpr int w = 400, h = 240, cells = 16;
    std::vector<fenix::triangle_point_t> grid;

    for ( int j = 0; j <= cells; ++j )
        for ( int i = 0; i <= cells; ++i )
            grid.push_back( { { -16 + 32.f * i / cells, -16 + 32.f * j / cells, .35f * sinf( i * 1.7f + j ) },
                { 0, 0 } } );

    std::vector<fenix::triangle_face_t> faces;

    for ( int j = 0; j < cells; ++j )
        for ( int i = 0; i < cells; ++i ) {
            const auto* p = &grid[size_t( j * ( cells + 1 ) + i )];
            faces.push_back( { p[0], p[1], p[cells + 1], { 0, 0, -1 } } );
            faces.push_back( { p[1], p[cells + 2], p[cells + 1], { 0, 0, -1 } } );
        }

    fenix::config_t cfg{};
    cfg.backface_culling = false;
    cfg.flat_shading = false;
    cfg.show_textures = false;

    fenix::camera_t cam{};
    cam.focal_length = 60;

    std::vector<uint16_t> pixels( size_t( w ) * h );

    for ( int k = 0; k < 110; ++k ) {
        std::fill( pixels.begin(), pixels.end(), B );

        fenix::model_t m{ uint32_t( faces.size() ), faces.data(), {} };
        m.trans.rotate = { .0013f * k, .0021f * k, .031f * k };
        assert(
            fenix::fenix3d_render_model( cfg, { pixels.data(), pixels.size(), w, h, w }, m, nullptr, cam ) );

        for ( const auto p : pixels )
            assert( p != B );
    }
}

static void crown_scene( int w, int h, const char* image ) {
    const size_t n = size_t( w ) * h;
    std::vector<uint16_t> pixels( n + 2, Guard );
    pocketos_fenix::Scene scene{ w, h, .9f, 3.14f / 4.f, false };
    const auto start = std::chrono::steady_clock::now();

    for ( int i = 0; i < 10; ++i )
        assert( pocketos_fenix::render( &scene, pixels.data() + 1 ) );

    const auto elapsed =
        std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - start ).count() / 10;
    const auto first = pixels;
    size_t background = 0, painted = 0;

    for ( size_t i = 1; i <= n; ++i ) {
        if ( pixels[i] == 0x8410 )
            ++background;
        else
            ++painted;
    }

    assert( background > n / 3 && painted > n / 100 );
    assert( pixels.front() == Guard && pixels.back() == Guard );

    if ( image ) {
        std::ofstream out( image, std::ios::binary );
        out << "P6\n" << w << " " << h << "\n255\n";

        for ( size_t i = 1; i <= n; ++i ) {
            const auto p = pixels[i];
            unsigned r = p >> 11, g = ( p >> 5 ) & 63, b = p & 31;
            const char rgb[] = { char( r << 3 | r >> 2 ), char( g << 2 | g >> 4 ), char( b << 3 | b >> 2 ) };

            out.write( rgb, 3 );
        }
    }

    scene.angle_x += .5f;
    scene.angle_y += .3f;
    assert( pocketos_fenix::render( &scene, pixels.data() + 1 ) );
    assert( pixels != first );
    scene.paths = true;
    assert( pocketos_fenix::render( &scene, pixels.data() + 1 ) );

    bool red = false, green = false, gold = false;

    for ( size_t i = 1; i <= n; ++i ) {
        red |= pixels[i] == R;
        green |= pixels[i] == G;
        gold |= pixels[i] == 0xfea0;
    }

    assert( red && green && gold );
    assert( pixels.front() == Guard && pixels.back() == Guard );
    printf( "FENIX %dx%d: %.2f ms/frame (host only), RASTA + KEHMRA verification PASS\n", w, h, elapsed );
}

static void fenix_profile_fixture() {
    using namespace pocketos_fenix;
    struct Fixture {
        uint32_t now = UINT32_MAX - 7;
        unsigned calls[4] = {};
        uint32_t elapsed[4] = {};
    } fixture;
    const RenderProbe probe = { &fixture,
        []( void* u ) {
            auto& f = *static_cast<Fixture*>( u );
            uint32_t t = f.now;

            f.now += 13;
            return t;
        },
        []( void* u, RenderStage stage, uint32_t elapsed ) {
            auto& f = *static_cast<Fixture*>( u );
            ++f.calls[unsigned( stage )];
            f.elapsed[unsigned( stage )] += elapsed;
        } };
    uint16_t baseline[60 * 40] = {}, pixels[60 * 40] = {};
    Scene plain{ 60, 40, .9f, .7f, false };

    assert( render( &plain, baseline ) );

    Scene monitored = plain;
    monitored.probe = probe;
    assert( render( &monitored, pixels ) );
    assert( std::equal( std::begin( baseline ), std::end( baseline ), std::begin( pixels ) ) );
    assert( fixture.calls[unsigned( RenderStage::Fenix )] == 1 &&
        fixture.calls[unsigned( RenderStage::ClearCopy )] == 1 );
    assert(
        !fixture.calls[unsigned( RenderStage::Rasta )] && !fixture.calls[unsigned( RenderStage::Kehmra )] );
    fixture = {};
    plain.paths = true;
    monitored.paths = true;
    assert( render( &plain, baseline ) && render( &monitored, pixels ) );
    assert( std::equal( std::begin( baseline ), std::end( baseline ), std::begin( pixels ) ) );
    assert( !fixture.calls[unsigned( RenderStage::Fenix )] );

    for ( auto stage : { RenderStage::Rasta, RenderStage::Kehmra, RenderStage::ClearCopy } ) {
        assert( fixture.calls[unsigned( stage )] == 1 && fixture.elapsed[unsigned( stage )] == 13 );
    }

    fixture = {};

    static Island island;
    island.restart();
    assert( island.render( baseline, 60, 40 ) && island.render( pixels, 60, 40, probe ) );
    assert( std::equal( std::begin( baseline ), std::end( baseline ), std::begin( pixels ) ) );
    assert( fixture.calls[unsigned( RenderStage::Fenix )] == 1 &&
        fixture.elapsed[unsigned( RenderStage::Fenix )] == 13 );
    assert( !fixture.calls[unsigned( RenderStage::Rasta )] &&
        !fixture.calls[unsigned( RenderStage::Kehmra )] &&
        !fixture.calls[unsigned( RenderStage::ClearCopy )] );
}

static void island_scene( int w, int h ) {
    static pocketos_fenix::Island scene;
    scene.restart();
    scene.yaw = .6f;

    const size_t n = size_t( w ) * h;
    std::vector<uint16_t> pixels( n + 2, Guard ), bands( n + 2, Guard );

    assert( scene.render( pixels.data() + 1, w, h ) );
    assert( scene.render( bands.data() + 1, w, h, size_t( w ) * 11 ) );
    assert( pixels == bands ); // Banded depth must not alter any visible pixel.
    assert( pixels.front() == Guard && pixels.back() == Guard );
    assert( pixels[1] != 0x8410 );
    scene.yaw += .15f;
    scene.advance( .5f );
    assert( scene.render( bands.data() + 1, w, h ) );
    assert( pixels != bands );
    assert( !scene.render( bands.data() + 1, w, h, size_t( w ) - 1 ) );
    assert( bands.front() == Guard && bands.back() == Guard );
}

int main( int argc, char** argv ) {
    raster_fixture();
    native_rectangle_fixture();
    raster_coverage_fixture();
    vector_fixture();
    packed_rgb565_pattern_fixture();
    fenix_fixture();
    fenix_near_clip_fixture();
    fenix_camera_fixture();
    fenix_light_fixture();
    fenix_shared_depth_fixture( 1 );
    fenix_shared_depth_fixture( 3 );
    fenix_last_pixel_fixture();
    fenix_band_fixture();
    fenix_perspective_step_fixture();
    fenix_seam_property();
    fenix_texel_run_fixture();
    fenix_texture_edge_fixture();
    fenix_depth_range_property();
    fenix_texture_nan_fixture( 1 );
    fenix_texture_nan_fixture( 4 );
    crown_scene( 800, 480, argc > 1 ? argv[1] : nullptr );
    crown_scene( 480, 800, nullptr );
    crown_scene( 1600, 960, nullptr );
    crown_scene( 240, 135, nullptr );
    crown_scene( 368, 448, nullptr );
    fenix_profile_fixture();
    island_scene( 800, 480 );
    island_scene( 368, 448 );
    island_scene( 720, 1280 );
    fenix_depth_clear_fixture();
    puts( "Native graphics: exact RGB565 fixtures, depth, clipping, guards and animation PASS" );
}
