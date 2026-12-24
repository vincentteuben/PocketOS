//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - app integration test
//

// Includes
#include "pocketos/internal.h"
#include "apps/launcher/layout.h"
#include "apps/app_state.h"
#include "apps/video/history.h"
#include "apps/system/video_profile.h"
#include "rotated_scanout.h"
#include <algorithm>
#include "apps/launcher/catalogue.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
namespace hw = pocketos_peripheral;
using hw::Op;
using hw::Status;
static int checks = 0;
#define CHECK( x ) do{++checks;if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);abort();}}while(0)
// Exercise the real Tab5 registry configuration, including a deliberate
// full-width FNV-1a collision, saturation and stable dense iteration order.
static void registry_index() {
    using namespace pocketos;
    static_assert( POCKETOS_REGISTRY_HASH_INDEX == 1, "native test must exercise the index" );

    FixedRegistry<384> r;
    const char* a = "/COLLIDE/112789";
    const char* b = "/COLLIDE/349192";

    CHECK( registry_hash( a ) == registry_hash( b ) );
    CHECK( r.set( a, PocketOSValue::integer( 11 ), 1 ) );
    CHECK( r.set( b, PocketOSValue::integer( 22 ), 2 ) );
    CHECK( r.get_int( a ) == 11 && r.get_int( b ) == 22 );
    CHECK( r.set( a, PocketOSValue::integer( 11 ), 3 ) );
    CHECK( r.nth( 0 )->changed_ms == 1 );
    CHECK( r.set( a, PocketOSValue::integer( 33 ), 4 ) );
    CHECK( r.nth( 0 )->changed_ms == 4 && r.get_int( b ) == 22 );

    for ( unsigned i = 2; i < 384; ++i ) {
        char path[64];
        snprintf( path, sizeof( path ), "/APPMGR/test%u", i );
        CHECK( r.set( path, PocketOSValue::integer( i ), i ) );
    }

    CHECK( r.size() == 384 && r.nth( 384 ) == nullptr );
    CHECK( !r.set( "/overflow", PocketOSValue::integer( 0 ), 1000 ) );
    CHECK( !r.set( nullptr, PocketOSValue::integer( 0 ), 1000 ) );

    char too_long[65];
    memset( too_long, 'x', sizeof( too_long ) - 1 );
    too_long[64] = 0;
    CHECK( !r.set( too_long, PocketOSValue::integer( 0 ), 1000 ) );
    CHECK( r.rejected_writes() == 3 );

    PocketOSValue out;
    CHECK( !r.get( "/missing", out ) && !r.get( nullptr, out ) );

    for ( unsigned i = 2; i < 384; ++i ) {
        char path[64];
        snprintf( path, sizeof( path ), "/APPMGR/test%u", i );
        CHECK( r.get_int( path, -1 ) == int( i ) );
        CHECK( r.nth( i ) && str_eq( r.nth( i )->path, path ) );
        CHECK( r.set( path, PocketOSValue::integer( -int( i ) ), 1000 ) );
        CHECK( r.get_int( path ) == -int( i ) && r.nth( i )->changed_ms == 1000 );
    }

    CHECK( r.get_int( a ) == 33 && r.get_int( b ) == 22 );
    CHECK( r.nth( 0 ) && r.nth( 1 ) && str_eq( r.nth( 0 )->path, a ) && str_eq( r.nth( 1 )->path, b ) );
    CHECK( r.size() == 384 && r.rejected_writes() == 3 );
    puts( "Tab5 indexed registry: collision, saturation, values, timestamps and order PASS" );
}

struct Fixture {
    std::vector<uint16_t> fb = std::vector<uint16_t>( 720u * 1280u );
    std::vector<uint8_t> file;
    std::string path;
    unsigned calls[256] = {};
    unsigned released = 0, frames_written = 0, clock_sets = 0, rs_sent = 0, grove_io = 0, switches = 0;
    bool record = false, camera = false;
    uint32_t t = 0;
};

