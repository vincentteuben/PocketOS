//
//   #### ####  #####  #### #####  ###   #### #     #####
//  #     #   # #     #       #   #   # #     #     #
//   ###  ####  ####  #       #   ##### #     #     ####
//      # #     #     #       #   #   # #     #     #
//  ####  #     #####  ####   #   #   #  #### ##### #####
//
//  PocketOS - spectacle
//

// Includes
#include "apps/app_support.h"
#include "apps/spectacle/runtime.h"

// The real Demo renderer; no board-specific API or second application runtime.
#if POCKET_OS_APP_SPECTACLE
#include <new>
#ifdef SPECTACLE_TAB5
#include <cstdlib>
#include <esp_heap_caps.h>
#endif
#include <demo/src/spectacle.h>
#include <demo/web/show.h>

namespace {
using namespace pocketos_app;

static Spectacle* spectacle_show = nullptr;
static uint32_t spectacle_last = 0, spectacle_elapsed = 0;
static int spectacle_chapter = -1;
static bool spectacle_failed = false;
#ifndef SPECTACLE_CARDPUTER
static uint16_t* spectacle_pixels = nullptr;
#endif
static void spectacle_exit( PocketOSAppContext& ) {
    delete spectacle_show;
    spectacle_show = nullptr;
#ifndef SPECTACLE_CARDPUTER
#ifdef SPECTACLE_TAB5
    std::free( spectacle_pixels );
    Show::release();
#else
    delete[] spectacle_pixels;
#endif
    spectacle_pixels = nullptr;
#endif
}

static void spectacle_init( PocketOSAppContext& c ) {
    spectacle_exit( c );
    spectacle_last = c.millis();
    spectacle_elapsed = 0;
    spectacle_chapter = -1;
    spectacle_show = new ( std::nothrow ) Spectacle( Show::texture_w, Show::texture_h );
    spectacle_failed = !spectacle_show || !spectacle_show->valid();
#ifndef SPECTACLE_CARDPUTER
#ifndef SPECTACLE_TAB5
    spectacle_pixels = new ( std::nothrow ) uint16_t[Show::W * Show::H];
    spectacle_failed = spectacle_failed || !spectacle_pixels;
#endif
#endif
    if ( !spectacle_failed ) {
#ifdef SPECTACLE_TAB5
        spectacle_show->enable_position_cache( true );
        spectacle_show->enable_fast565( true );
#else
        spectacle_show->enable_position_cache( false );
        spectacle_show->enable_fast565( false );
#endif
        c.console_write( "SPECTACLE | app init | 10 chapters" );
    }
}

struct SpectacleFrame {
    double seconds;
    int width, height;
};

static bool spectacle_render( void* user, uint16_t* output ) {
    const auto& frame = *static_cast<SpectacleFrame*>( user );
#ifdef SPECTACLE_CARDPUTER
    if ( !Show::frame( *spectacle_show, frame.seconds, output ) ) return false;
    if ( frame.width == Show::W && frame.height == Show::H ) return true;
    // The Cardputer has exactly one full framebuffer. In portrait, compact
    // the landscape show into the beginning of that same buffer (each source
    // index is >= its destination), then move the result into the centre.
    if ( frame.width != Show::H || frame.height != Show::W ) return false;
    const int w = frame.width, h = w * Show::H / Show::W;
    const int top = ( frame.height - h ) / 2;
    for ( int y = 0; y < h; ++y )
        for ( int x = 0; x < w; ++x )
            output[y * w + x] = output[( y * Show::H / h ) * Show::W + x * Show::W / w];
    memmove( output + top * w, output, size_t( w ) * h * sizeof( uint16_t ) );
    memset( output, 0, size_t( top ) * w * sizeof( uint16_t ) );
    memset( output + ( top + h ) * w, 0, size_t( frame.height - top - h ) * w * sizeof( uint16_t ) );
    return true;
#else
#ifdef SPECTACLE_TAB5
    // Render the show at 640x360; the display and all other apps stay 720p.
    if ( frame.width == Show::W && frame.height == Show::H )
        return Show::frame( *spectacle_show, frame.seconds, output );
    if ( !spectacle_pixels )
        spectacle_pixels = static_cast<uint16_t*>( heap_caps_aligned_alloc(
            16, size_t( Show::W ) * Show::H * sizeof( uint16_t ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    if ( !spectacle_pixels ) return false;
#endif
    if ( !Show::frame( *spectacle_show, frame.seconds, spectacle_pixels ) ) return false;
#ifdef SPECTACLE_TAB5
    if ( frame.width == 2 * Show::W && frame.height == 2 * Show::H ) {
        // Integer 2x: one sequential source read and contiguous output writes.
        // Copy the completed row once rather than resampling the second row.
        for ( int y = 0; y < Show::H; ++y ) {
            const auto* src = spectacle_pixels + y * Show::W;
            auto* dst = output + 2 * y * frame.width;

            for ( int x = 0; x < Show::W; ++x )
                dst[2 * x] = dst[2 * x + 1] = src[x];

            memcpy( dst + frame.width, dst, size_t( frame.width ) * sizeof( uint16_t ) );
        }
        return true;
    }
#endif
    // Keep the original 16:9 show, letterboxed in the guest framebuffer.
    int w = frame.width, h = w * Show::H / Show::W;
    if ( h > frame.height ) {
        h = frame.height;
        w = h * Show::W / Show::H;
    }
    if ( w <= 0 || h <= 0 ) return false;
    const int left = ( frame.width - w ) / 2, top = ( frame.height - h ) / 2;
    for ( int y = 0; y < h; ++y )
        for ( int x = 0; x < w; ++x )
            output[( top + y ) * frame.width + left + x] =
                spectacle_pixels[( y * Show::H / h ) * Show::W + x * Show::W / w];
    return true;
#endif
}

static void spectacle_update( PocketOSAppContext& c ) {
    const uint32_t now = c.millis();

    if ( c.animations_enabled() )
        spectacle_elapsed = ( spectacle_elapsed + now - spectacle_last ) % ( Show::duration * 1000u );

    spectacle_last = now;

    const uint32_t elapsed = spectacle_elapsed;
    SpectacleFrame frame{ elapsed / 1000.0, c.width(), c.height() };
    const bool rendered =
        !spectacle_failed && c.draw_rgb565_frame( c.width(), c.height(), spectacle_render, &frame );

    if ( rendered ) {
        const int chapter = elapsed / ( Show::chapter_seconds * 1000u );

        if ( chapter != spectacle_chapter ) {
            spectacle_chapter = chapter;

            char line[48];
            snprintf( line, sizeof line, "SPECTACLE | chapter %d/%d", chapter + 1, Show::chapters );
            c.console_write( line );
        }

        return;
    }

    spectacle_failed = true;
    c.clear( 0 );
    c.center_text( "SPECTACLE FAIL", 40, PocketOSTextSize::Small, 0xF800 );
    c.center_text( "BACKSPACE: HOME", 75, PocketOSTextSize::Small, 0xFFFF );
}

} // namespace


PocketOSApp pocket_os_spectacle_app() {
    return pocketos_app::make_descriptor( "SPECTACLE", "Ten-chapter RAITH demoscene",
        pocket_os_app_icon( "SPECTACLE" ), spectacle_init, spectacle_update, spectacle_exit, nullptr, nullptr,
        0, nullptr, 0, 0xFFE0, true, true );
}
#endif
