//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - interactive - pocketos
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/console.h"
#include "audio_pump.h"

extern "C" {
__attribute__( ( import_module( "pocket_host" ), import_name( "http_get" ) ) ) int host_http_get(
    const char*, char*, size_t );
__attribute__( ( import_module( "pocket_host" ), import_name( "network_online" ) ) ) int
host_network_online();
__attribute__( ( import_module( "pocket_host" ), import_name( "battery_read" ) ) ) int host_battery_read();
__attribute__( ( import_module( "pocket_host" ), import_name( "imu_read" ) ) ) int host_imu_read(
    float* values );
__attribute__( ( import_module( "pocket_host" ), import_name( "atan2" ) ) ) float host_atan2(
    float y, float x );
__attribute__( ( import_module( "pocket_host" ), import_name( "clock_micros" ) ) ) uint32_t
host_clock_micros();
__attribute__( ( import_module( "pocket_host" ), import_name( "clock_seconds" ) ) ) int host_clock_seconds();
__attribute__( ( import_module( "pocket_host" ), import_name( "clock_date" ) ) ) int host_clock_date();
__attribute__( ( import_module( "pocket_host" ), import_name( "storage_ready" ) ) ) int host_storage_ready();
__attribute__( ( import_module( "pocket_host" ), import_name( "read" ) ) ) int host_read(
    const char*, void*, size_t );
__attribute__( ( import_module( "pocket_host" ), import_name( "write" ) ) ) int host_write(
    const char*, const void*, size_t );
__attribute__( ( import_module( "pocket_host" ), import_name( "audio_ready" ) ) ) int host_audio_ready();
__attribute__( ( import_module( "pocket_host" ), import_name( "tone" ) ) ) void host_tone( int, int );
__attribute__( ( import_module( "pocket_host" ), import_name( "pcm" ) ) ) int host_pcm(
    const int16_t*, size_t, uint32_t, uint8_t );
__attribute__( ( import_module( "pocket_host" ), import_name( "volume" ) ) ) void host_volume( int );
__attribute__( ( import_module( "pocket_host" ), import_name( "stream_start" ) ) ) int host_stream_start(
    int );
__attribute__( ( import_module( "pocket_host" ), import_name( "stream_room" ) ) ) int host_stream_room();
__attribute__( ( import_module( "pocket_host" ), import_name( "stream_write" ) ) ) int host_stream_write(
    const int16_t*, size_t );
__attribute__( ( import_module( "pocket_host" ), import_name( "loop_pcm" ) ) ) int host_loop_pcm(
    const int16_t*, size_t, uint32_t, uint8_t, int );
__attribute__( ( import_module( "pocket_host" ), import_name( "capture_start" ) ) ) int host_capture_start(
    int );
__attribute__( ( import_module( "pocket_host" ), import_name( "capture_read" ) ) ) int host_capture_read(
    int16_t*, size_t );
__attribute__( ( import_module( "pocket_host" ), import_name( "math_pow" ) ) ) float host_pow( float, float );
__attribute__( ( import_module( "pocket_host" ), import_name( "math_exp" ) ) ) float host_exp( float );
__attribute__( ( import_module( "pocket_host" ), import_name( "math_log" ) ) ) float host_log( float );
__attribute__( ( import_module( "pocket_host" ), import_name( "math_log10" ) ) ) float host_log10( float );
__attribute__( ( import_module( "pocket_host" ), import_name( "math_tan" ) ) ) float host_tan( float );
__attribute__( ( import_module( "pocket_host" ), import_name( "math_fmod" ) ) ) double host_fmod(
    double, double );
}

// Module lifetime is the lifetime of static objects, and a reboot discards
// the complete isolated instance. No process-exit handlers are run.
extern "C" int atexit( void ( * )() ) {
    return 0;
}

extern "C" float atan2f( float y, float x ) {
    return host_atan2( y, x );
}

extern "C" float powf( float x, float y ) {
    return host_pow( x, y );
}

extern "C" float expf( float x ) {
    return host_exp( x );
}

extern "C" float logf( float x ) {
    return host_log( x );
}

extern "C" float log10f( float x ) {
    return host_log10( x );
}

extern "C" float tanf( float x ) {
    return host_tan( x );
}

extern "C" float fmodf( float x, float y ) {
    return static_cast<float>( host_fmod( x, y ) );
}

extern "C" double fmod( double x, double y ) {
    return host_fmod( x, y );
}