static hw::Result mock( void* p, const hw::Request& r ) {
    auto& f = *static_cast<Fixture*>( p );
    CHECK( hw::validate( r ) );
    ++f.calls[unsigned( r.op )];

    switch ( r.op ) {
    case Op::Snapshot: {
        hw::Snapshot s{};
        s.available = s.ready = ( 1u << 15 ) - 1;
        s.sd_mib = 128;
        s.usb_mib = 64;
        s.battery_mv = 3800;
        return hw::output( r, s );
    }
    case Op::ClockRead: {
        hw::Clock c{ 2026, 12, 20, 1, 2, 3 };
        return hw::output( r, c );
    }
    case Op::ClockSet:
        ++f.clock_sets;
        break;
    case Op::RtcAlarmRead: {
        hw::DailyAlarm a{ 1, 2, 1, 0 };
        return hw::output( r, a );
    }
    case Op::RtcAlarmSet:
        CHECK( hw::unpack<hw::DailyAlarm>( r.input ).enabled == 1 );
        break;
    case Op::PcmStart:
        f.record = true;
        break;
    case Op::PcmStop:
        f.record = false;
        break;
    case Op::PcmRead: {
        if ( !f.record ) return { Status::NotReady, 0 };

        hw::PcmBlock b{};
        b.frames = 256;

        for ( unsigned i = 0; i < 512; ++i )
            b.samples[i] = int16_t( i * 3 );

        return hw::output( r, b );
    }
    case Op::PcmWrite:
        f.frames_written += hw::unpack<hw::PcmBlock>( r.input ).frames;
        break;
    case Op::CameraStart:
        f.camera = true;
        break;
    case Op::CameraStop:
        f.camera = false;
        break;
    case Op::CameraRead: {
        if ( !f.camera ) return { Status::NotReady, 0 };

        static hw::CameraFrame frame{};
        frame.sequence++;
        frame.pixels[0] = 0xf800;
        return hw::output( r, frame );
    }
    case Op::CameraCapture:
        CHECK( f.camera );
        break;
    case Op::CameraPhotoInfo: {
        hw::CameraPhoto v{};
        v.width = 1600;
        v.height = 1200;
        v.state = 2;
        strcpy( v.path, "/rc4/still.ppm" );
        return hw::output( r, v );
    }
    case Op::ExpansionPinRead: {
        hw::Switch l{ 1 };
        return hw::output( r, l );
    }
    case Op::ExpansionPinWrite:
        CHECK( hw::unpack<hw::ExpansionPin>( r.input ).pin == 2 );
        break;
    case Op::ExpansionSpiTransfer: {
        hw::Bytes v{};
        v.count = hw::unpack<hw::SpiTransfer>( r.input ).count;
        return hw::output( r, v );
    }
    case Op::ExpansionUartRead: {
        hw::Bytes v{};
        v.count = 1;
        return hw::output( r, v );
    }
    case Op::ExpansionUartWrite:
        CHECK( hw::unpack<hw::Bytes>( r.input ).count == 8 );
        break;
    case Op::BleNotification: {
        hw::Notification v{};
        v.handle = 1;
        v.count = 1;
        v.bytes[0] = 42;
        return hw::output( r, v );
    }
    case Op::WifiList: {
        hw::WifiList l{};
        l.count = 1;
        strcpy( l.entries[0].ssid, "test-network" );
        return hw::output( r, l );
    }
    case Op::WifiJoin: {
        auto w = hw::unpack<hw::WifiCredentials>( r.input );
        CHECK( !strcmp( w.ssid, "test-network" ) );
        break;
    }
    case Op::BleList: {
        hw::BleList l{};
        l.count = 1;
        strcpy( l.entries[0].name, "demo" );
        return hw::output( r, l );
    }
    case Op::BleConnect:
        CHECK( !strcmp( hw::unpack<hw::BlePeer>( r.input ).name, "demo" ) );
        break;
    case Op::BleGattList: {
        hw::GattList l{};
        l.count = 1;
        l.entries[0].handle = 5;
        strcpy( l.entries[0].uuid, "180f" );
        return hw::output( r, l );
    }
    case Op::BleGattRead:
        CHECK( hw::unpack<hw::GattHandle>( r.input ).handle == 5 );
        break;
    case Op::BleGattValue: {
        hw::Bytes v{};
        v.count = 1;
        v.data[0] = 42;
        return hw::output( r, v );
    }
    case Op::RsRead: {
        hw::Bytes v{};
        v.count = 3;
        v.data[0] = 42;
        return hw::output( r, v );
    }
    case Op::RsWrite:
        f.rs_sent += hw::unpack<hw::Bytes>( r.input ).count;
        break;
    case Op::UsbRead: {
        hw::HidReport v{};
        v.kind = 1;
        v.count = 8;
        return hw::output( r, v );
    }
    case Op::GroveTransfer: {
        ++f.grove_io;

        hw::Bytes v{};
        v.count = hw::unpack<hw::GroveTransfer>( r.input ).read_size;
        return hw::output( r, v );
    }
    case Op::ExpansionPower:
    case Op::ChargeEnable:
    case Op::AntennaSelect:
        ++f.switches;
        break;
    case Op::PpaBenchmark: {
        hw::PpaBenchmark b{ 100, 10, 1 };
        return hw::output( r, b );
    }
    default:
        break;
    }

    return { Status::Ok, 0 };
}

