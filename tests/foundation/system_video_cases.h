//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - system video cases
//

// Includes
#include "apps/system/video_profile.h"

TEST( System_VideoHistoryRetainsSlowFramesAndUsesAdaptiveAxis ) {
    using namespace pocketos_system;
    VideoHistory h{};

    EXPECT_EQ( h.scale(), 400u );
    EXPECT_TRUE( h.sample( 0, 3.8f, 259.6f ) );
    EXPECT_EQ( h.fps, 38u );
    EXPECT_EQ( h.latest(), 2596u );
    EXPECT_EQ( h.scale(), 3200u );
    EXPECT_EQ( h.offset( VideoHistory::length - 1, 100, h.scale() ), 81 );
    EXPECT_FALSE( h.sample( 249, 1.0f, 999.0f ) ); // millis()==0 was a genuine sample
    EXPECT_EQ( h.latest(), 2596u );
    EXPECT_TRUE( h.sample( 250, 8.2f, 121.2f ) );
    EXPECT_EQ( h.at( VideoHistory::length - 2 ), 2596u );
    EXPECT_EQ( h.latest(), 1212u );
    EXPECT_EQ( h.scale(), 3200u );

    for ( unsigned i = 2; i <= 25; ++i )
        EXPECT_TRUE( h.sample( 250 * i, 30.0f, 33.3f ) );

    EXPECT_EQ( h.scale(), 400u ); // old peak left the 6 second window
    EXPECT_EQ( h.offset( 0, 100, h.scale() ), 83 );
    EXPECT_EQ( h.offset( 0, 0, h.scale() ), 0 );

    VideoHistory wrap{};
    EXPECT_TRUE( wrap.sample( UINT32_MAX - 100u, 1, 1 ) );
    EXPECT_FALSE( wrap.sample( 148, 2, 2 ) );
    EXPECT_TRUE( wrap.sample( 149, 2, 2 ) );
    EXPECT_EQ( VideoHistory::tenths( -1 ), 0u );
    EXPECT_EQ( VideoHistory::tenths( 1000000000.f ), 1000000000u );
}

TEST( System_VideoProfilerViewsAndExactTimingStrings ) {
    using namespace pocketos_system;
    auto view = VideoView::Overview;

    for ( auto expected :
        { VideoView::Frame, VideoView::Loop, VideoView::Renderer, VideoView::Present, VideoView::Workload,
            VideoView::Cadence, VideoView::Rates, VideoView::Benchmark, VideoView::Overview } ) {
        view = next_video_view( view );
        EXPECT_EQ( view, expected );
    }

    EXPECT_EQ( next_profile_mode( 0, -1 ), 2 );
    EXPECT_EQ( next_profile_mode( 2, 1 ), 0 );
    EXPECT_EQ( next_profile_mode( 1, 1 ), 2 );

    char out[32];
    timing_value( out, sizeof( out ), -1 );
    EXPECT_STREQ( out, "--" );
    timing_value( out, sizeof( out ), 0 );
    EXPECT_STREQ( out, "0.000" );
    timing_value( out, sizeof( out ), 1 );
    EXPECT_STREQ( out, "0.001" );
    timing_value( out, sizeof( out ), 123456 );
    EXPECT_STREQ( out, "123.456" );
    timing_value( out, sizeof( out ), INT32_MAX );
    EXPECT_STREQ( out, "2147483.647" );
    workload_value( out, sizeof( out ), 2, 123 );
    EXPECT_STREQ( out, "12.3%" );
    workload_value( out, sizeof( out ), 3, -1 );
    EXPECT_STREQ( out, "--" );
    rate_value( out, sizeof( out ), -1 );
    EXPECT_STREQ( out, "--" );
    rate_value( out, sizeof( out ), 0 );
    EXPECT_STREQ( out, "0.0" );
    rate_value( out, sizeof( out ), 82 );
    EXPECT_STREQ( out, "8.2" );
    count_value( out, sizeof( out ), -1 );
    EXPECT_STREQ( out, "--" );
    count_value( out, sizeof( out ), 0 );
    EXPECT_STREQ( out, "0" );

    for ( const auto& dims :
        { Layout( 240, 135 ), Layout( 135, 240 ), Layout( 1280, 720 ), Layout( 720, 1280 ) } ) {
        const auto source = profile_source( dims );
        EXPECT_TRUE( dims.body.contains( source.x, source.y ) );
        EXPECT_TRUE( dims.body.contains( source.x + source.w - 1, source.y + source.h - 1 ) );
        EXPECT_FALSE( dims.details.contains( source.x, source.y ) );
    }
}

