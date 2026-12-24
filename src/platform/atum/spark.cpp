//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - spark
//

// Includes
#include "pocketos/pocket_os.h"
#include "target/posix/bootloader.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
constexpr int WIDTH = 800;
constexpr int HEIGHT = 480;
constexpr uint32_t CAPTURE_MS = 2050;
constexpr int32_t MAGIC = 0x1337;
std::array<uint16_t, WIDTH * HEIGHT> pixels{};
uint32_t now_ms = 0;
unsigned blits = 0;

bool init( void*, PocketOSPlatformState* state ) {
    if ( !state ) return false;
    state->video_ready = true;
    return true;
}

void update( void*, PocketOSPlatformState* ) {
    now_ms += 20;
}

uint32_t millis( void* ) {
    return now_ms;
}

uint32_t micros( void* ) {
    return now_ms * 1000u;
}

void delay_ms( void*, uint32_t ms ) {
    now_ms += ms;
}

uint16_t* framebuffer( void*, size_t* capacity ) {
    if ( capacity ) *capacity = pixels.size();
    return pixels.data();
}

void blit( void*, int, int, int, int, const uint16_t*, int ) {
    ++blits;
}

struct Context {
    int32_t ( *entry )( void* );
    unsigned calls = 0;
};

// The ATUM v2 native bootstrap tail-calls this host-owned entrypoint.
// This SPARK intentionally does not relocate the complete C++ OS image.
int32_t run( void* opaque ) {
    auto& context = *static_cast<Context*>( opaque );
    ++context.calls;

    PocketOSPlatform platform;
    platform.video_width = WIDTH;
    platform.video_height = HEIGHT;
    platform.video_format = PocketOSPixelFormat::RGB565;
    platform.init = init;
    platform.update = update;
    platform.millis = millis;
    platform.micros = micros;
    platform.delay_ms = delay_ms;
    platform.video_framebuffer = framebuffer;
    platform.video_blit_rgb565 = blit;

    PocketOS os( platform );
    if ( !os.init() ) return -1;

    for ( unsigned i = 0; i < 200 && now_ms < CAPTURE_MS; ++i ) {
        os.loop();
        delay_ms( nullptr, 1 );
    }

    if ( !blits || now_ms < CAPTURE_MS ) return -2;
    std::printf( "PocketOS Core: %u blits, %zu RGB565 bytes\n", blits, pixels.size() * 2 );
    return MAGIC;
}

bool save_frame() {
    std::ofstream raw( "frame.rgb565", std::ios::binary );
    std::ofstream ppm( "screenshot.ppm", std::ios::binary );

    ppm << "P6\n" << WIDTH << ' ' << HEIGHT << "\n255\n";

    for ( uint16_t p : pixels ) {
        const unsigned char bytes[] = {
            static_cast<unsigned char>( p ), static_cast<unsigned char>( p >> 8 ) };
        raw.write( reinterpret_cast<const char*>( bytes ), sizeof bytes );

        const unsigned r = ( p >> 11 ) & 31u, g = ( p >> 5 ) & 63u, b = p & 31u;
        const unsigned char rgb[] = { static_cast<unsigned char>( ( r << 3 ) | ( r >> 2 ) ),
            static_cast<unsigned char>( ( g << 2 ) | ( g >> 4 ) ),
            static_cast<unsigned char>( ( b << 3 ) | ( b >> 2 ) ) };

        ppm.write( reinterpret_cast<const char*>( rgb ), sizeof rgb );
    }

    raw.close();
    ppm.close();
    return raw.good() && ppm.good();
}
}


int main( int argc, char** argv ) {
    if ( argc == 2 &&
        ( std::strcmp( argv[1], "--boot-only" ) == 0 || std::strcmp( argv[1], "--reject-only" ) == 0 ) ) {
        Context context{ run };
        PosixBootloader atum( "storage.bin", &context );

        if ( !atum.capacity() ) return 9;

        int32_t result = -1;
        const bool booted = atum.boot( 0, &result );

        if ( std::strcmp( argv[1], "--reject-only" ) == 0 ) {
            if ( booted || result != -1 || context.calls ) return 10;
            std::puts( "ATUM rejected image before PocketOS entry" );
            return 0;
        }

        if ( !booted || result != MAGIC || context.calls != 1 ) return 11;
        if ( !save_frame() ) return 12;
        std::puts( "ATUM -> PocketOS cold boot PASS | 0x1337" );
        return 0;
    }

    if ( argc != 1 ) return 13;

    std::ifstream input( "kernel.img", std::ios::binary );
    const std::vector<uint8_t> image( ( std::istreambuf_iterator<char>( input ) ), {} );

    if ( image.size() != 22 ) return 1;

    Context context{ run };

    {
        PosixBootloader atum( "storage.bin", &context );
        if ( atum.capacity() < image.size() ) return 2;

        for ( size_t i = 0; i < image.size(); ++i )
            if ( !atum.write( static_cast<uint32_t>( i ), image[i] ) ) return 3;
    }

    // Reopen persistent storage, then prove CRC rejection before real boot.
    PosixBootloader atum( "storage.bin", &context );

    for ( size_t i = 0; i < image.size(); ++i ) {
        uint8_t byte = 0;
        if ( !atum.read( static_cast<uint32_t>( i ), &byte ) || byte != image[i] ) return 4;
    }

    int32_t result = -1;

    if ( !atum.write( 20, image[20] ^ 1u ) || atum.boot( 0, &result ) || result != -1 || context.calls )
        return 5;
    if ( !atum.write( 20, image[20] ) ) return 6;
    if ( !atum.boot( 0, &result ) || result != MAGIC || context.calls != 1 ) return 7;
    if ( !save_frame() ) return 8;
    std::puts( "ATUM -> PocketOS SPARK PASS | 0x1337 | 800x480 RGB565" );
    return 0;
}
