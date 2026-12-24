//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - bridge
//

// Includes
#include "pocketos/internal.h"
namespace pocketos {
static void value_text( const PocketOSValue& v, char* out, size_t n ) {
    switch ( v.type ) {
    case PocketOSValueType::Bool:
        snprintf( out, n, "%s", v.b ? "true" : "false" );
        break;
    case PocketOSValueType::Int:
        snprintf( out, n, "%ld", (long)v.i );
        break;
    case PocketOSValueType::Float:
        snprintf( out, n, "%.3f", v.f );
        break;
    case PocketOSValueType::String:
        snprintf( out, n, "%s", v.s );
        break;
    default:
        snprintf( out, n, "-" );
        break;
    }
}

size_t registry_count( const PocketOS& os ) {
    const auto* s = os.state_;
    return s->core_registry.size() + s->driver_registry.size() + s->service_registry.size() +
        s->app_registry.size();
}

bool registry_read( const PocketOS& os, size_t i, PocketOSRegistryRow& out ) {
    const auto* s = os.state_;
    const RegistryEntry* e = nullptr;
    auto layer = PocketOSRegistryLayer::Core;

    if ( i < s->core_registry.size() )
        e = s->core_registry.nth( i );
    else {
        i -= s->core_registry.size();
        layer = PocketOSRegistryLayer::Drivers;

        if ( i < s->driver_registry.size() )
            e = s->driver_registry.nth( i );
        else {
            i -= s->driver_registry.size();
            layer = PocketOSRegistryLayer::Services;

            if ( i < s->service_registry.size() )
                e = s->service_registry.nth( i );
            else {
                i -= s->service_registry.size();
                layer = PocketOSRegistryLayer::Apps;
                e = s->app_registry.nth( i );
            }
        }
    }

    out = {};
    if ( !e ) return false;
    out.layer = layer;
    str_copy( out.path, sizeof( out.path ), e->path );
    out.value = e->value;
    out.changed_ms = e->changed_ms;
    return true;
}

// Backwards-compatible service view, generated on read instead of writing
// 21 mirror keys into the registry every 50 ms.
bool registry_projection( const PocketOS& os, const char* key, PocketOSValue& out ) {
    if ( str_eq( key, "count" ) ) {
        out = PocketOSValue::integer( static_cast<int>( registry_count( os ) ) );
        return true;
    }

    if ( str_eq( key, "view_start" ) ) {
        out = PocketOSValue::integer( os.state_->registry_view_start );
        return true;
    }

    if ( !key || strlen( key ) < 5 || key[0] != 'r' || key[1] != 'o' || key[2] != 'w' || key[3] < '0' ||
        key[3] > '6' || key[4] != '_' )
        return false;

    const char* field = key + 5;
    PocketOSRegistryRow r{};
    const size_t count = registry_count( os );
    const int start =
        clamp_int( os.state_->registry_view_start, 0, count ? static_cast<int>( count - 1 ) : 0 );
    const bool found = registry_read( os, static_cast<size_t>( start ) + ( key[3] - '0' ), r );
    const char* groups[] = { "CORE", "DRIVERS", "SERVICES", "APPS" };

    if ( str_eq( field, "group" ) )
        out = PocketOSValue::string( found ? groups[static_cast<unsigned>( r.layer )] : "" );
    else if ( str_eq( field, "path" ) )
        out = PocketOSValue::string( found ? r.path : "" );
    else if ( str_eq( field, "value" ) ) {
        char text[40] = {};
        if ( found ) value_text( r.value, text, sizeof( text ) );
        out = PocketOSValue::string( text );
    } else
        return false;

    return true;
}

void publish_registry_metadata( PocketOS& os ) {
    auto* s = S( &os );
    if ( s->app_metadata_published ) return;
    s->app_metadata_published = true;

    const uint32_t now = os.clock_millis();
    s->service_registry.set( "/SYSINFO/version", PocketOSValue::string( pocket_os_version() ), now );
    s->service_registry.set( "/IDENTITY/address", PocketOSValue::string( POCKETOS_IDENTITY_ADDRESS ), now );
    s->service_registry.set( "/IDENTITY/owner", PocketOSValue::string( POCKETOS_IDENTITY_OWNER ), now );
    s->service_registry.set(
        "/APPMGR/count", PocketOSValue::integer( static_cast<int>( s->app_count ) ), now );

    for ( size_t i = 0; i < s->app_count; ++i ) {
        char p[64];
        const auto& app = s->apps[i];

        snprintf( p, sizeof( p ), "/APPMGR/item%u_id", (unsigned)i );
        s->service_registry.set( p, PocketOSValue::string( app.id ), now );
        snprintf( p, sizeof( p ), "/APPMGR/item%u_name", (unsigned)i );
        s->service_registry.set(
            p, PocketOSValue::string( app.manifest.display_name ? app.manifest.display_name : app.id ), now );
        snprintf( p, sizeof( p ), "/APPMGR/item%u_desc", (unsigned)i );
        s->service_registry.set( p, PocketOSValue::string( app.description ), now );
        snprintf( p, sizeof( p ), "/APPMGR/item%u_accent", (unsigned)i );
        s->service_registry.set( p, PocketOSValue::integer( app.accent ), now );
    }
}

void publish_core_bridge( PocketOS& os ) {
    auto* s = S( &os );
    uint32_t now = os.clock_millis();
    const uint64_t rejected = uint64_t( s->registry_invalid_writes ) + s->core_registry.rejected_writes() +
        s->driver_registry.rejected_writes() + s->service_registry.rejected_writes() +
        s->app_registry.rejected_writes();

    s->service_registry.set( "/SYSINFO/registry_rejected",
        PocketOSValue::integer( static_cast<int32_t>( rejected > INT32_MAX ? INT32_MAX : rejected ) ), now );
    s->service_registry.set( "/SYSINFO/fps", PocketOSValue::real( s->fps ), now );
    s->service_registry.set( "/SYSINFO/draw_us", PocketOSValue::integer( (int)s->draw_us ), now );
    s->service_registry.set( "/SYSINFO/loop_us", PocketOSValue::integer( (int)s->loop_us ), now );
    s->service_registry.set( "/SYSINFO/blit_us", PocketOSValue::integer( (int)s->hw.video_blit_us ), now );
    s->service_registry.set(
        "/SYSINFO/video_bytes", PocketOSValue::integer( (int)s->hw.video_bytes_last ), now );
    s->service_registry.set( "/SYSINFO/uptime_ms", PocketOSValue::integer( (int)now ), now );
    s->service_registry.set( "/SYSINFO/driver_count", PocketOSValue::integer( (int)s->driver_count ), now );
    s->service_registry.set( "/SYSINFO/service_count", PocketOSValue::integer( (int)s->service_count ), now );
    s->service_registry.set( "/SYSINFO/app_count", PocketOSValue::integer( (int)s->app_count ), now );
    s->service_registry.set( "/SYSINFO/target_fps", PocketOSValue::integer( s->target_fps ), now );
    s->service_registry.set( "/SYSINFO/core_mode", PocketOSValue::integer( (int)s->core_mode ), now );
    s->service_registry.set( "/SYSINFO/cpu_mhz", PocketOSValue::integer( (int)s->hw.cpu_mhz ), now );
    s->service_registry.set( "/SYSINFO/cpu_cores", PocketOSValue::integer( (int)s->hw.cpu_cores ), now );
    s->service_registry.set( "/SYSINFO/cpu_load_pct", PocketOSValue::real( s->hw.cpu_load_percent ), now );
    s->service_registry.set( "/SYSINFO/animations", PocketOSValue::boolean( s->animations ), now );
    s->service_registry.set(
        "/SYSINFO/state_bytes", PocketOSValue::integer( (int)sizeof( PocketOS::State ) ), now );
    s->service_registry.set(
        "/SYSINFO/state_capacity", PocketOSValue::integer( (int)PocketOS::STATE_STORAGE_BYTES ), now );
    s->service_registry.set(
        "/SYSINFO/heap_total_bytes", PocketOSValue::integer( s->hw.heap_total_bytes ), now );
    s->service_registry.set(
        "/SYSINFO/heap_free_bytes", PocketOSValue::integer( s->hw.heap_free_bytes ), now );
    s->service_registry.set( "/SYSINFO/framebuffer_bytes",
        PocketOSValue::integer( s->graphics.ready() ? s->graphics.width() * s->graphics.height() * 2 : 0 ),
        now );

    const int budget_us = 1000000 / clamp_int( s->target_fps, 10, 60 );
    const float workload = clamp_float( s->loop_us * 100.0f / budget_us, 0.0f, 100.0f );

    s->hw.cpu_load_percent = workload;
    s->service_registry.set( "/SYSINFO/workload_pct", PocketOSValue::real( workload ), now );
    s->service_registry.set( "/SYSINFO/current_app",
        PocketOSValue::string( s->app_count ? s->apps[s->current_app].id : "HEADLESS" ), now );
    publish_registry_metadata( os );
#if POCKET_OS_APP_HARDWARE || POCKET_OS_SERVICE_NETWORK
    if ( s->peripherals.invoke &&
        ( !s->last_hardware_registry_ms || now - s->last_hardware_registry_ms >= 250 ) ) {
        s->last_hardware_registry_ms = now;
        namespace hw = pocketos_peripheral;

        hw::Snapshot snapshot{};
        const auto result = hw::dispatch( s->peripherals, hw::read( hw::Op::Snapshot, snapshot ), true );
        const bool ready = result.status == hw::Status::Ok;
#if POCKET_OS_APP_HARDWARE
        s->service_registry.set( "/HARDWARE/ready", PocketOSValue::boolean( ready ), now );
        s->service_registry.set( "/HARDWARE/available_mask",
            PocketOSValue::integer( ready ? static_cast<int>( snapshot.available ) : 0 ), now );
        s->service_registry.set( "/HARDWARE/ready_mask",
            PocketOSValue::integer( ready ? static_cast<int>( snapshot.ready ) : 0 ), now );
        s->service_registry.set( "/HARDWARE/busy_mask",
            PocketOSValue::integer( ready ? static_cast<int>( snapshot.busy ) : 0 ), now );
#endif
#if POCKET_OS_SERVICE_NETWORK
        // Reuse the existing bounded native snapshot (no new transport request).
        // An unsupported/failed provider is unknown, not a confirmed disconnect.
        const bool known = ready && ( snapshot.available & hw::Wifi ) && ( snapshot.ready & hw::Wifi ) &&
            ( snapshot.wifi_online == 0 || snapshot.wifi_online == 1 );
        const bool connected = known && snapshot.wifi_online == 1;
        s->service_registry.set( "/NETWORK/connection_known", PocketOSValue::boolean( known ), now );
        s->service_registry.set( "/NETWORK/connected", PocketOSValue::boolean( connected ), now );
        s->service_registry.set(
            "/NETWORK/ip_address", PocketOSValue::string( connected ? snapshot.ip : "" ), now );
#endif
    }
#endif
}
}