void pocket_os_riddim_reset_transport();

namespace {
#if defined( POCKETOS_WEB_HIDPI )
constexpr int W = 1600, H = 960;
#else
constexpr int W = 800, H = 480;
#endif
uint16_t pixels[W * H];
uint32_t time_ms = 0, blits = 0;
bool down = false, reset = false;
uint16_t x = 0, y = 0;
char command[96] = {};
unsigned keys = 0;
uint32_t jump = 0, primary = 0, secondary = 0, reset_action = 0, select_action = 0;
int8_t slot = -1;
alignas( PocketOS ) unsigned char storage[sizeof( PocketOS )];
PocketOS* os = nullptr;
pocketos_web::AudioPump audio_pump;
bool looping = false;

bool stream_pcm( void*, pocketos_web::Render render, void* user ) {
    const bool ok =
        audio_pump.stream( render, user, []( bool start ) { return host_stream_start( start ) == 1; } );
    if ( ok && render ) looping = false;
    return ok;
}

bool capture_pcm( void*, pocketos_web::Receive receive, void* user ) {
    return audio_pump.capture( receive, user, []( bool start ) { return host_capture_start( start ) == 1; } );
}

bool loop_pcm( void*, const int16_t* p, size_t frames, uint32_t rate, uint8_t channels ) {
    if ( p && audio_pump.render ) return false;

    const bool ok = host_loop_pcm( p, frames, rate, channels, p ? 1 : 0 ) == 1;
    if ( ok ) looping = p != nullptr;
    return ok;
}

bool queue_loop( void*, const int16_t* p, size_t frames, uint32_t rate, uint8_t channels ) {
    return looping && p && host_loop_pcm( p, frames, rate, channels, 2 ) == 1;
}

void update( void*, PocketOSPlatformState* s ) {
    s->video_ready = s->touch_ready = true;
    s->touching = down;
    s->touch_x = x;
    s->touch_y = y;
    s->move_x = float( bool( keys & 8 ) ) - float( bool( keys & 4 ) );
    s->move_y = float( bool( keys & 1 ) ) - float( bool( keys & 2 ) );
    s->look_x = float( bool( keys & 32 ) ) - float( bool( keys & 16 ) );
    s->look_y = float( bool( keys & 128 ) ) - float( bool( keys & 64 ) );
    s->jump_count = jump;
    s->primary_count = primary;
    s->secondary_count = secondary;
    s->reset_count = reset_action;
    s->select_count = select_action;
    s->selected_slot = slot;
    s->audio_ready = host_audio_ready() != 0;
    audio_pump.pump(
        host_stream_room, []( const int16_t* p, size_t n ) { return host_stream_write( p, n ) == 1; },
        host_capture_read );
    s->storage_ready = host_storage_ready() != 0;
    s->network_ready = host_network_online() == 1;

    const int battery = host_battery_read();
    s->power_ready = battery >= 0 && ( battery / 2 ) <= 100;
    s->battery_percent = s->power_ready ? battery / 2 : 0;
    s->charging = s->power_ready && ( battery & 1 );
    s->battery_mv = 0;
    s->usb_power = false;

    float motion[6] = {};
    s->imu_ready = host_imu_read( motion ) == 1;

    if ( s->imu_ready ) {
        s->accel_x = motion[0];
        s->accel_y = motion[1];
        s->accel_z = motion[2];
        s->gyro_x = motion[3];
        s->gyro_y = motion[4];
        s->gyro_z = motion[5];
    }

    const int seconds = host_clock_seconds();
    s->rtc_ready = seconds >= 0 && seconds < 86400;

    if ( s->rtc_ready ) {
        s->rtc_hour = seconds / 3600;
        s->rtc_minute = ( seconds / 60 ) % 60;
        s->rtc_second = seconds % 60;
    }

    const int date = host_clock_date();
    s->rtc_year = date > 0 ? static_cast<uint16_t>( date / 10000 ) : 0;
    s->rtc_month = date > 0 ? static_cast<uint8_t>( ( date / 100 ) % 100 ) : 0;
    s->rtc_day = date > 0 ? static_cast<uint8_t>( date % 100 ) : 0;

    // The guest storage bridge has a per-file bound; do not report host disk space.
    s->storage_mb = 0;
}

bool init( void* u, PocketOSPlatformState* s ) {
    update( u, s );
    return true;
}

uint32_t millis( void* ) {
    return time_ms;
}

uint32_t micros( void* ) {
    return host_clock_micros();
}

uint16_t* fb( void*, size_t* n ) {
    if ( n ) *n = W * H;
    return pixels;
}

void blit( void*, int, int, int, int, const uint16_t*, int ) {
    ++blits;
}

bool read( void*, const char* path, void* data, size_t cap, size_t* n ) {
    if ( n ) *n = 0;

    const int count = host_read( path, data, cap );
    if ( count < 0 || static_cast<size_t>( count ) > cap ) return false;
    if ( n ) *n = static_cast<size_t>( count );
    return true;
}

PocketOSStorageReadResult read_checked( void*, const char* path, void* out, size_t cap, size_t* n ) {
    using R = PocketOSStorageReadResult;
    if ( n ) *n = 0;
    if ( !path || !out || !n || !cap ) return R::InvalidArgument;
    if ( !host_storage_ready() ) return R::Unavailable;

    const int count = host_read( path, out, cap );
    if ( count == -2 ) return R::Missing;
    if ( count == -3 ) return R::BufferTooSmall;
    if ( count < 0 || static_cast<size_t>( count ) > cap ) return R::IoError;
    *n = static_cast<size_t>( count );
    return R::Ok;
}

bool write( void*, const char* path, const void* data, size_t n ) {
    return host_write( path, data, n ) == 1;
}

void tone( void*, int hz, int ms ) {
    host_tone( hz, ms );
}

bool pcm( void*, const int16_t* data, size_t count, uint32_t rate, uint8_t channels ) {
    return host_pcm( data, count, rate, channels ) == 1;
}

void volume( void*, int v ) {
    host_volume( v );
}

int http( void*, const char* method, const char* url, const char* body, char* output, size_t capacity ) {
    if ( !method || strcmp( method, "GET" ) != 0 || body || !output || !capacity ) return -1;
    return host_http_get( url, output, capacity );
}

void restart( void* ) {
    reset = true;
}
}


