//
//   ###   ####  #### ##### ####  #####
//  #   # #     #     #     #   #   #
//  ##### #     #     ####  ####    #
//  #   # #     #     #     #       #
//  #   #  ####  #### ##### #       #
//
//  PocketOS - acceptance - display acceptance
//

// Includes
#include "pocketos/display_profile.h"
#include "apps/launcher/catalogue.h"
// Reconstructed from RC1 acceptance/display_acceptance.cpp.
// Current source manifest and CONSOLE, with an explicit native-byte oracle.
#include "pocketos/internal.h"
#include "silk/silk.h"
#include "apps/launcher/vector_icons.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
struct Profile {
    const char* name;
    int w, h;
    PocketOSPixelFormat format;
    int buttons;
    bool full;
};

constexpr Profile profiles[] = { { "mono_128x64_2btn", 128, 64, PocketOSPixelFormat::Mono1, 2, false },
    { "epaper_250x122_4btn", 250, 122, PocketOSPixelFormat::Gray2, 4, false },
    { "rgb565_160x128_2btn", 160, 128, PocketOSPixelFormat::RGB565, 2, true },
    { "rgb565_240x160_2btn", 240, 160, PocketOSPixelFormat::RGB565, 2, true },
    { "rgb565_320x240_2btn", 320, 240, PocketOSPixelFormat::RGB565, 2, true },
    { "rgb565_448x368_2btn", 448, 368, PocketOSPixelFormat::RGB565, 2, true },
    { "rgb565_800x480_8btn", 800, 480, PocketOSPixelFormat::RGB565, 8, true },
    { "rgb888_1280x800_32btn", 1280, 800, PocketOSPixelFormat::RGB888, 32, true } };

size_t stride( const Profile& p ) {
    switch ( p.format ) {
    case PocketOSPixelFormat::Mono1:
        return ( p.w + 7 ) / 8;
    case PocketOSPixelFormat::Gray2:
        return ( p.w + 3 ) / 4;
    case PocketOSPixelFormat::RGB565:
        return p.w * 2;
    case PocketOSPixelFormat::RGB888:
        return p.w * 3;
    default:
        return 0;
    }
}

struct Harness {
    explicit Harness( Profile p ) : profile( p ), fb( size_t( p.w ) * p.h ), native( stride( p ) * p.h ) {}

    Profile profile;
    std::vector<uint16_t> fb;
    std::vector<uint8_t> native;
    uint32_t ms = 0, tick = 0;
    unsigned blits = 0;
    bool bounds_ok = true;
};

Harness& h( void* u ) {
    return *static_cast<Harness*>( u );
}

void channels( uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b ) {
    r = uint8_t( ( ( c >> 11 ) & 31u ) * 255u / 31u );
    g = uint8_t( ( ( c >> 5 ) & 63u ) * 255u / 63u );
    b = uint8_t( ( c & 31u ) * 255u / 31u );
}

void encode( Harness& a, int x, int y, uint16_t c ) {
    uint8_t r, g, b;
    channels( c, r, g, b );

    unsigned l = ( r * 77u + g * 150u + b * 29u ) >> 8;
    uint8_t* row = a.native.data() + size_t( y ) * stride( a.profile );

    switch ( a.profile.format ) {
    case PocketOSPixelFormat::Mono1: {
        unsigned mask = 128u >> ( x % 8 );
        row[x / 8] = uint8_t( ( row[x / 8] & ~mask ) | ( l >= 128 ? mask : 0 ) );
        break;
    }
    case PocketOSPixelFormat::Gray2: {
        unsigned shift = 6 - 2 * ( x % 4 );
        row[x / 4] = uint8_t( ( row[x / 4] & ~( 3u << shift ) ) | ( ( ( l * 3u + 127u ) / 255u ) << shift ) );
        break;
    }
    case PocketOSPixelFormat::RGB565:
        row[2 * x] = uint8_t( c );
        row[2 * x + 1] = uint8_t( c >> 8 );
        break;
    case PocketOSPixelFormat::RGB888:
        row[3 * x] = r;
        row[3 * x + 1] = g;
        row[3 * x + 2] = b;
        break;
    default:
        break;
    }
}

