//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - contract dispatch
//

#pragma once

// Included by application_abi.cpp, after existing native ABI callbacks.
// Exact, bounded operations only; no host pointer is serialized.
namespace contract_dispatch {
using Status = PocketOSAbiStatus;
constexpr size_t MaxPayload = 512;

uint32_t read32( const uint8_t* p ) {
    return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8 ) | ( uint32_t( p[2] ) << 16 ) |
        ( uint32_t( p[3] ) << 24 );
}

int64_t signed32( const uint8_t* p ) {
    const uint32_t n = read32( p );
    return n <= INT32_MAX ? int64_t( n ) : int64_t( n ) - 4294967296LL;
}

void write_le( uint8_t* p, uint64_t value, size_t bytes ) {
    for ( size_t i = 0; i < bytes; ++i ) {
        p[i] = uint8_t( value );
        value >>= 8;
    }
}

bool overlaps( const void* a, size_t an, const void* b, size_t bn ) {
    if ( !an || !bn ) return false;
    auto x = reinterpret_cast<uintptr_t>( a ), y = reinterpret_cast<uintptr_t>( b );
    return x > UINTPTR_MAX - an || y > UINTPTR_MAX - bn || ( x < y + bn && y < x + an );
}

void zero( uint8_t* p, size_t n ) {
    for ( size_t i = 0; i < n; ++i )
        p[i] = 0;
}

struct Request {
    const uint8_t* input;
    size_t in;
    uint8_t* output;
    size_t cap;
    size_t& size;

    bool inputs( size_t n ) const { return in == n; }

    Status check( size_t input_bytes, size_t result_bytes ) const {
        if ( !inputs( input_bytes ) ) return POCKETOS_ABI_INVALID_ARGUMENT;
        return cap < result_bytes ? POCKETOS_ABI_BUFFER_TOO_SMALL : POCKETOS_ABI_OK;
    }

    Status number( uint64_t value, size_t bytes ) const {
        if ( cap < bytes ) return POCKETOS_ABI_BUFFER_TOO_SMALL;
        write_le( output, value, bytes );
        size = bytes;
        return POCKETOS_ABI_OK;
    }