static void release( void* p ) {
    auto& f = *static_cast<Fixture*>( p );
    ++f.released;
    f.record = f.camera = false;
}

static bool init( void*, PocketOSPlatformState* s ) {
    s->video_ready = true;
    return true;
}

static uint16_t* fb( void* p, size_t* n ) {
    auto& f = *static_cast<Fixture*>( p );
    *n = f.fb.size();
    return f.fb.data();
}

static uint32_t ms( void* p ) {
    return static_cast<Fixture*>( p )->t;
}

static bool write_file( void* p, const char* path, const void* bytes, size_t size ) {
    auto& f = *static_cast<Fixture*>( p );
    f.path = path;

    auto* d = static_cast<const uint8_t*>( bytes );
    f.file.assign( d, d + size );
    return true;
}

static bool read_file( void* p, const char* path, void* bytes, size_t cap, size_t* n ) {
    auto& f = *static_cast<Fixture*>( p );
    if ( f.path != path || f.file.size() > cap ) return false;
    memcpy( bytes, f.file.data(), f.file.size() );
    *n = f.file.size();
    return true;
}

static void test() {
    Fixture f{};
    PocketOSPlatform p{};

    p.user = &f;
    p.video_width = 720;
    p.video_height = 1280;
    p.video_framebuffer = fb;
    p.init = init;
    p.millis = ms;
    p.storage_write = write_file;
    p.storage_read = read_file;

    PocketOS os( p, { hw::Version, &f, mock, release } );
    CHECK( os.init() );

    PocketOSAppContext denied( &os, "LAUNCHER" );
    hw::Snapshot s{};

    CHECK( denied.peripheral( hw::read( Op::Snapshot, s ) ).status == Status::Denied );

    size_t count = 0;
    PocketOSApp* apps = pocket_os_default_apps( count );
    PocketOSApp* app = nullptr;

    for ( size_t i = 0; i < count; ++i )
        if ( !strcmp( apps[i].id, "HARDWARE" ) ) app = &apps[i];

    // Use the production shared launcher catalogue with Tab5 settings.
    pocketos_launcher::VisibleCatalogue visible(
        static_cast<int>( count ), [&]( int i ) { return apps[i].id; } );
    CHECK( visible.count > 1 && strcmp( apps[visible.at( 1 )].id, "TODO" ) == 0 );

    bool system = false, hardware = false;

    for ( int slot = 1; slot < visible.count; ++slot ) {
        const char* id = apps[visible.at( slot )].id;
        system |= strcmp( id, "SYSTEM" ) == 0;
        hardware |= strcmp( id, "HARDWARE" ) == 0;
        CHECK( !pocketos_launcher::in_system( id ) );
    }

    CHECK( system && !hardware && app ); // Hardware remains an explicit System advanced route.

    // Compare the restored scene pixel-for-pixel after another renderer has
    // overwritten the framebuffer. Then exercise all mutable cache inputs.
    auto& launcher = apps[0];
    CHECK( !strcmp( launcher.id, "LAUNCHER" ) );
    launcher.update( denied );

    const auto initial = f.fb;
    CHECK( denied.service_int( "APPMGR", "count" ) == int( count ) );
    CHECK( !denied.copy_rgb565_frame( 720, 1280, f.fb.data(), f.fb.size() - 1 ) );
    CHECK( !denied.copy_rgb565_frame( 1280, 720, f.fb.data(), f.fb.size() ) );
    pocketos::S( &os )->graphics.clear( 0x1234 );
    launcher.update( denied );
    CHECK( f.fb == initial );

    auto* core = pocketos::S( &os );
    const pocketos_launcher::Layout layout( 720, 1280, visible.count );

    CHECK( layout.page_size == 12 && layout.page_count > 1 );

    auto set = [&]( const char* path, PocketOSValue value ) {
        CHECK( core->service_registry.set( path, value, f.t ) );
    };
    set( "/INPUT/touching", PocketOSValue::boolean( true ) );
    set( "/INPUT/x", PocketOSValue::integer( layout.x( 0 ) + layout.tile_width / 2 ) );
    set( "/INPUT/y", PocketOSValue::integer( layout.y( 0 ) + layout.tile_height / 2 ) );
    launcher.update( denied );
    CHECK( f.fb != initial );
    set( "/INPUT/touching", PocketOSValue::boolean( false ) );
    launcher.update( denied );
    CHECK( f.fb == initial );
    os.set_animations_enabled( false );
    CHECK( launcher.event( denied, { PocketOSEventType::SwipeLeft } ) );
    launcher.update( denied );
    CHECK( f.fb != initial );

    const auto second = f.fb;
    launcher.init( denied );
    os.set_animations_enabled( true );
    CHECK( launcher.event( denied, { PocketOSEventType::SwipeLeft } ) );
    launcher.update( denied );
    CHECK( f.fb == initial );
    f.t += 120;
    launcher.update( denied );

    for ( int y = 0; y < 1280; ++y ) {
        const int row = y * 720;
        CHECK( std::equal( initial.begin() + row + 360, initial.begin() + row + 720, f.fb.begin() + row ) );
        CHECK( std::equal( second.begin() + row, second.begin() + row + 360, f.fb.begin() + row + 360 ) );
    }

    f.t += 120;
    launcher.update( denied );
    CHECK( f.fb == second );
    core->graphics.clear( 0x4321 );
    launcher.update( denied );
    CHECK( f.fb == second );
    CHECK( launcher.event( denied, { PocketOSEventType::SwipeRight } ) );
    launcher.update( denied );
    CHECK( f.fb == second );
    f.t += 240;
    launcher.update( denied );
    CHECK( f.fb == initial );
    CHECK( launcher.event( denied, { PocketOSEventType::KeyRight } ) );
    launcher.update( denied );
    CHECK( f.fb != initial );
    launcher.init( denied );
    launcher.update( denied );
    CHECK( f.fb == initial );

    char path[64];
    snprintf( path, sizeof( path ), "/APPMGR/item%d_name", visible.at( 1 ) );
    set( path, PocketOSValue::string( "Updated label" ) );
    launcher.update( denied );
    CHECK( f.fb != initial );
    set( path,
        PocketOSValue::string( apps[visible.at( 1 )].manifest.display_name
                ? apps[visible.at( 1 )].manifest.display_name
                : apps[visible.at( 1 )].id ) );
    launcher.update( denied );
    CHECK( f.fb == initial );
    snprintf( path, sizeof( path ), "/APPMGR/item%d_accent", visible.at( 1 ) );
    set( path, PocketOSValue::integer( 0xf800 ) );
    launcher.update( denied );
    CHECK( f.fb != initial );
    set( path, PocketOSValue::integer( apps[visible.at( 1 )].accent ) );
    launcher.update( denied );
    CHECK( f.fb == initial );
    core->theme_dark = !core->theme_dark;
    launcher.update( denied );
    CHECK( f.fb != initial );
    core->theme_dark = !core->theme_dark;
    launcher.update( denied );
    CHECK( f.fb == initial );

    // Reattach the same words with landscape dimensions. A portrait cache
    // must not be used, even though the number of pixels is unchanged.
    os.platform_.video_width = 1280;
    os.platform_.video_height = 720;
    core->graphics.attach( f.fb.data(), f.fb.size(), 1280, 720 );
    launcher.update( denied );
    CHECK( f.fb != initial );

    const auto landscape = f.fb;
    core->graphics.clear( 0x5678 );
    launcher.update( denied );
    CHECK( f.fb == landscape );
    os.platform_.video_width = 720;
    os.platform_.video_height = 1280;
    core->graphics.attach( f.fb.data(), f.fb.size(), 720, 1280 );
    launcher.update( denied );
    CHECK( f.fb == initial );

    // Two actual retained back pages: title-bar overlay must not affect
    // launcher body; an overlapping modal invalidates just that page.
    std::vector<uint16_t> alternate( f.fb.size() );
    core->graphics.attach( f.fb.data(), f.fb.size(), 720, 1280 );
    launcher.update( denied );
    CHECK( f.fb == initial );
    core->graphics.fill_rect( 0, 0, 720, 20, 0xf800 );
    core->graphics.attach_next( alternate.data(), alternate.size() );
    launcher.update( denied );
    CHECK( alternate == initial );
    core->graphics.attach_next( f.fb.data(), f.fb.size() );

    const auto launcher_hits = core->graphics.retained_hits();
    launcher.update( denied );
    CHECK( f.fb == initial );
    CHECK( core->graphics.retained_hits() == launcher_hits + 1 );
    core->graphics.fill_rect( 100, 300, 30, 30, 0xf800 );
    core->graphics.attach_next( alternate.data(), alternate.size() );
    launcher.update( denied );
    CHECK( alternate == initial );
    core->graphics.attach_next( f.fb.data(), f.fb.size() );
    launcher.update( denied );
    CHECK( f.fb == initial );
    puts( "PocketOS launcher: exact layer restoration, input, page, catalogue, orientation PASS" );

    // VIDEO exact retained/full render comparison at native portrait size.
    CHECK( denied.launch_app( "VIDEO" ) );

    PocketOSAppContext video_context( &os, "VIDEO" );
    auto& video = core->apps[core->current_app];

    CHECK( !strcmp( video.id, "VIDEO" ) );

    {
        pocketos_app::ScopedAppState<pocketos_app::VideoHistory> h( video_context );
        CHECK( bool( h ) );

        for ( auto& sample : h.value.samples )
            sample = 75.f;

        h.value.started = true;
        h.value.last_ms = f.t;
    }

    set( "/VIDEO/fps", PocketOSValue::real( 9.6f ) );
    set( "/VIDEO/frame_ms", PocketOSValue::real( 103.9f ) );
    core->graphics.attach( f.fb.data(), f.fb.size(), 720, 1280 );
    video.update( video_context );

    const auto full_video = f.fb;
    core->graphics.attach_next( alternate.data(), alternate.size() );
    video.update( video_context );
    CHECK( alternate == full_video );
    core->graphics.attach_next( f.fb.data(), f.fb.size() );

    const auto video_hits = core->graphics.retained_hits();
    video.update( video_context );
    CHECK( f.fb == full_video );
    CHECK( core->graphics.retained_hits() == video_hits + 1 );
    core->graphics.fill_rect( 100, 300, 30, 30, 0xf800 );
    core->graphics.attach_next( alternate.data(), alternate.size() );
    video.update( video_context );
    CHECK( alternate == full_video );
    core->graphics.attach_next( f.fb.data(), f.fb.size() );
    video.update( video_context );
    CHECK( f.fb == full_video );

    // Different telemetry, same quantized graph: compare to invalidated page.
    set( "/VIDEO/fps", PocketOSValue::real( 27.5f ) );
    set( "/VIDEO/frame_ms", PocketOSValue::real( 52.4f ) );
    core->graphics.attach_next( alternate.data(), alternate.size() );
    video.update( video_context );
    core->graphics.attach( f.fb.data(), f.fb.size(), 720, 1280 );
    video.update( video_context );
    CHECK( alternate == f.fb );

    // Change the quantized graph on the alternate page, not just its labels.
    core->graphics.attach_next( alternate.data(), alternate.size() );
    video.update( video_context );
    core->graphics.attach_next( f.fb.data(), f.fb.size() );

    {
        pocketos_app::ScopedAppState<pocketos_app::VideoHistory> h( video_context );
        h.value.samples[15] = 34.6f;
        h.value.samples[16] = 17.3f;
    }

    const auto graph_deltas = core->graphics.graph_delta_updates();
    const auto graph_pixels = core->graphics.graph_delta_pixels();

    video.update( video_context );
    CHECK( core->graphics.graph_delta_updates() == graph_deltas + 1 );
    CHECK( core->graphics.graph_delta_pixels() > graph_pixels );

    const auto patched = f.fb;
    core->graphics.attach( f.fb.data(), f.fb.size(), 720, 1280 );
    video.update( video_context );
    CHECK( f.fb == patched );
    puts( "PocketOS VIDEO: retained page parity, delta, overlay and telemetry changes PASS" );
    CHECK( app && app->event && app->update && app->init && app->exit );
    CHECK( denied.launch_app( "HARDWARE" ) );

    PocketOSAppContext c( &os, "HARDWARE" );
    CHECK( c.peripheral( hw::read( Op::Snapshot, s ) ).status == Status::Ok );

    auto tap = [&]( int row, bool right = false ) {
        CHECK( app->event(
            c, { PocketOSEventType::Tap, int16_t( right ? 600 : 50 ), int16_t( 94 + 64 * row + 5 ) } ) );
    };
    auto next = [&]() { CHECK( app->event( c, { PocketOSEventType::Tap, 600, 1250 } ) ); };
    auto draw = [&]() {
        f.t += 20;
        app->update( c );
    };

    draw();
    tap( 2 ); // Overview -> PCM
    tap( 2 );

    for ( int i = 0; i < 5; ++i )
        draw();

    CHECK( !f.record );
    CHECK( f.calls[unsigned( Op::PcmRead )] == 32 );
    tap( 3 );
    CHECK( f.path == "/rc4/clip.wav" );
    CHECK( f.file.size() == 44 + 8192 * 4 );
    CHECK( !memcmp( f.file.data(), "RIFF", 4 ) );
    CHECK( !memcmp( f.file.data() + 8, "WAVEfmt ", 8 ) );
    tap( 2, true );

    for ( int i = 0; i < 10; ++i )
        draw();

    CHECK( f.frames_written == 8192 );
    next();
    tap( 0 );
    draw();
    CHECK( f.camera );
    tap( 0, true );
    CHECK( f.path == "/rc4/camera.ppm" );
    CHECK( f.file.size() > hw::CameraWidth * hw::CameraHeight * 3 );
    CHECK( !memcmp( f.file.data(), "P6", 2 ) );
    tap( 1 );
    draw();
    CHECK( f.calls[unsigned( Op::CameraCapture )] == 1 );
    CHECK( f.calls[unsigned( Op::CameraPhotoInfo )] > 0 );
    next();
    CHECK( !f.camera );
    draw();
    tap( 2 );
    draw();
    tap( 2, true );
    tap( 4 );
    tap( 4, true );
    CHECK( f.calls[unsigned( Op::WifiJoin )] == 1 );
    CHECK( f.calls[unsigned( Op::WifiLeave )] == 1 );
    next();
    tap( 0 );
    draw();
    tap( 0, true );
    CHECK( f.calls[unsigned( Op::BleScan )] == 1 );
    CHECK( f.calls[unsigned( Op::BleList )] > 0 );
    tap( 3, true );
    tap( 4 );
    tap( 0 );
    draw();
    tap( 2, true );
    draw();
    CHECK( f.calls[unsigned( Op::BleConnect )] == 1 );
    CHECK( f.calls[unsigned( Op::BleGattRead )] == 1 );
    CHECK( f.calls[unsigned( Op::BleDiscover )] == 1 );
    tap( 5 );
    CHECK( f.calls[unsigned( Op::BleSecure )] == 1 );
    next();
    draw();
    tap( 4 );
    CHECK( f.path == "/usb/rc4/probe.bin" );
    CHECK( f.file.size() == 64 );
    next();
    draw();
    tap( 2, true );
    CHECK( f.rs_sent == 8 );
    CHECK( f.calls[unsigned( Op::RsRead )] > 0 );
    next();
    tap( 2 );
    tap( 2, true );
    CHECK( f.grove_io == 2 );
    next();
    tap( 2, true );
    tap( 3, true );
    tap( 4 );
    CHECK( f.clock_sets == 1 );
    tap( 7, true );
    CHECK( f.calls[unsigned( Op::RtcAlarmSet )] == 1 );
    tap( 6, true );
    CHECK( f.calls[unsigned( Op::RtcAlarmClear )] == 1 );
    next();
    tap( 2, true );
    tap( 3 );
    tap( 4 );
    tap( 5 );
    CHECK( f.switches == 3 );
    next();
    tap( 1 );
    CHECK( f.path == "/rc4/probe.bin" );
    tap( 1, true );
    CHECK( f.calls[unsigned( Op::SdRemount )] == 1 );
    next();
    draw();
    tap( 1, true );
    tap( 2, true );
    tap( 3 );
    tap( 3, true );
    tap( 4, true );
    CHECK( f.calls[unsigned( Op::ExpansionPinRead )] == 1 );
    CHECK( f.calls[unsigned( Op::ExpansionPinWrite )] == 1 );
    CHECK( f.calls[unsigned( Op::ExpansionSpiTransfer )] == 1 );
    CHECK( f.calls[unsigned( Op::ExpansionUartRead )] == 1 );
    CHECK( f.calls[unsigned( Op::ExpansionUartWrite )] == 1 );
    CHECK( c.launch_app( "LAUNCHER" ) );
    CHECK( f.released == 1 );
    CHECK( c.peripheral( hw::read( Op::Snapshot, s ) ).status ==
        Status::Ok ); // native permission, not process isolation
    puts(
        "PocketOS Hardware app: complete simulated gesture -> service -> provider -> file/render lifecycle PASS" );
}