void blit( void* u, int x, int y, int w, int height, const uint16_t* pixels, int pitch ) {
    auto& a = h( u );
    ++a.blits;

    if ( !pixels || x < 0 || y < 0 || w <= 0 || height <= 0 || x + w > a.profile.w ||
        y + height > a.profile.h || pitch != a.profile.w ) {
        a.bounds_ok = false;
        return;
    }

    for ( int j = 0; j < height; ++j )
        for ( int i = 0; i < w; ++i )
            encode( a, x + i, y + j, pixels[j * pitch + i] );
}

bool init( void* u, PocketOSPlatformState* s ) {
    auto& a = h( u );
    s->video_ready = s->buttons_ready = s->serial_ready = true;
    s->button_press_count[a.profile.buttons - 1] = 1;

    if ( a.profile.full ) {
        s->touch_ready = s->imu_ready = s->rtc_ready = s->power_ready = true;
        s->storage_ready = s->audio_ready = s->network_ready = true;
        s->rtc_hour = 12;
        s->rtc_minute = 34;
        s->battery_percent = 76;
    }

    return true;
}

bool check( bool good, const char* why ) {
    if ( !good ) std::fprintf( stderr, "FAIL: %s\n", why );
    return good;
}

// Check all vector assets at even, odd and large output sizes.
bool icon_probe( PocketOS& os ) {
    using namespace pocketos_launcher_icons;
    Raster raster;
    bool ok = true;
    const int sizes[] = { 24, 31, 40, 73, 115 };

    for ( const int size : sizes ) {
        std::vector<uint32_t> hashes;
        for ( const auto& entry : paths ) {
            ok &= check( raster.render( entry.id, size ), "vector icon rasterizes" );

            bool solid = false, partial = false, border_clear = true;
            uint32_t hash = 2166136261u;

            for ( int y = 0; y < size; ++y )
                for ( int x = 0; x < size; ++x ) {
                    const int i = y * size + x;
                    const unsigned alpha = ( raster.pixels[i / 2] >> ( ( i & 1 ) ? 0 : 4 ) ) & 15;

                    solid |= alpha == 15;
                    partial |= alpha > 0 && alpha < 15;

                    if ( ( x == 0 || y == 0 || x == size - 1 || y == size - 1 ) && alpha )
                        border_clear = false;

                    hash = ( hash ^ alpha ) * 16777619u;
                }

            ok &= check( solid && partial && border_clear, entry.id );

            for ( const auto existing : hashes )
                ok &= check( existing != hash, "distinct vector icons" );

            hashes.push_back( hash );

            const int bytes = ( size * size + 1 ) / 2;
            std::vector<uint8_t> original( raster.pixels, raster.pixels + bytes );
            bool reused = false;

            ok &= check(
                raster.render( entry.id, size, &reused ) && reused, "identical vector key hits mask cache" );
            ok &= check(
                std::memcmp( original.data(), raster.pixels, bytes ) == 0, "cached mask is byte identical" );
        }
    }

    bool reused = true;
    ok &= check( raster.render( "CORE", 64, &reused ) && !reused, "different icon misses" );
    ok &= check( raster.render( "CORE", 65, &reused ) && !reused, "resize misses" );
    ok &= check( raster.render( "RIDDIM", 65, &reused ) && !reused, "page change misses" );
    ok &= check( !raster.render( "UNKNOWN", 65, &reused ) && !reused, "unknown icon misses" );
    ok &= check( raster.render( "RIDDIM", 65, &reused ) && reused, "valid cache survives fallback" );

    for ( size_t i = 0; i < os.state_->app_count; ++i )
        ok &= check( find( os.state_->apps[i].id ) != nullptr, "catalogue icon coverage" );

    ok &= check(
        !raster.render( "UNKNOWN", 64 ) && !raster.render( "CORE", 23 ) && !raster.render( "CORE", 121 ),
        "small/unknown icon fallback" );
    return ok;
}

bool load( const char* name, std::string& data ) {
    std::string path = std::string( "scripts/" ) + name;
    FILE* f = std::fopen( path.c_str(), "rb" );

    if ( !f ) return false;

    char b[512];
    size_t n;

    while ( ( n = std::fread( b, 1, sizeof( b ), f ) ) != 0 )
        data.append( b, n );

    bool ok = std::feof( f ) && !std::ferror( f );
    std::fclose( f );
    return ok;
}