    Status string( const char* str, size_t n ) const {
        if ( cap < n ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

        for ( size_t i = 0; i < n; ++i )
            output[i] = static_cast<uint8_t>( str[i] );

        size = n;
        return POCKETOS_ABI_OK;
    }
};

// Clip using 64-bit arithmetic before calling Graphics (int coordinates).
Status display( PocketOSAbiAppHandle* h, uint16_t op, const Request& r ) {
    auto& g = h->os->state_->graphics;
    const size_t args = op == POCKETOS_CONTRACT_DISPLAY_SET_PIXEL ? 12
        : op == POCKETOS_CONTRACT_DISPLAY_FILL_SPAN               ? 16
        : op == POCKETOS_CONTRACT_DISPLAY_FILL_RECT               ? 20
        : op == POCKETOS_CONTRACT_DISPLAY_CLEAR                   ? 4
        : op == POCKETOS_CONTRACT_DISPLAY_GET_PIXEL               ? 8
                                                                  : 0;
    const size_t result = op == POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_X ||
            op == POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_Y || op == POCKETOS_CONTRACT_DISPLAY_GET_PIXEL
        ? 4
        : op == POCKETOS_CONTRACT_DISPLAY_GET_PIXEL_FORMAT ? 1
                                                           : 0;
    const auto shape = r.check( args, result );

    if ( shape != POCKETOS_ABI_OK ) return shape;
    if ( !g.ready() || g.width() <= 0 || g.height() <= 0 ) return POCKETOS_ABI_CAPABILITY_MISSING;

    const auto* pixels = static_cast<const pocketos::Graphics&>( g ).pixels();

    switch ( op ) {
    case POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_X:
        return r.number( uint32_t( g.width() ), 4 );
    case POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_Y:
        return r.number( uint32_t( g.height() ), 4 );
    case POCKETOS_CONTRACT_DISPLAY_GET_PIXEL_FORMAT:
        return r.number( 16, 1 ); // logical RGB565
    case POCKETOS_CONTRACT_DISPLAY_GET_PIXEL: {
        auto x = signed32( r.input ), y = signed32( r.input + 4 );
        uint32_t color = 0;

        if ( x >= 0 && y >= 0 && x < g.width() && y < g.height() )
            color = pixels[size_t( y ) * size_t( g.width() ) + size_t( x )];

        return r.number( color, 4 );
    }
    case POCKETOS_CONTRACT_DISPLAY_PIXELS: {
        // Replace the borrowed C++ pointer with a complete BE RGB565 copy.
        if ( size_t( g.width() ) > r.cap / 2u / size_t( g.height() ) ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

        const size_t n = size_t( g.width() ) * size_t( g.height() );

        for ( size_t i = 0; i < n; ++i ) {
            r.output[2 * i] = uint8_t( pixels[i] >> 8 );
            r.output[2 * i + 1] = uint8_t( pixels[i] );
        }

        r.size = n * 2;
        return POCKETOS_ABI_OK;
    }
    case POCKETOS_CONTRACT_DISPLAY_CLEAR: {
        const auto color = read32( r.input );
        if ( color > UINT16_MAX ) return POCKETOS_ABI_INVALID_ARGUMENT;
        g.clear( uint16_t( color ) );
        return POCKETOS_ABI_OK;
    }
    default: {
        const auto color = read32( r.input + args - 4 );
        if ( color > UINT16_MAX ) return POCKETOS_ABI_INVALID_ARGUMENT;

        const int64_t x = signed32( r.input ), y = signed32( r.input + 4 );
        const int64_t w = op == POCKETOS_CONTRACT_DISPLAY_SET_PIXEL ? 1 : signed32( r.input + 8 );
        const int64_t ht = op == POCKETOS_CONTRACT_DISPLAY_FILL_RECT ? signed32( r.input + 12 ) : 1;

        if ( w <= 0 || ht <= 0 ) return POCKETOS_ABI_OK;

        const int64_t x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > g.width() ? g.width() : x + w,
                      y1 = y + ht > g.height() ? g.height() : y + ht;

        if ( x0 < x1 && y0 < y1 )
            g.fill_rect( int( x0 ), int( y0 ), int( x1 - x0 ), int( y1 - y0 ), uint16_t( color ) );

        return POCKETOS_ABI_OK;
    }
    }
}

Status peripheral_status( pocketos_peripheral::Status s ) {
    using S = pocketos_peripheral::Status;

    switch ( s ) {
    case S::Ok:
        return POCKETOS_ABI_OK;
    case S::Unsupported:
    case S::NotReady:
        return POCKETOS_ABI_CAPABILITY_MISSING;
    case S::Denied:
        return POCKETOS_ABI_PERMISSION_DENIED;
    case S::Invalid:
        return POCKETOS_ABI_INVALID_ARGUMENT;
    case S::Busy:
    case S::IoError:
        return POCKETOS_ABI_BACKEND_FAILURE;
    }

    return POCKETOS_ABI_BACKEND_FAILURE;
}

Status network( PocketOSAbiAppHandle* h, uint16_t op, const Request& r, uint16_t permissions ) {
    namespace hw = pocketos_peripheral;
    if ( !( permissions & PocketOSPermissionNetwork ) ) return POCKETOS_ABI_PERMISSION_DENIED;

    if ( op == POCKETOS_CONTRACT_NETWORK_CONNECT ) {
        if ( !( permissions & PocketOSPermissionPeripherals ) ) return POCKETOS_ABI_PERMISSION_DENIED;
        if ( r.in < 3 || r.in > sizeof( hw::WifiCredentials ) ) return POCKETOS_ABI_INVALID_ARGUMENT;

        hw::WifiCredentials credentials{};
        size_t ssid = 0;

        while ( ssid < r.in && r.input[ssid] )
            ++ssid;

        if ( !ssid || ssid >= sizeof( credentials.ssid ) || ssid + 1 >= r.in )
            return POCKETOS_ABI_INVALID_ARGUMENT;

        size_t pass = ssid + 1;

        while ( pass < r.in && r.input[pass] )
            ++pass;

        if ( pass != r.in - 1 || pass - ssid > sizeof( credentials.password ) )
            return POCKETOS_ABI_INVALID_ARGUMENT;

        for ( size_t i = 0; i < ssid; ++i )
            credentials.ssid[i] = char( r.input[i] );

        for ( size_t i = ssid + 1; i < pass; ++i )
            credentials.password[i - ssid - 1] = char( r.input[i] );

        const auto status =
            h->os->app_peripheral( h->app_id, hw::write( hw::Op::WifiJoin, credentials ) ).status;
        volatile char* wipe = reinterpret_cast<volatile char*>( &credentials );

        for ( size_t i = 0; i < sizeof( credentials ); ++i )
            wipe[i] = 0;

        return peripheral_status( status );
    }

    if ( !r.inputs( 0 ) ) return POCKETOS_ABI_INVALID_ARGUMENT;

    if ( op == POCKETOS_CONTRACT_NETWORK_DISCONNECT ) {
        if ( !( permissions & PocketOSPermissionPeripherals ) ) return POCKETOS_ABI_PERMISSION_DENIED;
        return peripheral_status(
            h->os->app_peripheral( h->app_id, hw::action( hw::Op::WifiLeave ) ).status );
    }

    if ( !r.cap ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

    hw::Snapshot s{};

    // Native provider only, not the browser's online hint.
    const auto st = hw::dispatch( h->os->state_->peripherals, hw::read( hw::Op::Snapshot, s ), true ).status;

    if ( st != hw::Status::Ok ) return peripheral_status( st );
    if ( !( s.available & hw::Wifi ) || !( s.ready & hw::Wifi ) ||
        ( s.wifi_online != 0 && s.wifi_online != 1 ) )
        return POCKETOS_ABI_CAPABILITY_MISSING;
    if ( op == POCKETOS_CONTRACT_NETWORK_IS_CONNECTED ) return r.number( uint8_t( s.wifi_online ), 1 );
    if ( !s.wifi_online || !s.ip[0] ) return POCKETOS_ABI_NOT_FOUND;

    const size_t ip_length = bounded_length( s.ip, sizeof( s.ip ) );
    if ( ip_length >= sizeof( s.ip ) ) return POCKETOS_ABI_BACKEND_FAILURE;

    // The provider record has room for IPv4 only. Validate dotted decimal.
    unsigned parts = 0, digits = 0, value = 0;

    for ( size_t i = 0; i < ip_length; ++i ) {
        const char c = s.ip[i];
        if ( c == '.' ) {
            if ( !digits || value > 255 || ++parts > 3 ) return POCKETOS_ABI_BACKEND_FAILURE;
            digits = value = 0;
        } else if ( c >= '0' && c <= '9' && digits < 3 ) {
            ++digits;
            value = value * 10u + unsigned( c - '0' );
        } else
            return POCKETOS_ABI_BACKEND_FAILURE;
    }

    if ( parts != 3 || !digits || value > 255 ) return POCKETOS_ABI_BACKEND_FAILURE;
    return r.string( s.ip, ip_length + 1 );
}

Status call_known( PocketOSAbiAppHandle* h, uint16_t op, const Request& r, uint16_t permissions ) {
    auto& os = *h->os;
    auto& state = *os.state_;

    if ( op >= POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_X && op <= POCKETOS_CONTRACT_DISPLAY_PIXELS )
        return display( h, op, r );
    if ( ( op >= POCKETOS_CONTRACT_FILE_READ && op <= POCKETOS_CONTRACT_FILESYSTEM_LIST ) ||
        op == POCKETOS_CONTRACT_RESOURCE_MANAGER_RETRIEVE )
        return pocketos_contract_storage( h, op, r.input, r.in, r.output, r.cap, &r.size );
    if ( op >= POCKETOS_CONTRACT_NETWORK_IS_CONNECTED && op <= POCKETOS_CONTRACT_NETWORK_DISCONNECT )
        return network( h, op, r, permissions );

    switch ( op ) {
    case POCKETOS_CONTRACT_TIMER_MILLIS:
    case POCKETOS_CONTRACT_TIMER_MICROS: {
        const auto shape = r.check( 0, 8 );
        if ( shape != POCKETOS_ABI_OK ) return shape;

        uint64_t value = 0;
        const auto status =
            op == POCKETOS_CONTRACT_TIMER_MILLIS ? millis64( h, &value ) : micros64( h, &value );

        return status == POCKETOS_ABI_OK ? r.number( value, 8 ) : status;
    }
    case POCKETOS_CONTRACT_SYSTEM_GET_VERSION:
        if ( !r.inputs( 0 ) ) return POCKETOS_ABI_INVALID_ARGUMENT;
        return r.string( POCKETOS_VERSION_STRING, sizeof( POCKETOS_VERSION_STRING ) );
    case POCKETOS_CONTRACT_AUDIO_SET_VOLUME:
        if ( !r.inputs( 1 ) || r.input[0] > 100 ) return POCKETOS_ABI_INVALID_ARGUMENT;
        if ( !state.hw.audio_ready || !os.platform_.audio_volume ) return POCKETOS_ABI_CAPABILITY_MISSING;
        // The native service applies volume on its next update, respecting mute.
        return os.app_service_set_checked( "AUDIO", "volume", PocketOSValue::integer( r.input[0] ) )
            ? POCKETOS_ABI_OK
            : POCKETOS_ABI_BACKEND_FAILURE;
    case POCKETOS_CONTRACT_POWER_GET_BATTERY_PERCENT:
    case POCKETOS_CONTRACT_POWER_IS_CHARGING:
    case POCKETOS_CONTRACT_POWER_IS_EXTERNAL_POWER: {
        const auto shape = r.check( 0, 1 );
        if ( shape != POCKETOS_ABI_OK ) return shape;
        if ( !state.hw.power_ready || state.hw.battery_percent < 0 || state.hw.battery_percent > 100 )
            return POCKETOS_ABI_CAPABILITY_MISSING;
#if POCKET_OS_WEB_POWER
        // Browser battery information does not identify an external supply.
        if ( op == POCKETOS_CONTRACT_POWER_IS_EXTERNAL_POWER ) return POCKETOS_ABI_CAPABILITY_MISSING;
#endif
        return r.number( op == POCKETOS_CONTRACT_POWER_GET_BATTERY_PERCENT
                ? uint8_t( state.hw.battery_percent )
                : op == POCKETOS_CONTRACT_POWER_IS_CHARGING ? uint8_t( state.hw.charging )
                                                            : uint8_t( state.hw.usb_power ),
            1 );
    }
    case POCKETOS_CONTRACT_ORIENTATION_GET: {
        const auto shape = r.check( 0, 2 );
        if ( shape != POCKETOS_ABI_OK ) return shape;

        const auto rotation = state.display_orientation;

        if ( !state.hw.imu_ready || rotation < 0 || rotation > 270 || rotation % 90 )
            return POCKETOS_ABI_CAPABILITY_MISSING;

        return r.number( uint16_t( rotation ), 2 );
    }
    case POCKETOS_CONTRACT_RANDOM_GET: {
        const auto shape = r.check( 0, 4 );
        if ( shape != POCKETOS_ABI_OK ) return shape;

        // Full period 32-bit LCG for non-cryptographic games (OS-scoped).
        state.contract_random_state = state.contract_random_state * 1664525u + 1013904223u;
        return r.number( state.contract_random_state, 4 );
    }
    case POCKETOS_CONTRACT_RANDOM_SEED:
        if ( !r.inputs( 4 ) ) return POCKETOS_ABI_INVALID_ARGUMENT;
        state.contract_random_state = read32( r.input );
        return POCKETOS_ABI_OK;

    // These frozen interfaces currently have no matching complete native
    // operation. Do not synthesize canonical data from lossy proxies.
    case POCKETOS_CONTRACT_ACCELEROMETER_GET:
    case POCKETOS_CONTRACT_AUDIO_AVAILABLE:
    case POCKETOS_CONTRACT_AUDIO_WRITE:
    case POCKETOS_CONTRACT_AUDIO_CLEAR:
    case POCKETOS_CONTRACT_CAMERA_GET_RESOLUTION_X:
    case POCKETOS_CONTRACT_CAMERA_GET_RESOLUTION_Y:
    case POCKETOS_CONTRACT_CAMERA_CAPTURE:
    case POCKETOS_CONTRACT_CLOCK_GET_TIME:
    case POCKETOS_CONTRACT_CLOCK_GET_DATE:
    case POCKETOS_CONTRACT_CLOCK_GET:
    case POCKETOS_CONTRACT_CLOCK_SET_TIME:
    case POCKETOS_CONTRACT_CLOCK_SET_DATE:
    case POCKETOS_CONTRACT_CLOCK_SET:
    case POCKETOS_CONTRACT_CLOCK_NOW:
    case POCKETOS_CONTRACT_CONSOLE_AVAILABLE:
    case POCKETOS_CONTRACT_CONSOLE_READ:
    case POCKETOS_CONTRACT_CONSOLE_WRITE:

    // The existing expansion GPIO adapter changes pin mode during both
    // digital reads and writes, unlike the independent frozen GPIO methods.
    case POCKETOS_CONTRACT_GPIO_SET_MODE:
    case POCKETOS_CONTRACT_GPIO_ANALOG_READ:
    case POCKETOS_CONTRACT_GPIO_DIGITAL_READ:
    case POCKETOS_CONTRACT_GPIO_DIGITAL_WRITE:
    case POCKETOS_CONTRACT_GAMEPAD_GET:
    case POCKETOS_CONTRACT_GYROSCOPE_GET:
    case POCKETOS_CONTRACT_HTTP_GET:
    case POCKETOS_CONTRACT_KEYBOARD_IS_DOWN:
    case POCKETOS_CONTRACT_KEYBOARD_READ:
    case POCKETOS_CONTRACT_LIGHT_SENSOR_GET:
    case POCKETOS_CONTRACT_MEMORY_GET_TOTAL:
    case POCKETOS_CONTRACT_MEMORY_GET_FREE:
    case POCKETOS_CONTRACT_MICROPHONE_AVAILABLE:
    case POCKETOS_CONTRACT_MICROPHONE_READ:
    case POCKETOS_CONTRACT_MOUSE_GET:
    case POCKETOS_CONTRACT_SOCKET_OPEN:
    case POCKETOS_CONTRACT_SOCKET_CONNECT:
    case POCKETOS_CONTRACT_SOCKET_WRITE:
    case POCKETOS_CONTRACT_SOCKET_READ:
    case POCKETOS_CONTRACT_SOCKET_CLOSE:
    case POCKETOS_CONTRACT_TOUCH_GET:
    case POCKETOS_CONTRACT_VIBRATION_START:
    case POCKETOS_CONTRACT_VIBRATION_STOP:
        return POCKETOS_ABI_CAPABILITY_MISSING;
    default:
        return POCKETOS_ABI_INVALID_ARGUMENT;
    }
}
}


PocketOSAbiStatus contract_call( PocketOSAbiAppHandle* h, uint16_t op, const uint8_t* input, size_t in,
    uint8_t* output, size_t cap, size_t* actual ) {
    using namespace contract_dispatch;

    if ( !actual || ( !input && in ) || ( !output && cap ) || in > MaxPayload || cap > MaxPayload ||
        overlaps( input, in, output, cap ) || overlaps( input, in, actual, sizeof( *actual ) ) ||
        overlaps( output, cap, actual, sizeof( *actual ) ) )
        return POCKETOS_ABI_INVALID_ARGUMENT;

    *actual = 0;
    zero( output, cap );
    if ( !pocketos_contract_operation_known( op ) ) return POCKETOS_ABI_INVALID_ARGUMENT;
    if ( pocketos_contract_operation_privileged( op ) ) return POCKETOS_ABI_PERMISSION_DENIED;
    if ( !h || !h->os || !h->os->state_ ) return POCKETOS_ABI_INVALID_ARGUMENT;

    auto* s = h->os->state_;

    if ( !h->app_id || !s->apps || s->current_app < 0 || size_t( s->current_app ) >= s->app_count ||
        size_t( s->current_app ) >= PocketOS::State::ABI_APP_CAPACITY ||
        h != &s->abi_handles[s->current_app] || !pocketos::str_eq( s->apps[s->current_app].id, h->app_id ) )
        return POCKETOS_ABI_PERMISSION_DENIED;

    const auto status =
        call_known( h, op, { input, in, output, cap, *actual }, s->apps[s->current_app].permissions );

    if ( status != POCKETOS_ABI_OK || *actual > cap ) {
        zero( output, cap );
        *actual = 0;
        return status == POCKETOS_ABI_OK ? POCKETOS_ABI_BACKEND_FAILURE : status;
    }

    if ( cap > *actual ) zero( output + *actual, cap - *actual );
    return status;
}
