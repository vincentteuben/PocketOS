//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - application abi
//

// Includes
#include "runtime/application_abi.h"

#include "pocketos/internal.h"
#include "abi/contract_operations.h"
#include "runtime/contract_storage.h"
#if defined( POCKETOS_CONTRACT_BACKENDS ) || defined( POCKETOS_RAITH_NULL ) || defined( POCKETOS_RAITH_LINUX )
#include "pocketos/contract_backends.h"
#include "pocketos/contracts/Accelerometer.h"
#include "pocketos/contracts/Audio.h"
#include "pocketos/contracts/Camera.h"
#include "pocketos/contracts/Clock.h"
#include "pocketos/contracts/Console.h"
#include "pocketos/contracts/GPIO.h"
#include "pocketos/contracts/Gamepad.h"
#include "pocketos/contracts/Gyroscope.h"
#include "pocketos/contracts/Http.h"
#include "pocketos/contracts/Keyboard.h"
#include "pocketos/contracts/LightSensor.h"
#include "pocketos/contracts/Memory.h"
#include "pocketos/contracts/Microphone.h"
#include "pocketos/contracts/Mouse.h"
#include "pocketos/contracts/Socket.h"
#include "pocketos/contracts/Touch.h"
#include "pocketos/contracts/Vibration.h"
#endif