bool write_image( const Harness& a, const std::string& directory, const char* name ) {
    const auto& p = a.profile;
    bool gray = p.format == PocketOSPixelFormat::Mono1 || p.format == PocketOSPixelFormat::Gray2;
    std::string path = directory + "/" + name + ( gray ? ".pgm" : ".ppm" );
    FILE* f = std::fopen( path.c_str(), "wb" );

    if ( !f ) return false;
    std::fprintf( f, "P%d\n%d %d\n255\n", gray ? 5 : 6, p.w, p.h );

    for ( int y = 0; y < p.h; ++y )
        for ( int x = 0; x < p.w; ++x ) {
            const uint8_t* row = a.native.data() + size_t( y ) * stride( p );
            if ( p.format == PocketOSPixelFormat::Mono1 )
                std::fputc( ( row[x / 8] & ( 128u >> ( x % 8 ) ) ) ? 255 : 0, f );
            else if ( p.format == PocketOSPixelFormat::Gray2 )
                std::fputc( ( ( row[x / 4] >> ( 6 - 2 * ( x % 4 ) ) ) & 3u ) * 85u, f );
            else if ( p.format == PocketOSPixelFormat::RGB888 )
                std::fwrite( row + 3 * x, 1, 3, f );
            else {
                uint8_t r, g, b;
                channels( uint16_t( row[2 * x] | ( row[2 * x + 1] << 8 ) ), r, g, b );
                std::fputc( r, f );
                std::fputc( g, f );
                std::fputc( b, f );
            }
        }

    bool ok = !std::ferror( f );
    return std::fclose( f ) == 0 && ok;
}