extern "C" int32_t kernel() {
    if ( os ) return -1;

    PocketOSPlatform p;
    p.video_width = W;
    p.video_height = H;
    p.video_format = PocketOSPixelFormat::RGB565;
    p.init = init;
    p.update = update;
    p.millis = millis;
    p.micros = micros;
    p.video_framebuffer = fb;
    p.video_blit_rgb565 = blit;
    p.storage_read = read;
    p.storage_write = write;
    p.storage_read_checked = read_checked;
    p.audio_tone = tone;
    p.audio_play_pcm_s16 = pcm;
    p.audio_volume = volume;
    p.audio_loop_pcm_s16 = loop_pcm;
    p.audio_queue_loop_pcm_s16 = queue_loop;
    p.audio_stream_pcm_s16 = stream_pcm;
    p.audio_capture_pcm_s16 = capture_pcm;
    p.network_http = http;
    p.restart = restart;
    os = new ( storage ) PocketOS( p );
    return os->init() ? 0x1337 : -2;
}

extern "C" int32_t pocket_frame( uint32_t ms ) {
    if ( !os || ms < time_ms ) return -1;
    time_ms = ms;
    os->loop();
    return 0;
}

extern "C" void pocket_suspend_audio() {
    if ( !os ) return;

    const bool active = audio_pump.render || audio_pump.receive || looping;
    stream_pcm( nullptr, nullptr, nullptr );
    capture_pcm( nullptr, nullptr, nullptr );
    loop_pcm( nullptr, nullptr, 0, 0, 0 );

    if ( active ) {
        pocket_os_riddim_reset_transport();
        os->invalidate();
    }
}

extern "C" void pocket_touch( int pressed, int px, int py ) {
    down = pressed != 0;
    x = static_cast<uint16_t>( pocketos::clamp_int( px, 0, W - 1 ) );
    y = static_cast<uint16_t>( pocketos::clamp_int( py, 0, H - 1 ) );
}

extern "C" void pocket_keyboard_present( int present ) {
    if ( os ) pocketos::S( os )->hw.hardware_keyboard = present != 0;
}

extern "C" int pocket_text_focus() {
    return os && pocketos::S( os )->hw.field_text_focus;
}

extern "C" int pocket_text_key( unsigned code ) {
    if ( !pocket_text_focus() || code > TextKeyRight ) return 0;
    return pocketos::S( os )->hw.enqueue_text_key( static_cast<uint16_t>( code ) );
}

