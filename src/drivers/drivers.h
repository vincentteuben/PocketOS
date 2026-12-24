//
//  ####  ####  ##### #   # ##### ####   ####
//  #   # #   #   #   #   # #     #   # #
//  #   # ####    #   #   # ####  ####   ###
//  #   # #  #    #    # #  #     #  #      #
//  ####  #   # #####   #   ##### #   # ####
//
//  PocketOS - drivers
//

#pragma once

// Includes
#include <stdint.h>

#include "pocketos/pocket_os.h"

// ============================================================================
// PocketOS driver contract
// ============================================================================
// Drivers are the only PocketOS layer that translates the platform ABI into
// named device state. They publish /<id>/<key> into the driver registry and
// contain no UI. The registry itself supplies the driver-layer namespace.
//
//     hardware / simulator
//              |
//              v
//     +------------------+     DriverContext::push()
//     | PocketOSPlatform | ------------------------------+
//     +------------------+                               |
//              |                                         v
//              +-> driver init/update -> driver registry: /<id>/<key>
//
// VIDEO is special only at presentation time: Core owns RGB565 rasterization,
// while VIDEO forwards damaged regions through the platform blit. A platform
// may then convert those pixels to its declared 1BPP, 2BPP or RGB888 format.
// The CONSOLE exposes generic `driver list` and `driver status <id>` inspection;
// controls remain service-owned so commands never write hardware registries
// except through the corresponding service.
//
// SENSORS publishes raw IMU values as ax/ay/az in g and gx/gy/gz in degrees
// per second. SENSORS also publishes RTC and power-controller values; semantic
// interpretation remains the responsibility of services. INPUT supports two
// legacy left/right counters and a generic 32-button counter array.
// ============================================================================

namespace pocketos {

// Capability-limited view passed to a driver. It can publish only into its own
// driver path, inspect its prior values, and access the target-neutral ABI.
class DriverContext {
public:

    DriverContext( PocketOS* os, const char* id ) : os_( os ), id_( id ) {}

    void push( const char* key, const PocketOSValue& value );
    bool own_bool( const char* key, bool fallback = false ) const;
    int own_int( const char* key, int fallback = 0 ) const;
    const char* own_string( const char* key, const char* fallback = "" ) const;
    PocketOSPlatformState& hw();
    PocketOSPlatform& platform();

    PocketOS* os() { return os_; }

private:
    PocketOS* os_ = nullptr;
    const char* id_ = nullptr;
};

using DriverInitFn = bool ( * )( DriverContext& );
using DriverUpdateFn = void ( * )( DriverContext& );

// Core schedules these descriptors; registration attaches the matching icon.
struct DriverDescriptor {
    char id[9] = {};
    const char* description = nullptr;
    PocketOSImage icon = {};
    DriverInitFn init = nullptr;
    DriverUpdateFn update = nullptr;
    uint16_t period_ms = 100;
    uint32_t last_ms = 0;
};

bool driver_video_init( DriverContext& context );
void driver_video_update( DriverContext& context );
bool driver_video_present( PocketOS& os );
void driver_video_frame_complete( PocketOS& os, uint32_t now_ms, bool presented = true );

bool driver_audio_init( DriverContext& context );
void driver_audio_update( DriverContext& context );
bool driver_input_init( DriverContext& context );
void driver_input_update( DriverContext& context );
bool driver_sensors_init( DriverContext& context );
void driver_sensors_update( DriverContext& context );
bool driver_storage_init( DriverContext& context );
void driver_storage_update( DriverContext& context );
bool driver_network_init( DriverContext& context );
void driver_network_update( DriverContext& context );
bool driver_serial_init( DriverContext& context );
void driver_serial_update( DriverContext& context );

} // namespace pocketos