// Render the real launcher callbacks (not a separate design mockup).
// Each color profile produces reviewable screenshots in both themes and
// verifies stable redraws, pagination and noninteractive grid boundaries.
bool launcher_probe( Harness& a, PocketOS& os, const std::string& directory ) {
    auto* s = os.state_;

    if ( !check( s->app_count > 10 && std::strcmp( s->apps[0].id, "LAUNCHER" ) == 0, "launcher catalogue" ) )
        return false;

    auto& app = s->apps[0];
    if ( !check( app.init && app.update && app.event, "launcher callbacks" ) ) return false;

    PocketOSAppContext c( &os, app.id );
    const bool saved_dark = s->theme_dark;
    const int saved_app = s->current_app;

    s->current_app = 0;
    app.init( c );

    bool ok = true;
    auto render_frame = [&]() {
        s->graphics.begin_frame();
        app.update( c );

        // Include the real title bar and normal shell chrome in the artifact.
        pocketos::render_shell_overlay( os );
        return pocketos::driver_video_present( os );
    };

    // Stable-page assertions deliberately sample after the real transition
    // deadline. The production easing/offset/activation guard is exercised
    // separately below and in the full-frame Foundation pixel tests.
    auto render = [&]() {
        a.ms += 240;
        return render_frame();
    };

    s->theme_dark = false;
    ok &= check( render(), "light launcher present" );

    const auto first = a.fb;

    if ( a.profile.w == 800 && a.profile.h == 480 ) {
        // Project non-background pixels from the first tile row into runs.
        // Apps have individual accent colors; geometry is independent of them.
        const uint16_t background = c.theme_color( PocketOSThemeColor::Background );
        std::vector<std::pair<int, int>> runs;
        int top = 480;

        for ( int x = 0; x < 800; ++x ) {
            bool hit = false;

            for ( int y = 44; y < 140; ++y )
                if ( first[y * 800 + x] != background ) {
                    hit = true;
                    if ( y < top ) top = y;
                }

            if ( hit ) {
                if ( runs.empty() || runs.back().second != x )
                    runs.emplace_back( x, x + 1 );
                else
                    runs.back().second = x + 1;
            }
        }

        ok &= check( runs.size() == 7, "seven M-profile launcher tiles" );

        if ( runs.size() == 7 ) {
            const int gap1 = runs[1].first - runs[0].second;
            const int gap2 = runs[2].first - runs[1].second;

            ok &= check( gap1 == 12 && gap2 == 12, "compact equal horizontal gaps" );
            ok &= check( std::abs( gap1 - ( top - 32 ) ) <= 2, "horizontal gap matches top clearance" );
            ok &= check(
                std::abs( runs[0].first - ( 800 - runs.back().second ) ) <= 1, "compact grid centered" );
        }

        PocketOSEvent outside{};
        outside.type = PocketOSEventType::Tap;
        outside.x = 10;
        outside.y = 100;
        ok &= check( pocketos::dispatch_shell_event( os, outside ) == pocketos::SilkDispatchResult::Ignored,
            "blank outer margin is not an app tile" );
    }

    const std::string prefix = std::string( "launcher_" ) + a.profile.name;
    ok &= check( write_image( a, directory, ( prefix + "_light" ).c_str() ), "light launcher screenshot" );
    ok &= check( render() && first == a.fb, "identical light launcher redraw" );

    // Reference geometry from the published display standard.
    const auto t = pocketos::display_tokens( a.profile.w, a.profile.h );
    const int top = t.titlebar + t.gap;
    const int cell = t.tile + t.gap / 2 + t.normal_font + t.gap;
    const int columns = ( a.profile.w + t.gap ) / ( t.tile + t.gap );
    const pocketos_launcher::VisibleCatalogue visible(
        static_cast<int>( s->app_count ), [&]( int i ) { return s->apps[i].id; } );
    const int launchable = visible.count - 1;
    const int initial_rows = ( a.profile.h - top + t.gap ) / cell;
    const int bottom = a.profile.h - ( launchable > columns * initial_rows ? t.small_font + t.gap : 0 );
    const int rows = ( bottom - top + t.gap ) / cell;
    const int slots = rows * columns;

    if ( !check( slots > 0, "at least one tile fits" ) ) return false;

    const int pages = ( launchable + slots - 1 ) / slots;
    const int grid_left = ( a.profile.w - ( columns * ( t.tile + t.gap ) - t.gap ) ) / 2;
    PocketOSEvent event{};

    event.type = PocketOSEventType::Tap;
    event.x = -1;
    event.y = 60;
    ok &= check( pocketos::dispatch_shell_event( os, event ) == pocketos::SilkDispatchResult::Ignored,
        "reject outside-left tap" );

    // Independently calculated reference footer geometry. On 240x160
    // all ten controls fill the width, so x=0 is a valid first-page tap.
    if ( pages > 1 ) {
        const bool direct = a.profile.w / pages >= 18;
        const int controls = direct ? pages : 3;
        const int pitch = a.profile.w / controls < 28 ? a.profile.w / controls : 28;
        const int left = ( a.profile.w - controls * pitch ) / 2;
        const int right = left + controls * pitch;

        event.y = static_cast<int16_t>( bottom );
        event.x = static_cast<int16_t>( left - 1 );
        ok &= check( pocketos::dispatch_shell_event( os, event ) == pocketos::SilkDispatchResult::Ignored,
            "reject left of pagination control" );
        event.x = static_cast<int16_t>( right );
        ok &= check( pocketos::dispatch_shell_event( os, event ) == pocketos::SilkDispatchResult::Ignored,
            "reject right of pagination control" );
        event.x = static_cast<int16_t>( left );
        event.y = static_cast<int16_t>( a.profile.h );
        ok &= check( pocketos::dispatch_shell_event( os, event ) == pocketos::SilkDispatchResult::Ignored,
            "reject below display" );

        // Real Silk dispatch with default global swipe actions still enabled.
        // Every visible page dot must be directly accessible via a tap.
        if ( direct ) {
            event.y = static_cast<int16_t>( bottom );
            event.x = static_cast<int16_t>( right - 1 );
            pocketos::dispatch_shell_event( os, event );
            ok &= check( render_frame() && first == a.fb, "page transition starts at exact source" );
            a.ms += 120;
            ok &= check( render_frame() && first != a.fb, "moving page reaches non-source midpoint" );

            PocketOSEvent early{};
            early.type = PocketOSEventType::Tap;
            early.x = static_cast<int16_t>( grid_left + t.tile / 2 );
            early.y = static_cast<int16_t>( top + t.tile / 2 );
            pocketos::dispatch_shell_event( os, early );
            ok &= check( s->current_app == 0, "moving page rejects tile activation" );
            ok &= check( s->current_app == 0 && render() && first != a.fb,
                "rightmost footer pixel selects final page" );
            event.x = static_cast<int16_t>( left );
            pocketos::dispatch_shell_event( os, event );
            ok &= check( s->current_app == 0 && render() && first == a.fb,
                "leftmost footer pixel selects first page" );
        }

        std::vector<std::vector<uint16_t>> page_frames;
        event.y = static_cast<int16_t>( ( bottom + a.profile.h ) / 2 );
        if ( !direct ) page_frames.push_back( first );

        for ( int page = direct ? 0 : 1; page < pages; ++page ) {
            event.x = static_cast<int16_t>( left + ( direct ? page : 2 ) * pitch + pitch / 2 );
            pocketos::dispatch_shell_event( os, event );
            ok &= check( s->current_app == 0 && render(), "footer tap stays in launcher" );

            for ( const auto& prior : page_frames )
                ok &= check( prior != a.fb, "distinct footer page frame" );

            page_frames.push_back( a.fb );
        }

        event.x = static_cast<int16_t>( left + ( direct ? 0 : 2 ) * pitch + pitch / 2 );
        pocketos::dispatch_shell_event( os, event );
        ok &= check( render() && first == a.fb, "footer first page restores original" );

        if ( !direct ) {
            event.x = static_cast<int16_t>( left + pitch / 2 );
            pocketos::dispatch_shell_event( os, event );
            ok &= check( render() && a.fb == page_frames.back(), "previous arrow wraps to final page" );
            event.x = static_cast<int16_t>( left + pitch + pitch / 2 );
            ok &= check( pocketos::dispatch_shell_event( os, event ) == pocketos::SilkDispatchResult::Ignored,
                "counter is not a page control" );
            event.x = static_cast<int16_t>( left + 2 * pitch + pitch / 2 );
            pocketos::dispatch_shell_event( os, event );
            ok &= check( render() && first == a.fb, "next arrow wraps to first page" );
        }

        // The RAITH desktop arrows use these hardware counters. Compare every
        // resulting frame to the independently selected footer page.
        for ( int page = 1; page < pages; ++page ) {
            ++s->hw.button_right_count;
            pocketos::update_shell( os );
            ok &= check( s->current_app == 0 && render() && a.fb == page_frames[page],
                "right button selects next launcher page" );
        }

        ++s->hw.button_right_count;
        pocketos::update_shell( os );
        ok &= check( s->current_app == 0 && render() && a.fb == first, "right button wraps launcher" );

        for ( int page = pages - 1; page >= 0; --page ) {
            ++s->hw.button_left_count;
            pocketos::update_shell( os );
            ok &= check( s->current_app == 0 && render() && a.fb == page_frames[page],
                "left button selects previous launcher page" );
        }

        event.type = PocketOSEventType::SwipeLeft;
        pocketos::dispatch_shell_event( os, event );
        ok &= check( s->current_app == 0 && render() && first != a.fb, "next launcher page through Silk" );

        for ( int page = 2; page < pages; ++page ) {
            pocketos::dispatch_shell_event( os, event );
            ok &= check( s->current_app == 0, "advance launcher page without launching an app" );
        }

        ok &= check( render(), "last launcher page" );

        const int occupied = launchable - ( pages - 1 ) * slots;

        if ( occupied < slots ) {
            event.type = PocketOSEventType::Tap;

            const int column = occupied % columns, row = occupied / columns;
            event.x = static_cast<int16_t>( grid_left + column * ( t.tile + t.gap ) + t.tile / 2 );
            event.y = static_cast<int16_t>( top + row * cell + t.tile / 2 );
            ok &= check( pocketos::dispatch_shell_event( os, event ) == pocketos::SilkDispatchResult::Ignored,
                "empty last-page slot does not launch" );
        }

        event.type = PocketOSEventType::SwipeLeft;
        pocketos::dispatch_shell_event( os, event );
        ok &= check( s->current_app == 0 && render() && first == a.fb, "page wrap restores first page" );
        event.type = PocketOSEventType::SwipeRight;
        pocketos::dispatch_shell_event( os, event );
        ok &= check( s->current_app == 0 && render() && first != a.fb, "reverse page wrap" );
    }

    app.init( c );
    s->theme_dark = true;
    ok &= check( render() && first != a.fb, "dark launcher differs from light" );

    const auto dark = a.fb;
    ok &= check( write_image( a, directory, ( prefix + "_dark" ).c_str() ), "dark launcher screenshot" );
    ok &= check( render() && dark == a.fb, "identical dark launcher redraw" );
    s->theme_dark = saved_dark;
    s->current_app = saved_app;
    app.init( c );
    return ok;
}

