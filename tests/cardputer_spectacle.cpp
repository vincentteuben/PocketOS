//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - cardputer spectacle
//

// Host integration: real PocketOS lifecycle, same target settings and Show.
// Includes
#include "pocketos/internal.h"
#include "raith_pixels.h"
#include "platform/cardputer_adv/media.h"
#include "apps/launcher/layout.h"
#include "apps/launcher/catalogue.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <set>
#include <cassert>
namespace {
constexpr unsigned W = 240, H = 135, N = W * H;
std::array<uint16_t, N> fb{};
uint32_t now = 0, left = 0, right = 0, presents = 0, clips = 0;
int rotation = 90;
float ax = 0, ay = 0;

bool init( void*, PocketOSPlatformState* s ) {
    s->video_ready = s->buttons_ready = s->serial_ready = s->audio_ready = s->imu_ready = true;
    return true;
}

void update( void*, PocketOSPlatformState* s ) {
    init( nullptr, s );
    s->button_left_count = left;
    s->button_right_count = right;
    s->accel_x = ax;
    s->accel_y = ay;
}

uint32_t ms( void* ) {
    return now;
}

uint32_t us( void* ) {
    return now * 1000;
}

uint16_t* pixels( void*, size_t* n ) {
    *n = N;
    return fb.data();
}

void blit( void*, int x, int y, int w, int h, const uint16_t* p, int stride ) {
    assert( x >= 0 && y >= 0 && x + w <= cardputer_adv::width( rotation ) &&
        y + h <= cardputer_adv::height( rotation ) && stride == cardputer_adv::width( rotation ) &&
        p == fb.data() + y * stride + x );
    ++presents;
}

bool active( PocketOS& os, const char* id ) {
    auto* s = pocketos::S( &os );
    return !s->boot_active && !std::strcmp( s->apps[s->current_app].id, id );
}

void step( PocketOS& os, unsigned n ) {
    while ( n-- ) {
        now += 100;
        os.loop();
    }
}

void settle( PocketOS& os ) {
    for ( unsigned i = 0; i < 20 && pocketos::S( &os )->silk.transition_active(); ++i )
        step( os, 1 );
    assert( !pocketos::S( &os )->silk.transition_active() );
}

uint64_t hash() {
    uint64_t h = 1469598103934665603ull;

    for ( auto p : fb )
        h = ( h ^ p ) * 1099511628211ull;

    return h;
}
}