extern "C" void pocket_keys( unsigned mask ) {
    keys = mask & 255u;
}

extern "C" void pocket_action( unsigned action ) {
    switch ( action ) {
    case 0:
        ++jump;
        break;
    case 1:
        ++primary;
        break;
    case 2:
        ++secondary;
        break;
    case 3:
        ++reset_action;
        break;
    default:
        if ( action >= 4 && action <= 9 ) {
            slot = static_cast<int8_t>( action - 4 );
            ++select_action;
        }
        break;
    }
}

extern "C" int pocket_input_probe( unsigned field ) {
    if ( !os ) return 0;

    auto& reg = pocketos::S( os )->service_registry;

    switch ( field ) {
    case 0:
        return static_cast<int>( reg.get_float( "/INPUT/move_x" ) );
    case 1:
        return static_cast<int>( reg.get_float( "/INPUT/move_y" ) );
    case 2:
        return static_cast<int>( reg.get_float( "/INPUT/look_x" ) );
    case 3:
        return static_cast<int>( reg.get_float( "/INPUT/look_y" ) );
    case 4:
        return reg.get_int( "/INPUT/jump_count" );
    case 5:
        return reg.get_int( "/INPUT/primary_count" );
    case 6:
        return reg.get_int( "/INPUT/secondary_count" );
    case 7:
        return reg.get_int( "/INPUT/reset_count" );
    case 8:
        return reg.get_int( "/INPUT/select_count" );
    case 9:
        return reg.get_int( "/INPUT/selected_slot", -1 );
    default:
        return 0;
    }
}

extern "C" uint16_t* pocket_pixels() {
    return pixels;
}

extern "C" int pocket_width() {
    return W;
}

extern "C" int pocket_height() {
    return H;
}

extern "C" uint32_t pocket_blits() {
    return blits;
}

extern "C" uint32_t pocket_count() {
    return os ? pocketos::S( os )->app_count : 0;
}

extern "C" const char* pocket_active() {
    if ( !os ) return "";
    auto* s = pocketos::S( os );
    return s->boot_active ? "SILK" : s->apps[s->current_app].id;
}

extern "C" int pocket_alert() {
    return os && pocketos::S( os )->silk.view().alert_active;
}

extern "C" int pocket_transition_active() {
    return os && pocketos::S( os )->silk.transition_active();
}

extern "C" int pocket_reset() {
    return reset;
}

extern "C" char* pocket_command_buffer() {
    return command;
}

extern "C" int pocket_command( unsigned n ) {
    if ( !os || n >= sizeof command || pocketos::S( os )->boot_active ) return 0;
    command[n] = 0;
    return pocket_os_console_execute( *os, command ) ? 1 : 0;
}

extern "C" const char* pocket_clock_text() {
    return os ? pocketos::S( os )->service_registry.get_string( "/DATETIME/hhmmss", "" ) : "";
}

extern "C" const char* pocket_ipc_payload() {
    static PocketOSIPCMessage message;
    return os && os->app_ipc_read( "EVENTRX", 0, message ) ? message.payload : "";
}

extern "C" int pocket_perf_complete() {
    if ( !os ) return 0;

    for ( size_t i = 0; i < pocket_os_console_output_count( *os ); ++i ) {
        const char* line = pocket_os_console_output_line( *os, i );
        if ( line && strcmp( line, "Benchmarks: 31 / 31" ) == 0 ) return 1;
    }

    return 0;
}

extern "C" int pocket_imu_ready() {
    return os && pocketos::S( os )->service_registry.get_bool( "/ORIENT/ready" );
}

extern "C" float pocket_imu_roll() {
    return os ? pocketos::S( os )->service_registry.get_float( "/ORIENT/roll" ) : 0;
}

extern "C" int pocket_power_percent() {
    return os && pocketos::S( os )->service_registry.get_bool( "/POWER/ready" )
        ? pocketos::S( os )->service_registry.get_int( "/POWER/percent" )
        : -1;
}

extern "C" int pocket_power_charging() {
    return os && pocketos::S( os )->service_registry.get_bool( "/POWER/ready" )
        ? int( pocketos::S( os )->service_registry.get_bool( "/POWER/charging" ) )
        : -1;
}

extern "C" int pocket_network_status() {
    return os ? pocketos::S( os )->service_registry.get_int( "/NETWORK/browser_online", -1 ) : -1;
}
