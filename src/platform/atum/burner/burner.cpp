//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - burner
//

// Includes
#include "pocketos/internal.h"
#include "target/posix/bootloader.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace {
constexpr int32_t MAGIC = 0x1337;
constexpr char STORAGE[] = "burner-storage.bin";
// Exact trusted BOOT v4 bootstrap from SPARK; validate header as well as payload.
constexpr std::array<uint8_t, 22> IMAGE = { 0x42, 0x4f, 0x4f, 0x54, 0x04, 0x00, 0x01, 0x00, 0x02, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x4e, 0xc9, 0x25, 0x57, 0xff, 0x27 };

struct Context {
    int32_t ( *entry )( void* );
    bool smoke;
    unsigned calls = 0;
};

bool active( PocketOS& os, const char* app ) {
    auto* s = pocketos::S( &os );
    return !s->boot_active && s->apps && s->current_app >= 0 &&
        static_cast<size_t>( s->current_app ) < s->app_count &&
        std::strcmp( s->apps[s->current_app].id, app ) == 0 && s->silk.view().app_transition >= 0.999f;
}

bool capture( PocketOS& os, const char* path ) {
    auto& g = pocketos::S( &os )->graphics;
    if ( !g.ready() || g.width() != 800 || g.height() != 480 ) return false;

    std::ofstream out( path, std::ios::binary );
    out << "P6\n800 480\n255\n";

    for ( size_t i = 0; i < 800u * 480u; ++i ) {
        const uint16_t p = g.pixels()[i];
        const unsigned r = ( p >> 11 ) & 31u, b = p & 31u, green = ( p >> 5 ) & 63u;
        const unsigned char rgb[] = { static_cast<unsigned char>( ( r << 3 ) | ( r >> 2 ) ),
            static_cast<unsigned char>( ( green << 2 ) | ( green >> 4 ) ),
            static_cast<unsigned char>( ( b << 3 ) | ( b >> 2 ) ) };

        out.write( reinterpret_cast<const char*>( rgb ), sizeof rgb );
    }

    out.close();
    return out.good();
}

int32_t run( void* opaque ) {
    auto& context = *static_cast<Context*>( opaque );
    ++context.calls;

    auto p = pocket_os_platform_default();
    p.network_scan = nullptr;
    p.network_http = nullptr;

    if ( p.video_width != 800 || p.video_height != 480 || p.video_format != PocketOSPixelFormat::RGB565 )
        return -1;

    int32_t result = -2;

    {
        PocketOS os( p );
        if ( os.init() ) {
            size_t capacity = 0;
            if ( p.video_framebuffer( p.user, &capacity ) && capacity == 800u * 480u ) {
                unsigned phase = 0;
                const uint32_t start = p.millis( p.user );

                while ( !p.should_quit( p.user ) ) {
                    os.loop();

                    if ( context.smoke ) {
                        if ( p.millis( p.user ) - start > 10000u ) break;
                        if ( phase == 0 && active( os, "LAUNCHER" ) ) {
                            if ( !capture( os, "launcher.ppm" ) ||
                                !pocket_os_console_execute( os, "app launch HELLO" ) )
                                break;
                            ++phase;
                        } else if ( phase == 1 && active( os, "HELLO" ) ) {
                            if ( !capture( os, "hello.ppm" ) ||
                                !pocket_os_console_execute( os, "app launch LAUNCHER" ) )
                                break;
                            ++phase;
                        } else if ( phase == 2 && active( os, "LAUNCHER" ) ) {
                            if ( !capture( os, "returned.ppm" ) ) break;
                            std::printf(
                                "Silk -> LAUNCHER -> HELLO -> LAUNCHER | %zu apps | 800x480 RGB565\n",
                                pocketos::S( &os )->app_count );
                            result = MAGIC;
                            break;
                        }
                    }

                    p.delay_ms( p.user, 1 );
                }

                if ( !context.smoke ) result = MAGIC;
            }
        }
    }

    if ( p.shutdown ) p.shutdown( p.user );
    return result;
}

bool installed( Bootloader& loader ) {
    for ( size_t i = 0; i < IMAGE.size(); ++i ) {
        uint8_t byte = 0;
        if ( !loader.read( static_cast<uint32_t>( i ), &byte ) || byte != IMAGE[i] ) return false;
    }
    return true;
}
}


int main( int argc, char** argv ) {
    const bool install = argc == 2 && std::strcmp( argv[1], "--install" ) == 0;
    const bool smoke = argc == 2 && std::strcmp( argv[1], "--smoke" ) == 0;

    if ( argc != 1 && !install && !smoke ) return 1;

    if ( !install && !std::filesystem::is_regular_file( STORAGE ) ) {
        std::fputs( "ATUM BURNER: storage absent; run --install first\n", stderr );
        return 2;
    }

    Context context{ run, smoke };
    PosixBootloader atum( STORAGE, &context );

    if ( !atum.capacity() ) return 3;

    if ( install ) {
        for ( size_t i = 0; i < IMAGE.size(); ++i )
            if ( !atum.write( static_cast<uint32_t>( i ), IMAGE[i] ) ) return 4;
        return installed( atum ) ? 0 : 5;
    }

    // Refuse even a CRC-valid payload if its header differs from the trusted image.
    if ( !installed( atum ) ) {
        std::fputs( "ATUM BURNER: trusted image mismatch; explicit reinstall required\n", stderr );
        return 6;
    }

    int32_t result = -1;
    if ( !atum.boot( 0, &result ) || result != MAGIC || context.calls != 1 ) return 7;
    std::puts( "ATUM -> PocketOS BURNER PASS | 0x1337" );
    return 0;
}