TEST( System_VideoProfilerNavigatesCapturesAndRejectsMislabeledSnapshots ) {
    using namespace pocketos_system;
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( os->app_launch( "SYSTEM" ) );
    s->silk.finish_motion( *os );

    PocketOSAppContext c( os.get(), "SYSTEM" );
    const auto& app = s->apps[s->current_app];

    EXPECT_TRUE( s->service_registry.set( "/POWER/ready", PocketOSValue::boolean( true ), 0 ) );

    auto integer = [&]( const char* path, int value ) {
        EXPECT_TRUE( s->service_registry.set( path, PocketOSValue::integer( value ), 0 ) );
    };
    integer( "/VIDEO/profile_mode", 0 );
    integer( "/VIDEO/profile_snapshot_mode", 0 );
    integer( "/VIDEO/profile_samples", 8 );
    integer( "/VIDEO/profile_orientation", 270 );
    integer( "/VIDEO/profile_rotate_path", 2 );
    integer( "/VIDEO/profile_total_us", 259600 );
    integer( "/VIDEO/profile_total_avg_us", 255200 );
    integer( "/VIDEO/profile_total_peak_us", 270000 );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/profile_app", PocketOSValue::string( "SYSTEM" ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/fps", PocketOSValue::real( 3.8f ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/frame_ms", PocketOSValue::real( 259.6f ), 0 ) );

    constexpr int W = 360, H = 250, N = W * H;
    std::vector<uint16_t> fb( N + 2, 0xa55a );

    os->platform_.video_width = W;
    os->platform_.video_height = H;
    s->graphics.attach( fb.data() + 1, N, W, H );
    app.init( c );

    // Reference catalogue includes power and storage: Core, Memory, Power,
    // Storage, Video. All further interactions stay inside SYSTEM.
    for ( int i = 0; i < 4; ++i )
        EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyRight } ) );

    auto paint = [&] {
        s->graphics.begin_frame();
        app.update( c );
        EXPECT_EQ( fb.front(), 0xa55a );
        EXPECT_EQ( fb.back(), 0xa55a );
        return std::vector<uint16_t>( fb.begin() + 1, fb.end() - 1 );
    };
    const auto overview = paint();

    EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyActivate } ) );

    const auto live = paint();
    EXPECT_TRUE( live != overview );

    // Independently authored reference position: row 1 is y=83..105,
    // with an opaque surface and a background gap below the column header.
    EXPECT_EQ( fb[1 + 83 * W + 19], c.theme_color( PocketOSThemeColor::Surface ) );
    EXPECT_EQ( fb[1 + 81 * W + 19], c.theme_color( PocketOSThemeColor::Background ) );

    PocketOSEvent source{};
    source.type = PocketOSEventType::Tap;
    source.x = 180;
    source.y = 51;
    EXPECT_TRUE( app.event( c, source ) );
    EXPECT_EQ( c.service_int( "VIDEO", "profile_mode" ), 1 );

    const auto waiting = paint();
    EXPECT_TRUE( waiting != live );

    // Old-mode values must not bleed under the newly selected source label.
    integer( "/VIDEO/profile_total_us", 1234 );
    EXPECT_TRUE( paint() == waiting );
    integer( "/VIDEO/profile_snapshot_mode", 1 );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/profile_app", PocketOSValue::string( "FENIX" ), 0 ) );

    auto detail = paint();
    EXPECT_TRUE( detail != waiting );
    EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyDown } ) );
    EXPECT_EQ( c.service_int( "VIDEO", "profile_mode" ), 2 );
    EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyUp } ) );
    EXPECT_EQ( c.service_int( "VIDEO", "profile_mode" ), 1 );

    for ( int i = 0; i < 7; ++i ) {
        EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyActivate } ) );

        auto next = paint();
        EXPECT_TRUE( next != detail );
        detail = std::move( next );
    }

    EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyActivate } ) );
    EXPECT_TRUE( paint() == overview );
    EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyRight } ) );
    EXPECT_STREQ( s->apps[s->current_app].id, "SYSTEM" );
    EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyLeft } ) );
    EXPECT_TRUE( paint() == overview );
}

