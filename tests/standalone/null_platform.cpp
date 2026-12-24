//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - standalone - null platform
//

// RC1 minimal NULL adapter, isolated from the RAITH NULL target.
// Includes
#include "pocketos/platform.h"
namespace {
uint16_t framebuffer[368u * 448u] = {};
uint32_t now_ms = 0;

bool init( void*, PocketOSPlatformState* s ) {
    if ( !s ) return false;
    s->video_ready = true;
    s->serial_ready = true;
    return true;
}

void update( void*, PocketOSPlatformState* ) {
    ++now_ms;
}

uint32_t ms( void* ) {
    return now_ms;
}

uint32_t us( void* ) {
    return now_ms * 1000u;
}

void delay( void*, uint32_t n ) {
    now_ms += n;
}

uint16_t* fb( void*, size_t* cap ) {
    if ( cap ) *cap = 368u * 448u;
    return framebuffer;
}

void blit( void*, int, int, int, int, const uint16_t*, int ) {
}

void serial( void*, const char* ) {
}
}


PocketOSPlatform pocket_os_platform_null() {
    PocketOSPlatform p{};
    p.video_width = 368;
    p.video_height = 448;
    p.init = init;
    p.update = update;
    p.millis = ms;
    p.micros = us;
    p.delay_ms = delay;
    p.video_framebuffer = fb;
    p.video_blit_rgb565 = blit;
    p.serial_write = serial;
    return p;
}

PocketOSPlatform pocket_os_platform_default() {
    return pocket_os_platform_null();
}