static void graphics_damage_tiles() {
    std::vector<uint16_t> pixels( 1280 * 720 );
    pocketos::Graphics g;

    g.attach( pixels.data(), pixels.size(), 1280, 720 );
    g.begin_frame();
    g.pixel( 0, 0, 0xffff );
    g.pixel( 1279, 719, 0x001f );

    const auto* tiles = g.damage_tiles();
    CHECK( tiles && tiles->row[0] == 1 && tiles->row[22] == ( uint64_t( 1 ) << 39 ) );
    CHECK( g.damage().w == 1280 && g.damage().h == 720 );
    CHECK( tiles->row[10] == 0 );
    g.begin_frame();
    CHECK( tiles->row[0] == 0 && tiles->row[22] == 0 );
    g.clear( 0 );
    CHECK( tiles->row[0] == ( ( uint64_t( 1 ) << 40 ) - 1 ) );
    CHECK( tiles->row[22] == ( ( uint64_t( 1 ) << 40 ) - 1 ) );
}

// Production System benchmark on a persistent 1280x720 logical canvas,
// as used by the physical rotated TAB5. Test the actual damage handoff,
// not just synthetic rectangles; all pixels independently checked.
static void landscape_system_motion() {
    Fixture f{};
    PocketOSPlatform p{};

    p.user = &f;
    p.video_width = 1280;
    p.video_height = 720;
    p.video_framebuffer = fb;
    p.init = init;
    p.millis = ms;

    PocketOS os( p );
    CHECK( os.init() );
    os.set_animations_enabled( false );

    PocketOSAppContext root( &os, "LAUNCHER" );
    CHECK( root.launch_app( "SYSTEM" ) );

    PocketOSAppContext c( &os, "SYSTEM" );
    auto* core = pocketos::S( &os );
    auto& app = core->apps[core->current_app];

    CHECK( !strcmp( app.id, "SYSTEM" ) );
    CHECK( core->service_registry.set( "/POWER/ready", PocketOSValue::boolean( true ), 0 ) );

    // Four carousel moves: Core -> Memory -> Power -> Storage -> Video.
    for ( int i = 0; i < 4; ++i ) {
        CHECK( app.event( c, { PocketOSEventType::KeyRight } ) );
        app.update( c );
    }

    for ( unsigned i = 0; i < unsigned( pocketos_system::VideoView::Benchmark ); ++i ) {
        CHECK( app.event( c, { PocketOSEventType::KeyActivate } ) );
        app.update( c );
    }

    const int r = 270;
    const tab5::Rect full{ 0, 0, 1280, 720 };
    tab5::RotatedScanout tracker;
    tab5::ScanoutPages pages;
    std::vector<uint16_t> first( tab5::Pixels + 2, 0xa55a ), second( tab5::Pixels + 2, 0xa55a );

    CHECK( pages.init( first.data() + 1, second.data() + 1 ) );

    unsigned partial = 0, cropped = 0;

    for ( unsigned frame = 0; frame < 14; ++frame ) {
        f.t += 35;
        core->graphics.begin_frame();

        if ( frame % 3 == 0 ) { // numeric overlays churn alongside the unchanged workload
            CHECK( core->service_registry.set(
                "/VIDEO/render_fps", PocketOSValue::real( 20.f + float( frame ) ), f.t ) );
            CHECK( core->service_registry.set(
                "/VIDEO/present_fps", PocketOSValue::real( 19.f + float( frame ) ), f.t ) );
            CHECK( core->service_registry.set( "/VIDEO/profile_interval_p99_us",
                PocketOSValue::integer( 35000 + int( frame ) * 1000 ), f.t ) );
        }

        app.update( c );

        auto damage = core->graphics.damage();
        CHECK( damage.valid );

        auto plan = tracker.plan_tiles( r, { damage.x, damage.y, damage.w, damage.h },
            core->graphics.damage_tiles(), frame == 0, tab5::Pixels / 4, tab5::Pixels / 2 );
        auto* dst = pages.writable();
        auto* front = pages.front();
        const std::vector<uint16_t> before( front, front + tab5::Pixels );

        if ( plan.work == tab5::RotationWork::Partial ) {
            ++partial;
            if ( plan.cropped ) ++cropped;

            // Host emulates the validated crop geometry, not ESP PPA timing.
            plan.repair.blocks( 1280, 720, [&]( tab5::Rect a ) {
                for ( int y = a.y; y < a.y + a.h; ++y )
                    for ( int x = a.x; x < a.x + a.w; ++x )
                        dst[size_t( 1279 - x ) * 720 + y] = f.fb[size_t( y ) * 1280 + x];
            } );
        } else {
            tab5::Rect out{};
            CHECK( tab5::copy_damage( dst, tab5::Pixels, r, full, f.fb.data(), tab5::Pixels, 1280, out ) );
        }

        CHECK( std::equal( before.begin(), before.end(), front ) );

        for ( int y = 0; y < 720; ++y )
            for ( int x = 0; x < 1280; ++x )
                CHECK( dst[size_t( 1279 - x ) * 720 + y] == f.fb[size_t( y ) * 1280 + x] );

        CHECK( pages.submit( dst ) && pages.complete() );
        tracker.commit( plan, r, f.fb.data(), nullptr );
        CHECK( first.front() == 0xa55a && first.back() == 0xa55a && second.front() == 0xa55a &&
            second.back() == 0xa55a );
    }

    CHECK( partial >= 10 && cropped >= 10 );
    printf(
        "System landscape Full Motion with changing telemetry: %u/14 partial, %u cropped, exact fenced pixel oracle PASS\n",
        partial, cropped );
    CHECK( app.event( c, { PocketOSEventType::KeyActivate } ) ); // Benchmark -> Overview

    unsigned graph_crops = 0, graph_partial = 0;

    for ( unsigned frame = 0; frame < 10; ++frame ) {
        f.t += 251;
        core->graphics.begin_frame();
        CHECK( core->service_registry.set(
            "/VIDEO/render_frame_ms", PocketOSValue::real( 27.f + float( frame ) * 13.f ), f.t ) );
        CHECK( core->service_registry.set(
            "/VIDEO/present_fps", PocketOSValue::real( 4.f + float( frame ) ), f.t ) );
        app.update( c );

        const auto damage = core->graphics.damage();
        CHECK( damage.valid );

        auto plan = tracker.plan_tiles( r, { damage.x, damage.y, damage.w, damage.h },
            core->graphics.damage_tiles(), false, tab5::Pixels / 4, tab5::Pixels / 2 );
        auto* dst = pages.writable();
        auto* front = pages.front();
        const std::vector<uint16_t> before( front, front + tab5::Pixels );

        if ( plan.work == tab5::RotationWork::Partial ) {
            ++graph_partial;
            if ( plan.cropped ) ++graph_crops;
            plan.repair.blocks( 1280, 720, [&]( tab5::Rect a ) {
                for ( int y = a.y; y < a.y + a.h; ++y )
                    for ( int x = a.x; x < a.x + a.w; ++x )
                        dst[size_t( 1279 - x ) * 720 + y] = f.fb[size_t( y ) * 1280 + x];
            } );
        } else {
            tab5::Rect out{};
            CHECK( tab5::copy_damage( dst, tab5::Pixels, r, full, f.fb.data(), tab5::Pixels, 1280, out ) );
        }

        CHECK( std::equal( before.begin(), before.end(), front ) );

        for ( int y = 0; y < 720; ++y )
            for ( int x = 0; x < 1280; ++x )
                CHECK( dst[size_t( 1279 - x ) * 720 + y] == f.fb[size_t( y ) * 1280 + x] );

        CHECK( pages.submit( dst ) && pages.complete() );
        tracker.commit( plan, r, f.fb.data(), nullptr );
        CHECK( first.front() == 0xa55a && first.back() == 0xa55a && second.front() == 0xa55a &&
            second.back() == 0xa55a );
    }

    printf( "System landscape Overview: %u/10 partial, %u cropped, exact fenced pixel oracle PASS\n",
        graph_partial, graph_crops );
    CHECK( graph_partial >= 6 && graph_crops >= 6 );
}