#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
TEST( System_VideoRetainsExactScenesOnAlternatingPagesAndInvalidatesOnChange ) {
    using namespace pocketos_system;
    TestPlatformState platform;
    auto os = make_os( platform );
    auto* s = os->state_;

    os->set_animations_enabled( false );
    EXPECT_TRUE( os->app_launch( "SYSTEM" ) );
    s->silk.finish_motion( *os );

    PocketOSAppContext c( os.get(), "SYSTEM" );
    const auto& app = s->apps[s->current_app];

    EXPECT_TRUE( s->service_registry.set( "/POWER/ready", PocketOSValue::boolean( true ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/frame_ms", PocketOSValue::real( 259.6f ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/fps", PocketOSValue::real( 3.8f ), 0 ) );

    constexpr int W = 240, H = 135, N = W * H;
    std::vector<uint16_t> a( N + 2, 0xa55a ), b( N + 2, 0xa55a );
    auto& g = s->graphics;

    os->platform_.video_width = W;
    os->platform_.video_height = H;
    g.attach( a.data() + 1, N, W, H );
    app.init( c );

    for ( int i = 0; i < 4; ++i )
        EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyRight } ) );

    auto paint = [&] {
        g.begin_frame();
        app.update( c );
    };
    auto logical = [&] {
        const auto* p = static_cast<const pocketos::Graphics&>( g ).pixels();
        return std::vector<uint16_t>( p, p + N );
    };

    paint();

    const auto initial = logical();
    const auto hits = g.retained_hits();

    g.attach_next( b.data() + 1, N );
    paint();
    EXPECT_EQ( g.retained_hits(), hits + 1 );
    EXPECT_FALSE( g.damage().valid );
    EXPECT_TRUE( logical() == initial );
    EXPECT_EQ( b[1], 0xa55a ); // stale back page not copied or drawn for identical front

    // First change renders into b. Next change must patch older retained a,
    // not the latest displayed b, then compare against a complete rebuild.
    platform.ms += 250;
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/frame_ms", PocketOSValue::real( 20.0f ), 0 ) );
    paint();
    EXPECT_TRUE( logical() != initial );

    const auto newer = logical();
    g.attach_next( a.data() + 1, N );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/render_fps", PocketOSValue::real( 8.2f ), 0 ) );

    const auto before_patch = g.retained_hits();
    paint();
    EXPECT_EQ( g.retained_hits(), before_patch + 1 );

    const auto incremental_alt = logical();
    EXPECT_TRUE( incremental_alt != newer );
    g.attach( a.data() + 1, N, W, H );
    paint();
    EXPECT_TRUE( logical() == incremental_alt );

    // Persistent page change updates an FPS field without rewriting chrome
    // or the graph. Exact RGB565 parity includes all AA text around it.
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/render_fps", PocketOSValue::real( 123.4f ), 0 ) );
    paint();

    const auto rate_patch = logical();
    const auto d = g.damage();
    const auto rate_box = Layout( W, H ).ref( 18, 56, 162, 36 );

    EXPECT_TRUE( d.valid );
    EXPECT_TRUE( d.x >= rate_box.x );
    EXPECT_TRUE( d.y >= rate_box.y );
    EXPECT_TRUE( d.x + d.w <= rate_box.x + rate_box.w );
    EXPECT_TRUE( d.y + d.h <= rate_box.y + rate_box.h );
    g.attach( a.data() + 1, N, W, H );
    paint();
    EXPECT_TRUE( logical() == rate_patch );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/render_fps", PocketOSValue::real( 8.2f ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/present_fps", PocketOSValue::real( 15.7f ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/skipped_same_pixels", PocketOSValue::integer( 123 ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/skipped_no_damage", PocketOSValue::integer( 5 ), 0 ) );
    platform.ms += 250;
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/frame_ms", PocketOSValue::real( 999.0f ), 0 ) );
    paint();

    const auto changed = logical();
    g.attach( a.data() + 1, N, W, H );
    paint();
    EXPECT_TRUE( logical() == changed ); // graph + label parity

    const auto fresh = a;
    g.pixel( 1, 1, 0xF800 ); // overlays may overlap the retained page
    EXPECT_TRUE( a != fresh );
    paint();
    EXPECT_TRUE( a == fresh );
    s->theme_dark = !s->theme_dark;
    paint();
    EXPECT_TRUE( a != fresh );
    EXPECT_EQ( a.front(), 0xa55a );
    EXPECT_EQ( a.back(), 0xa55a );
    EXPECT_EQ( b.front(), 0xa55a );
    EXPECT_EQ( b.back(), 0xa55a );
    EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyActivate } ) );
    paint();

    const auto profile = a;
    const auto profile_hits = g.retained_hits();

    paint();
    EXPECT_EQ( g.retained_hits(), profile_hits + 1 );
    EXPECT_TRUE( a == profile );
    EXPECT_FALSE( g.damage().valid ); // same persistent page, genuinely no write
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/profile_total_us", PocketOSValue::integer( 31000 ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/profile_samples", PocketOSValue::integer( 5 ), 0 ) );
    EXPECT_TRUE( s->service_registry.set( "/VIDEO/profile_snapshot_mode", PocketOSValue::integer( 0 ), 0 ) );
    paint();

    const auto incremental = a;
    EXPECT_TRUE( g.damage().valid );
    g.attach( a.data() + 1, N, W, H );
    paint();
    EXPECT_TRUE( a == incremental ); // complete independent fresh-path parity
}
#endif

