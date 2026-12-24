//
//   ###   ####  #### ##### ####  #####
//  #   # #     #     #     #   #   #
//  ##### #     #     ####  ####    #
//  #   # #     #     #     #       #
//  #   #  ####  #### ##### #       #
//
//  PocketOS - acceptance - serial acceptance
//

// RC1 headless acceptance, migrated from REPL to CONSOLE.
// Includes
#include "pocketos/internal.h"
#include <cstdio>
#include <cstring>
#include <string>
namespace {
struct Harness {
    uint32_t ms = 0;
    unsigned lines = 0;
    std::string output;
};

Harness& h( void* u ) {
    return *static_cast<Harness*>( u );
}

bool check( bool ok, const char* msg ) {
    if ( !ok ) std::fprintf( stderr, "FAIL: %s\n", msg );
    return ok;
}
}


int main() {
    Harness a;
    PocketOSPlatform p{};

    p.user = &a;
    p.video_width = p.video_height = p.button_count = 0;
    p.video_format = PocketOSPixelFormat::None;
    p.init = []( void*, PocketOSPlatformState* s ) {
        s->serial_ready = true;
        return true;
    };
    p.millis = []( void* u ) { return h( u ).ms; };
    p.micros = []( void* u ) { return h( u ).ms * 1000u; };
    p.serial_write = []( void* u, const char* ) { ++h( u ).lines; };
    p.console_write = []( void* u, const char* s ) {
        h( u ).output += s;
        h( u ).output += '\n';
    };

    PocketOS os( p );
    if ( !check( os.init(), "headless init" ) ) return 1;

    bool ok = check( !os.state_->graphics.ready(), "no framebuffer" );
    ok &= check( os.state_->driver_count == 1 && os.state_->service_count == 1 && os.state_->app_count == 0,
        "SERIAL + LOG only" );

    for ( size_t i = 0; i < pocket_os_console_command_count(); ++i ) {
        auto* c = pocket_os_console_command( i );
        ok &= check( c && c->name && std::strncmp( c->name, "gfx", 3 ) != 0, "no graphics commands" );
    }

    FILE* f = std::fopen( "scripts/serial_smoke.pos", "rb" );
    if ( !check( f != nullptr, "open script" ) ) return 1;

    std::string script;
    char b[512];
    size_t n;

    while ( ( n = std::fread( b, 1, sizeof( b ), f ) ) != 0 )
        script.append( b, n );

    ok &= check( std::feof( f ) && !std::ferror( f ), "read script" );
    std::fclose( f );
    ok &= check( pocket_os_console_execute_script( os, script.c_str() ), "run script" );

    for ( int i = 0; i < 40; ++i ) {
        a.ms += 10;
        os.loop();
    }

    ok &= check( os.target_fps() == 25 && !os.animations_enabled(), "core settings" );
    ok &= check( a.output.find( std::string( "PocketOS " ) + POCKETOS_VERSION_STRING ) != std::string::npos,
        "version" );
    ok &= check( a.output.find( "drivers 1, services 1, apps 0" ) != std::string::npos, "telemetry" );
    ok &= check( a.lines > 0, "serial logging" );
    std::printf( "serial_only %s (%u serial lines)\n", ok ? "PASS" : "FAIL", a.lines );
    return ok ? 0 : 1;
}