static void refresh_core() {
    struct Clock {
        std::vector<uint16_t> pixels = std::vector<uint16_t>( 720 * 1280 );
        uint32_t time = 100000, next = 120000;
        unsigned begins = 0, disabled = 0;
        bool locked = true;
    } clock;
    PocketOSPlatform p{};

    p.user = &clock;
    p.video_width = 720;
    p.video_height = 1280;
    p.init = init;
    p.millis = []( void* u ) { return static_cast<Clock*>( u )->time / 1000; };
    p.micros = []( void* u ) { return static_cast<Clock*>( u )->time; };
    p.video_framebuffer = []( void* u, size_t* n ) {
        auto& c = *static_cast<Clock*>( u );
        *n = c.pixels.size();
        return c.pixels.data();
    };
    p.video_frame_pacing = []( void* u, uint32_t, unsigned rate, bool begin, uint32_t* deadline ) {
        auto& c = *static_cast<Clock*>( u );

        if ( !rate ) {
            ++c.disabled;
            return false;
        }

        if ( !c.locked ) return false;
        CHECK( rate == 30 );

        if ( begin ) {
            ++c.begins;
            c.next += 34600;
        }

        *deadline = c.next;
        return true;
    };

    PocketOS os( p );
    CHECK( os.init() );

    auto* core = pocketos::S( &os );
    core->boot_active = false;
    core->dirty = true;
    os.loop();
    CHECK( clock.begins == 0 && core->dirty );
    clock.time = 119999;
    os.loop();
    CHECK( clock.begins == 0 );
    clock.time = 120000;
    os.loop();
    CHECK( clock.begins == 1 );
    core->dirty = true;
    clock.time = 121000;
    os.loop();
    CHECK( clock.begins == 1 && core->dirty );
    clock.time = 154600;
    os.loop();
    CHECK( clock.begins == 2 );

    // Loss of refresh lock returns to ordinary deadlines and dirty rendering.
    clock.locked = false;
    core->dirty = true;
    clock.time = 155000;
    os.loop();
    CHECK( clock.begins == 2 && !core->dirty );
    os.set_core_mode( PocketOSCoreMode::NoBrakes );
    clock.time = 155100;
    os.loop();
    CHECK( clock.disabled > 0 && clock.begins == 2 );
}

int main() {
    registry_index();
    graphics_damage_tiles();
    refresh_core();
    landscape_system_motion();
    test();
    printf( "Integration assertions: %d\n", checks );
}