int main() {
    // Independently authored RGB565 wire bytes, both disjoint and in-place.
    std::array<uint16_t, 5> words{ 0x1234, 0xabcd, 0, 0xffff, 0x07e0 }, alias = words;
    constexpr std::array<uint8_t, 10> expected_wire{
        0x12, 0x34, 0xab, 0xcd, 0x00, 0x00, 0xff, 0xff, 0x07, 0xe0 };
    std::array<uint8_t, 10> wire{};

    RaithPixels::write_span( wire.data(), words.data(), words.size() );
    RaithPixels::write_span( reinterpret_cast<uint8_t*>( alias.data() ), alias.data(), alias.size() );

    auto* bytes = reinterpret_cast<uint8_t*>( alias.data() );
    assert( wire == expected_wire );
    assert( !std::memcmp( bytes, expected_wire.data(), expected_wire.size() ) );

    for ( unsigned i = 0; i < alias.size(); ++i ) {
        uint16_t v = uint16_t( bytes[2 * i] ) << 8 | bytes[2 * i + 1];
        alias[i] = v;
    }

    assert( alias == words );

    PocketOSPlatform p{};
    p.video_width = W;
    p.video_height = H;
    p.init = init;
    p.update = update;
    p.millis = ms;
    p.micros = us;
    p.video_framebuffer = pixels;
    p.video_blit_rgb565 = blit;
    p.video_orientation = []( void*, int degrees ) { rotation = degrees; };
    p.audio_play_pcm_s16 = []( void*, const int16_t* samples, size_t count, uint32_t rate,
                               uint8_t channels ) {
        assert( samples && count && rate == 16000 && channels == 1 );
        ++clips;
        return true;
    };

    PocketOS os( p );
    assert( os.init() );
    step( os, 90 );
    assert( active( os, "LAUNCHER" ) );
    assert( clips == 1 );

    const char* expected[] = { "LAUNCHER", "SPECTACLE", "CORE", "VIDEO", "INPUT", "FOUNTAIN", "HELLO", "RAM",
        "FULLSCREEN", "FENIX", "SYSTEM" };
    auto* state = pocketos::S( &os );

    assert( state->app_count == sizeof( expected ) / sizeof( expected[0] ) );

    for ( size_t i = 0; i < state->app_count; ++i )
        assert( !std::strcmp( state->apps[i].id, expected[i] ) );

    PocketOSAppContext resource_context( &os, "FOUNTAIN" );

    for ( uint32_t i = 0; i < static_cast<uint32_t>( PocketOSIcon::Count ); ++i ) {
        const auto id = pocket_os_icon_resource_id( i );
        const auto* asset = resource_context.retrieve_resource( id );

        assert( asset && asset->type == Resource::Type::Image );
        assert( asset->data == &pocket_os_icon( static_cast<PocketOSIcon>( i ) ) );
        assert( resource_context.retrieve_resource( id ) == asset );
    }

    const pocketos_launcher::VisibleCatalogue catalogue(
        int( state->app_count ), [&]( int i ) { return state->apps[i].id; } );
    const char* visible[] = { "LAUNCHER", "SPECTACLE", "SYSTEM", "FOUNTAIN", "HELLO", "FULLSCREEN", "FENIX" };

    assert( catalogue.count == int( sizeof visible / sizeof visible[0] ) );

    for ( int i = 0; i < catalogue.count; ++i )
        assert( !std::strcmp( state->apps[catalogue.at( i )].id, visible[i] ) );

    // Rotate while maintaining the same four slots and the selected app.
    const pocketos_launcher::Layout landscape( W, H, catalogue.count );
    assert( landscape.page_size == 4 && landscape.columns == 4 && landscape.rows == 1 );
    ay = 1;
    step( os, 4 );
    assert( rotation == 0 );
    assert( state->graphics.width() == H && state->graphics.height() == W );

    const pocketos_launcher::Layout portrait( H, W, catalogue.count );
    assert( portrait.page_size == 4 && portrait.columns == 2 && portrait.rows == 2 );

    PocketOSEvent activate{};
    activate.type = PocketOSEventType::KeyActivate;
    pocketos::dispatch_shell_event( os, activate );
    settle( os );
    assert( active( os, "SPECTACLE" ) );
    assert( clips >= 2 );
    step( os, 1 );

    // Portrait Spectacle is letterboxed in the same framebuffer.
    for ( unsigned i = 0; i < 20 * H; i++ )
        assert( fb[i] == 0 );

    ax = 1;
    ay = 0;
    step( os, 4 );
    assert( rotation == 90 );
    assert( state->graphics.width() == W && state->graphics.height() == H );

    std::set<uint64_t> hashes;

    for ( unsigned chapter = 0; chapter < 10; ++chapter ) {
        if ( chapter ) now += 12000;

        const auto before = presents;
        step( os, 1 );
        assert( presents > before );

        bool varied = false;

        for ( auto v : fb )
            if ( v != fb[0] ) {
                varied = true;
                break;
            }

        assert( varied );
        hashes.insert( hash() );
    }

    assert( hashes.size() == 10 );

    PocketOSEvent home{};
    home.type = PocketOSEventType::SwipeUp;
    home.y = H / 2;
    home.dy = home.y - ( H - 1 );
    pocketos::dispatch_shell_event( os, home );
    settle( os );
    assert( active( os, "LAUNCHER" ) );
    pocketos::dispatch_shell_event( os, activate );
    settle( os );
    assert( active( os, "SPECTACLE" ) );
    pocketos::dispatch_shell_event( os, home );
    settle( os );
    assert( active( os, "LAUNCHER" ) );
    assert( pocketos::shell_launch_app( os, "FOUNTAIN" ) );
    settle( os );
    assert( active( os, "FOUNTAIN" ) );

    const auto before = presents;
    step( os, 5 );
    assert( presents > before );
    pocketos::dispatch_shell_event( os, home );
    settle( os );
    assert( active( os, "LAUNCHER" ) );
    assert( pocketos::shell_launch_app( os, "FENIX" ) );
    settle( os );
    assert( active( os, "FENIX" ) );

    const auto cube = hash();
    step( os, 2 );
    assert( hash() != cube );
    pocketos::dispatch_shell_event( os, activate );
    step( os, 1 );

    bool red = false, green = false, gold = false;

    for ( auto color : fb ) {
        red |= color == 0xf800;
        green |= color == 0x07e0;
        gold |= color == 0xfea0;
    }

    assert( red && green && gold );

    const auto paths = hash();
    step( os, 2 );
    assert( hash() == paths );
    pocketos::dispatch_shell_event( os, activate );
    step( os, 2 );
    assert( hash() != paths );
    pocketos::dispatch_shell_event( os, home );
    settle( os );
    assert( active( os, "LAUNCHER" ) );
    assert( pocketos::shell_launch_app( os, "SYSTEM" ) );
    settle( os );
    step( os, 1 );

    const auto system_core = hash();
    pocketos::dispatch_shell_event( os, { PocketOSEventType::SwipeLeft } );
    settle( os );
    step( os, 4 );
    assert( active( os, "SYSTEM" ) && hash() != system_core );
    pocketos::dispatch_shell_event( os, home );
    settle( os );
    assert( active( os, "LAUNCHER" ) );
    std::printf(
        "PASS | eleven apps and filtered System carousel | four-icon launcher | portrait/landscape | boot/launch PCM | FENIX cube and 2D modes | ten distinct chapters | return/relaunch | FOUNTAIN resources | RAITH alias | %u presents\n",
        presents );
}