namespace {
size_t bounded_length( const char* value, size_t capacity ) {
    size_t n = 0;

    while ( n < capacity && value[n] )
        ++n;

    return n;
}

// ABI strings are counted, not NUL-terminated. Reject embedded NUL or a path
// separator so the counted name and the registry path name cannot diverge.
bool registry_name( const char* value, size_t length, size_t capacity ) {
    if ( !value || !length || length >= capacity ) return false;

    for ( size_t i = 0; i < length; ++i )
        if ( value[i] == '\0' || value[i] == '/' ) return false;

    return true;
}

uint32_t capabilities( PocketOSAbiAppHandle* ) {
    return pocket_os_target_capabilities();
}

uint32_t millis( PocketOSAbiAppHandle* h ) {
    return h && h->os ? h->os->clock_millis() : 0;
}

uint32_t micros( PocketOSAbiAppHandle* h ) {
    return h && h->os ? h->os->clock_micros() : 0;
}

PocketOSAbiStatus micros64( PocketOSAbiAppHandle* h, uint64_t* value ) {
    if ( !value ) return POCKETOS_ABI_INVALID_ARGUMENT;
    *value = 0;
    if ( !h || !h->os ) return POCKETOS_ABI_INVALID_ARGUMENT;

    const auto& p = h->os->platform_;
    if ( !p.monotonic_micros ) return POCKETOS_ABI_CAPABILITY_MISSING;
    *value = p.monotonic_micros( p.user );
    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus millis64( PocketOSAbiAppHandle* h, uint64_t* value ) {
    const auto result = micros64( h, value );
    if ( result == POCKETOS_ABI_OK ) *value /= 1000u;
    return result;
}

uint16_t width( PocketOSAbiAppHandle* h ) {
    return h && h->os ? h->os->platform_.video_width : 0;
}

uint16_t height( PocketOSAbiAppHandle* h ) {
    return h && h->os ? h->os->platform_.video_height : 0;
}

PocketOSAbiStatus invalidate( PocketOSAbiAppHandle* h ) {
    if ( !h || !h->os ) return POCKETOS_ABI_INVALID_ARGUMENT;
    h->os->invalidate();
    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus launch( PocketOSAbiAppHandle* h, const char* id, size_t n ) {
    if ( !h || !h->os || !id || n == 0 || n >= 12 ) return POCKETOS_ABI_INVALID_ARGUMENT;

    char copy[12] = {};

    for ( size_t i = 0; i < n; ++i )
        copy[i] = id[i];

    return h->os->app_launch( copy ) ? POCKETOS_ABI_OK : POCKETOS_ABI_NOT_FOUND;
}

PocketOSAbiStatus service_get(
    PocketOSAbiAppHandle* h, const char* s, size_t sn, const char* k, size_t kn, PocketOSAbiValue* out ) {
    if ( !h || !h->os || !registry_name( s, sn, 9 ) || !registry_name( k, kn, 40 ) || !out ||
        out->struct_size < sizeof( *out ) )
        return POCKETOS_ABI_INVALID_ARGUMENT;

    char service[9] = {}, key[40] = {};

    for ( size_t i = 0; i < sn; ++i )
        service[i] = s[i];

    for ( size_t i = 0; i < kn; ++i )
        key[i] = k[i];

    PocketOSValue value;

    // Clear the full value payload, including stale non-selected fields.
    const uint32_t advertised_size = out->struct_size;

    *out = {};
    out->struct_size = advertised_size;
    if ( !h->os->app_service_get( service, key, value ) ) return POCKETOS_ABI_NOT_FOUND;
    out->type = static_cast<uint32_t>( value.type );

    if ( value.type == PocketOSValueType::Bool )
        out->int_value = value.b ? 1 : 0;
    else if ( value.type == PocketOSValueType::Int )
        out->int_value = value.i;
    else if ( value.type == PocketOSValueType::Float )
        out->float_value = value.f;
    else if ( value.type == PocketOSValueType::String )
        pocketos::str_copy( out->string_value, sizeof( out->string_value ), value.s );

    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus service_set( PocketOSAbiAppHandle* h, const char* s, size_t sn, const char* k, size_t kn,
    const PocketOSAbiValue* in ) {
    if ( !h || !h->os || !registry_name( s, sn, 9 ) || !registry_name( k, kn, 40 ) || !in ||
        in->struct_size < sizeof( *in ) || in->type == POCKETOS_ABI_VALUE_EMPTY ||
        in->type > POCKETOS_ABI_VALUE_STRING )
        return POCKETOS_ABI_INVALID_ARGUMENT;

    char service[9] = {}, key[40] = {};

    for ( size_t i = 0; i < sn; ++i )
        service[i] = s[i];

    for ( size_t i = 0; i < kn; ++i )
        key[i] = k[i];

    PocketOSValue value{};

    switch ( in->type ) {
    case POCKETOS_ABI_VALUE_BOOL:
        if ( in->int_value != 0 && in->int_value != 1 ) return POCKETOS_ABI_INVALID_ARGUMENT;
        value = PocketOSValue::boolean( in->int_value != 0 );
        break;
    case POCKETOS_ABI_VALUE_INT:
        value = PocketOSValue::integer( in->int_value );
        break;
    case POCKETOS_ABI_VALUE_FLOAT:
        value = PocketOSValue::real( in->float_value );
        break;
    case POCKETOS_ABI_VALUE_STRING:
        if ( bounded_length( in->string_value, sizeof( in->string_value ) ) == sizeof( in->string_value ) )
            return POCKETOS_ABI_INVALID_ARGUMENT;
        value = PocketOSValue::string( in->string_value );
        break;
    default:
        return POCKETOS_ABI_INVALID_ARGUMENT;
    }

    return h->os->app_service_set_checked( service, key, value ) ? POCKETOS_ABI_OK
                                                                 : POCKETOS_ABI_BACKEND_FAILURE;
}

#define GRAPHICS_HANDLE() \
    if ( !h || !h->os || !h->os->state_ ) return POCKETOS_ABI_INVALID_ARGUMENT; \
    auto& g = h->os->state_->graphics; \
    if ( !POCKET_OS_DRIVER_VIDEO ) return POCKETOS_ABI_CAPABILITY_MISSING
PocketOSAbiStatus clear( PocketOSAbiAppHandle* h, uint16_t c ) {
    GRAPHICS_HANDLE();
    g.clear( c );
    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus pixel( PocketOSAbiAppHandle* h, int32_t x, int32_t y, uint16_t c ) {
    GRAPHICS_HANDLE();
    g.pixel( x, y, c );
    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus line(
    PocketOSAbiAppHandle* h, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c ) {
    GRAPHICS_HANDLE();
    g.line( x0, y0, x1, y1, c );
    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus rect( PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t w, int32_t ht, uint16_t c,
    uint32_t f, int32_t r ) {
    GRAPHICS_HANDLE();

    if ( f )
        g.round_rect( x, y, w, ht, r, c, true );
    else
        g.rect( x, y, w, ht, c );

    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus circle( PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t r, uint16_t c, uint32_t f ) {
    GRAPHICS_HANDLE();

    if ( f )
        g.fill_circle( x, y, r, c );
    else
        g.circle( x, y, r, c );

    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus text(
    PocketOSAbiAppHandle* h, int32_t x, int32_t y, uint32_t sz, uint16_t c, const char* t, size_t n ) {
    GRAPHICS_HANDLE();
    if ( !t || n >= 256 ) return POCKETOS_ABI_INVALID_ARGUMENT;

    char copy[256] = {};

    for ( size_t i = 0; i < n; ++i )
        copy[i] = t[i];

    g.text( x, y, static_cast<PocketOSTextSize>( sz ), c, copy );
    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus http( PocketOSAbiAppHandle* h, const char* m, size_t mn, const char* u, size_t un,
    const void* b, size_t bn, void* out, size_t cap, size_t* out_size, int32_t* status ) {
    if ( !h || !h->os || !m || !u || !out || !out_size || !status || mn == 0 || mn >= 12 || un == 0 ||
        un >= 256 || bn >= 512 || ( !b && bn ) || cap == 0 )
        return POCKETOS_ABI_INVALID_ARGUMENT;

    char method[12] = {}, url[256] = {}, body[512] = {};

    for ( size_t i = 0; i < mn; ++i )
        method[i] = m[i];

    for ( size_t i = 0; i < un; ++i )
        url[i] = u[i];

    if ( b )
        for ( size_t i = 0; i < bn; ++i )
            body[i] = static_cast<const char*>( b )[i];

    int result =
        h->os->app_http_request( h->app_id, method, url, b ? body : nullptr, static_cast<char*>( out ), cap );
    *status = result;
    *out_size = bounded_length( static_cast<char*>( out ), cap );
    return result == -403 ? POCKETOS_ABI_PERMISSION_DENIED
                          : ( result < 0 ? POCKETOS_ABI_BACKEND_FAILURE : POCKETOS_ABI_OK );
}

PocketOSAbiStatus storage_read(
    PocketOSAbiAppHandle* h, const char* p, size_t n, void* out, size_t cap, size_t* size ) {
    if ( !h || !h->os || !p || !out || !size || n == 0 || n >= 128 || cap == 0 )
        return POCKETOS_ABI_INVALID_ARGUMENT;

    char path[128] = {};

    for ( size_t i = 0; i < n; ++i )
        path[i] = p[i];

    using R = PocketOSStorageReadResult;

    switch ( h->os->app_storage_read_checked( h->app_id, path, out, cap, size ) ) {
    case R::Ok:
        return POCKETOS_ABI_OK;
    case R::Missing:
        return POCKETOS_ABI_NOT_FOUND;
    case R::AccessDenied:
        return POCKETOS_ABI_PERMISSION_DENIED;
    case R::InvalidArgument:
        return POCKETOS_ABI_INVALID_ARGUMENT;
    case R::BufferTooSmall:
        return POCKETOS_ABI_BUFFER_TOO_SMALL;
    case R::Unavailable:
        return POCKETOS_ABI_CAPABILITY_MISSING;
    default:
        return POCKETOS_ABI_BACKEND_FAILURE;
    }
}

PocketOSAbiStatus storage_write(
    PocketOSAbiAppHandle* h, const char* p, size_t n, const void* d, size_t size ) {
    if ( !h || !h->os || !p || !d || n == 0 || n >= 128 ) return POCKETOS_ABI_INVALID_ARGUMENT;

    char path[128] = {};

    for ( size_t i = 0; i < n; ++i )
        path[i] = p[i];

    using R = PocketOSStorageResult;

    switch ( h->os->app_storage_write_checked( h->app_id, path, d, size ) ) {
    case R::Ok:
        return POCKETOS_ABI_OK;
    case R::AccessDenied:
        return POCKETOS_ABI_PERMISSION_DENIED;
    case R::InvalidArgument:
        return POCKETOS_ABI_INVALID_ARGUMENT;
    case R::Unavailable:
        return POCKETOS_ABI_CAPABILITY_MISSING;
    default:
        return POCKETOS_ABI_BACKEND_FAILURE;
    }
}

PocketOSAbiStatus publish( PocketOSAbiAppHandle* h, const char* t, size_t tn, const char* topic, size_t on,
    const void* p, size_t pn ) {
    if ( !h || !h->os || !t || !topic || !p || tn == 0 || tn >= 12 || on == 0 || on >= 20 || pn >= 48 )
        return POCKETOS_ABI_INVALID_ARGUMENT;

    char target[12] = {}, top[20] = {}, payload[48] = {};

    for ( size_t i = 0; i < tn; ++i )
        target[i] = t[i];

    for ( size_t i = 0; i < on; ++i )
        top[i] = topic[i];

    for ( size_t i = 0; i < pn; ++i )
        payload[i] = static_cast<const char*>( p )[i];

    return h->os->app_ipc_publish( h->app_id, target, top, payload ) ? POCKETOS_ABI_OK
                                                                     : POCKETOS_ABI_PERMISSION_DENIED;
}

PocketOSAbiStatus read_message( PocketOSAbiAppHandle* h, uint32_t after, PocketOSAbiMessage* out ) {
    if ( !h || !h->os || !out || out->struct_size < sizeof( *out ) ) return POCKETOS_ABI_INVALID_ARGUMENT;

    PocketOSIPCMessage m;
    if ( !h->os->app_ipc_read( h->app_id, after, m ) ) return POCKETOS_ABI_NOT_FOUND;
    out->sequence = m.sequence;
    pocketos::str_copy( out->sender, sizeof( out->sender ), m.sender );
    pocketos::str_copy( out->target, sizeof( out->target ), m.target );
    pocketos::str_copy( out->topic, sizeof( out->topic ), m.topic );
    pocketos::str_copy( out->payload, sizeof( out->payload ), m.payload );
    return POCKETOS_ABI_OK;
}

#include "runtime/contract_dispatch.h"

const PocketOSAbiContractApi contract_api = {
    sizeof( PocketOSAbiContractApi ), POCKETOS_APP_ABI_VERSION, contract_call };
const PocketOSAbiSystemApi system_api = { sizeof( PocketOSAbiSystemApi ), POCKETOS_APP_ABI_VERSION,
    capabilities, millis, micros, width, height, invalidate, launch, millis64, micros64 };
const PocketOSAbiServiceApi service_api = {
    sizeof( PocketOSAbiServiceApi ), POCKETOS_APP_ABI_VERSION, service_get, service_set };
const PocketOSAbiGraphicsApi graphics_api = {
    sizeof( PocketOSAbiGraphicsApi ), POCKETOS_APP_ABI_VERSION, clear, pixel, line, rect, circle, text };
const PocketOSAbiIoApi io_api = { sizeof( PocketOSAbiIoApi ), POCKETOS_APP_ABI_VERSION, http, storage_read,
    storage_write, publish, read_message };
}


PocketOSApplicationAbi pocket_os_application_abi( PocketOS& os, const char* app_id ) {
    PocketOSAbiAppHandle* h = nullptr;

    if ( os.state_ ) {
        // Registered catalogue IDs have stable storage. An unknown ID gets
        // only an unprivileged handle, never another app's identity.
        size_t slot = PocketOS::State::ABI_APP_CAPACITY;

        for ( size_t i = 0; app_id && i < os.state_->app_count && i < PocketOS::State::ABI_APP_CAPACITY;
              ++i ) {
            if ( pocketos::str_eq( os.state_->apps[i].id, app_id ) ) {
                slot = i;
                break;
            }
        }

        h = &os.state_->abi_handles[slot];
        *h = { &os, slot == PocketOS::State::ABI_APP_CAPACITY ? nullptr : os.state_->apps[slot].id };
    }

    return { sizeof( PocketOSApplicationAbi ), POCKETOS_APP_ABI_VERSION, h, &system_api, &service_api,
        &graphics_api, &io_api, &contract_api };
}