bool native_probe( Harness& a, PocketOS& os ) {
    auto& g = os.state_->graphics;
    g.begin_frame();
    g.clear( 0 );

    constexpr uint16_t colors[] = { 0xffff, 0, 0xf800, 0x07e0, 0x001f, 0xffff, 0, 0xffff };

    for ( int x = 0; x < 8; ++x )
        g.pixel( x, 0, colors[x] );

    if ( !pocketos::driver_video_present( os ) ) return false;

    const auto* n = a.native.data();

    switch ( a.profile.format ) {
    case PocketOSPixelFormat::Mono1:
        return n[0] == 0x95;
    case PocketOSPixelFormat::Gray2:
        return n[0] == 0xc6 && n[1] == 0x33;
    case PocketOSPixelFormat::RGB565:
        for ( int x = 0; x < 8; ++x )
            if ( n[2 * x] != uint8_t( colors[x] ) || n[2 * x + 1] != uint8_t( colors[x] >> 8 ) ) return false;
        return true;
    case PocketOSPixelFormat::RGB888: {
        const uint8_t expected[] = {
            255, 255, 255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 255, 255, 255 };
        return std::memcmp( n, expected, sizeof( expected ) ) == 0;
    }
    default:
        return false;
    }
}

bool run( Profile p, const std::string& directory ) {
    Harness a( p );
    PocketOSPlatform platform{};

    platform.user = &a;
    platform.video_width = p.w;
    platform.video_height = p.h;
    platform.video_format = p.format;
    platform.button_count = p.buttons;
    platform.init = init;
    platform.millis = []( void* u ) { return h( u ).ms; };
    platform.micros = []( void* u ) {
        auto& a = h( u );
        return a.ms * 1000u + a.tick++;
    };
    platform.video_framebuffer = []( void* u, size_t* cap ) {
        auto& a = h( u );
        *cap = a.fb.size();
        return a.fb.data();
    };
    platform.video_blit_rgb565 = blit;

    PocketOS os( platform );
    if ( !check( os.init(), "init" ) ) return false;

    for ( int i = 0; i < 250 && os.state_->boot_active; ++i ) {
        a.ms += 20;
        os.loop();
    }

    bool ok = check( !os.state_->boot_active, "boot finishes" );

    for ( int i = 0; i < 12; ++i ) {
        a.ms += 20;
        os.loop();
    }

    auto* s = os.state_;
    ok &= check( s->driver_count == 7 && s->service_count == 10 && s->app_count == 32 + POCKET_OS_APP_FENIX,
        "full desktop catalogue" );
    ok &= check( s->driver_registry.get_int( "/VIDEO/format" ) == int( p.format ), "native format" );
    ok &= check( s->service_registry.get_int( "/INPUT/button_count" ) == p.buttons, "button count" );
    ok &= check( s->hw.buttons_ready && s->hw.video_ready, "video and buttons" );

    if ( p.full )
        ok &= check( s->hw.touch_ready && s->hw.imu_ready && s->hw.rtc_ready && s->hw.power_ready &&
                s->hw.storage_ready && s->hw.audio_ready && s->hw.network_ready && s->hw.serial_ready,
            "full capabilities" );

    if ( p.full ) ok &= launcher_probe( a, os, directory );
    ok &= check( native_probe( a, os ), "exact native bytes for RGB primaries" );

    std::string script;
    ok &= check( load( "acceptance_video.pos", script ), "load script" );
    ok &= check( pocket_os_console_execute_script( os, script.c_str() ), "execute script" );
    s->graphics.begin_frame();
    pocketos::render_console_overlay( os );
    ok &= check( pocketos::driver_video_present( os ), "present script" );
    ok &= check( a.fb[0] == 0xffff, "white script pixel" );
    ok &= check( a.bounds_ok && a.blits > 0, "all blit regions in bounds" );
    ok &= check( write_image( a, directory, p.name ), "write native screenshot" );

    if ( p.w == 800 ) {
        ok &= icon_probe( os );
        script.clear();
        ok &= check( load( "validation.pos", script ), "load validation" );
        ok &= check( pocket_os_console_execute_script( os, script.c_str() ), "execute validation" );
        s->graphics.begin_frame();
        pocketos::render_console_overlay( os );
        ok &= check( pocketos::driver_video_present( os ), "present validation" );
        ok &= check( a.bounds_ok && write_image( a, directory, "validation" ), "validation screenshot" );
    }

    std::printf( "%s %s (%zu native bytes)\n", p.name, ok ? "PASS" : "FAIL", a.native.size() );
    return ok;
}
}


int main( int argc, char** argv ) {
    if ( argc != 2 ) return 2;

    bool ok = true;

    for ( auto p : profiles )
        ok &= run( p, argv[1] );

    return ok ? 0 : 1;
}
