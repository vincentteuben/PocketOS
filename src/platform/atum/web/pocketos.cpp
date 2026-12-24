//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - web - pocketos
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/console.h"
namespace {
constexpr int W = 800, H = 480;
uint16_t pixels[W * H];
uint32_t time_ms = 0, blits = 0;
alignas( PocketOS ) unsigned char storage[sizeof( PocketOS )];
PocketOS* os = nullptr;

bool init( void*, PocketOSPlatformState* state ) {
    state->video_ready = true;
    return true;
}

uint32_t millis( void* ) {
    return time_ms;
}

uint32_t micros( void* ) {
    return time_ms * 1000u;
}

uint16_t* fb( void*, size_t* n ) {
    if ( n ) *n = W * H;
    return pixels;
}

void blit( void*, int, int, int, int, const uint16_t*, int ) {
    ++blits;
}
}


extern "C" int32_t kernel() {
    if ( os ) return -1;

    PocketOSPlatform p;
    p.video_width = W;
    p.video_height = H;
    p.video_format = PocketOSPixelFormat::RGB565;
    p.init = init;
    p.millis = millis;
    p.micros = micros;
    p.video_framebuffer = fb;
    p.video_blit_rgb565 = blit;
    os = new ( storage ) PocketOS( p );
    return os->init() ? 0x1337 : -2;
}

extern "C" int32_t pocket_frame( uint32_t ms ) {
    if ( !os || ms < time_ms ) return -1;
    time_ms = ms;
    os->loop();

    auto* s = pocketos::S( os );

    if ( !s->boot_active && s->app_count && s->current_app >= 0 &&
        pocketos::str_eq( s->apps[s->current_app].id, "LAUNCHER" ) ) {
        if ( !pocket_os_console_execute( *os, "app launch FOUNTAIN" ) ) return -2;
    }

    return 0;
}

extern "C" uint16_t* pocket_pixels() {
    return pixels;
}

extern "C" uint32_t pocket_blits() {
    return blits;
}

extern "C" int32_t pocket_active() {
    if ( !os ) return 0;
    auto* s = pocketos::S( os );
    return !s->boot_active && s->app_count && pocketos::str_eq( s->apps[s->current_app].id, "FOUNTAIN" );
}
