//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services
//

#pragma once

// Includes
#include "pocketos/pocket_os.h"

// ============================================================================
// PocketOS service contract
// ============================================================================
// Services turn device-shaped driver facts into stable application semantics.
// A service reads the driver registry through ServiceContext and publishes to
// the service registry. Both use /<id>/<key>; their separate registries provide
// the layer namespace. Applications therefore never depend on hardware layout.
//
//     driver registry          service registry
//       /<id>/<key>              /<id>/<key>
//            |                        ^
//            v                        |
//     +----------------+ normalize +--+-------------+
//     | ServiceContext | --------> | AppContext/app |
//     +----------------+           +----------------+
//
// Writes from applications also enter through ServiceContext, allowing a
// service to validate and route controls such as brightness or theme changes.
// The CONSOLE follows the same route. It provides generic service inspection and
// focused commands for stable public semantics (video, input, audio, theme,
// network, storage, power, date/time, orientation and logging), plus generic
// `service set` access for newly compiled public service controls.
//
// ORIENT mirrors ax/ay/az/gx/gy/gz for diagnostic applications and publishes
// roll, pitch, portrait/landscape booleans, rotation (0/90/180/270), a coarse
// mode string and a detailed direction string. Writing locked freezes only the
// classified orientation; live angles and raw values continue.
// ============================================================================

namespace pocketos {

// Capability-limited view passed to a service. Driver access is explicit;
// service output is automatically scoped to this service's ID.
class ServiceContext {
public:

    ServiceContext( PocketOS* os, const char* id ) : os_( os ), id_( id ) {}

    bool driver_bool( const char* driver, const char* key, bool fallback = false ) const;
    int driver_int( const char* driver, const char* key, int fallback = 0 ) const;
    float driver_float( const char* driver, const char* key, float fallback = 0.0f ) const;
    const char* driver_string( const char* driver, const char* key, const char* fallback = "" ) const;
    void driver_push( const char* driver, const char* key, const PocketOSValue& value );
    void push( const char* key, const PocketOSValue& value );
    PocketOSPlatformState& hw();
    PocketOSPlatform& platform();

    PocketOS* os() { return os_; }

private:
    PocketOS* os_ = nullptr;
    const char* id_ = nullptr;
};

using ServiceInitFn = bool ( * )( ServiceContext& );
using ServiceUpdateFn = void ( * )( ServiceContext& );

// Core schedules these descriptors; registration attaches the matching icon.
struct ServiceDescriptor {
    char id[9] = {};
    const char* description = nullptr;
    PocketOSImage icon = {};
    ServiceInitFn init = nullptr;
    ServiceUpdateFn update = nullptr;
    uint16_t period_ms = 100;
    uint32_t last_ms = 0;
};

bool service_video_init( ServiceContext& context );
void service_video_update( ServiceContext& context );
bool service_datetime_init( ServiceContext& context );
void service_datetime_update( ServiceContext& context );
bool service_orientation_init( ServiceContext& context );
void service_orientation_update( ServiceContext& context );
bool service_power_init( ServiceContext& context );
void service_power_update( ServiceContext& context );
bool service_storage_init( ServiceContext& context );
void service_storage_update( ServiceContext& context );
bool service_network_init( ServiceContext& context );
void service_network_update( ServiceContext& context );
bool service_audio_init( ServiceContext& context );
void service_audio_update( ServiceContext& context );
bool service_theme_init( ServiceContext& context );
void service_theme_update( ServiceContext& context );
bool service_logging_init( ServiceContext& context );
void service_logging_update( ServiceContext& context );
bool service_input_init( ServiceContext& context );
void service_input_update( ServiceContext& context );

} // namespace pocketos