TEST( System_VideoBenchmarkHasIdenticalMotionInBothOrientations ) {
    using namespace pocketos_system;

    for ( const int side : { 135, 720 } ) {
        const int long_side = side == 135 ? 240 : 1280;
        const auto landscape = benchmark_area( Layout( long_side, side ) );
        const auto portrait = benchmark_area( Layout( side, long_side ) );

        EXPECT_EQ( landscape.w, portrait.w );
        EXPECT_EQ( landscape.h, portrait.h );

        int pixels = 0;

        for ( int i = 0; i < 64; ++i ) {
            const auto a = benchmark_cell( landscape, i ), b = benchmark_cell( portrait, i );
            EXPECT_EQ( a.w, b.w );
            EXPECT_EQ( a.h, b.h );
            EXPECT_EQ( a.x - landscape.x, b.x - portrait.x );
            EXPECT_EQ( a.y - landscape.y, b.y - portrait.y );
            pixels += a.w * a.h;
        }

        EXPECT_EQ( pixels, landscape.w * landscape.h );
    }

    EXPECT_EQ( benchmark_marker( 63 ), 63 );
    EXPECT_EQ( benchmark_marker( 64 ), 0 );
}

#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
TEST( System_VideoBenchmarkRunsAndPausesWithExactFullAndSparseMotion ) {
    using namespace pocketos_system;
    std::vector<uint16_t> first;

    for ( const auto& dims : { Layout( 240, 135 ), Layout( 135, 240 ) } ) {
        TestPlatformState platform;
        auto os = make_os( platform );
        auto* s = os->state_;

        os->set_animations_enabled( false );
        EXPECT_TRUE( os->app_launch( "SYSTEM" ) );
        s->silk.finish_motion( *os );

        PocketOSAppContext c( os.get(), "SYSTEM" );
        const auto& app = s->apps[s->current_app];

        EXPECT_TRUE( s->service_registry.set( "/POWER/ready", PocketOSValue::boolean( true ), 0 ) );

        const int W = dims.width, H = dims.height, N = W * H;
        std::vector<uint16_t> a( N + 2, 0xa55a ), b( N + 2, 0xa55a );
        auto& g = s->graphics;

        os->platform_.video_width = W;
        os->platform_.video_height = H;
        g.attach( a.data() + 1, N, W, H );
        app.init( c );

        for ( int i = 0; i < 4; ++i )
            EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyRight } ) );

        for ( int i = 0; i < 8; ++i )
            EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyActivate } ) );

        auto paint = [&] {
            g.begin_frame();
            app.update( c );
        };
        auto logical = [&] {
            const auto* p = static_cast<const pocketos::Graphics&>( g ).pixels();
            return std::vector<uint16_t>( p, p + N );
        };
        auto pattern = [&] {
            const auto image = logical();
            const auto r = benchmark_area( dims );
            std::vector<uint16_t> pixels;

            for ( int y = r.y; y < r.y + r.h; ++y )
                pixels.insert( pixels.end(), image.begin() + y * W + r.x, image.begin() + y * W + r.x + r.w );

            return pixels;
        };

        paint();

        const auto phase_one = pattern();

        if ( first.empty() )
            first = phase_one;
        else
            EXPECT_TRUE( first == phase_one );

        g.attach_next( b.data() + 1, N );
        paint();

        const auto phase_two = pattern();
        EXPECT_EQ( phase_one.size(), phase_two.size() );

        for ( size_t i = 0; i < phase_one.size(); ++i )
            EXPECT_TRUE( phase_one[i] != phase_two[i] );

        g.attach_next( a.data() + 1, N );
        paint();

        const auto phase_three = pattern();
        EXPECT_TRUE( phase_three != phase_two );
        EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyUp } ) ); // pause
        paint();
        EXPECT_TRUE( pattern() == phase_three );

        const auto paused = logical();
        paint();
        EXPECT_FALSE( g.damage().valid );
        EXPECT_TRUE( logical() == paused );

        // The touch toggle works while paused, changes only its own pixels,
        // stays in sync with the console, and does not change benchmark phase.
        const auto button = benchmark_log_control( dims );
        const PocketOSEvent tap{
            PocketOSEventType::Tap, int16_t( button.x + button.w / 2 ), int16_t( button.y + button.h / 2 ) };

        os->platform_.diagnostic_enable = []( void* u, bool on ) { fixture( u ).restarts = on ? 1 : 0; };
        EXPECT_TRUE( c.console_execute( "log serial off" ) );
        paint();

        const auto off = logical();
        EXPECT_TRUE( app.event( c, tap ) );
        EXPECT_TRUE( c.serial_logging_enabled() );
        EXPECT_EQ( platform.restarts, 1 );
        paint();

        const auto on = logical();
        EXPECT_TRUE( off != on );

        for ( int y = 0; y < H; ++y )
            for ( int x = 0; x < W; ++x )
                if ( !button.contains( x, y ) )
                    EXPECT_EQ( off[size_t( y ) * W + x], on[size_t( y ) * W + x] );

        EXPECT_TRUE( pattern() == phase_three );
        EXPECT_TRUE( app.event( c, tap ) );
        EXPECT_FALSE( c.serial_logging_enabled() );
        EXPECT_EQ( platform.restarts, 0 );
        paint();
        EXPECT_TRUE( logical() == off );
        EXPECT_TRUE( c.console_execute( "log serial on" ) );
        paint();
        EXPECT_TRUE( logical() == on );
        EXPECT_TRUE( c.console_execute( "log serial off" ) );
        paint();
        EXPECT_TRUE( logical() == off );

        const auto paused_with_log = logical();
        g.attach( b.data() + 1, N, W, H );
        paint();
        EXPECT_TRUE( logical() == paused_with_log );
        EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyDown } ) ); // select sparse
        paint();

        const auto sparse = pattern();
        EXPECT_TRUE( sparse != phase_three );
        EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyUp } ) ); // resume
        paint();

        const auto sparse_next = pattern();
        int changed = 0;

        for ( size_t i = 0; i < sparse.size(); ++i )
            if ( sparse[i] != sparse_next[i] ) ++changed;

        const auto area = benchmark_area( dims ), cell3 = benchmark_cell( area, 3 ),
                   cell4 = benchmark_cell( area, 4 );
        EXPECT_EQ( changed, cell3.w * cell3.h + cell4.w * cell4.h );
        EXPECT_TRUE( app.event( c, { PocketOSEventType::KeyUp } ) );
        paint();

        const auto sparse_paused = logical();
        g.attach( a.data() + 1, N, W, H );
        paint();
        EXPECT_TRUE( logical() == sparse_paused );
        EXPECT_EQ( a.front(), 0xa55a );
        EXPECT_EQ( a.back(), 0xa55a );
        EXPECT_EQ( b.front(), 0xa55a );
        EXPECT_EQ( b.back(), 0xa55a );
    }
}
#endif
