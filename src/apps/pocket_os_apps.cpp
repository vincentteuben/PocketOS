//
//   ###  ####  ####   ####
//  #   # #   # #   # #
//  ##### ####  ####   ###
//  #   # #     #         #
//  #   # #     #     ####
//
//  PocketOS - apps - pocket os apps
//

// Includes
#include "apps/app_support.h"
#include "apps/air/runtime.h"
#include "apps/alarm/runtime.h"
#include "apps/animation/runtime.h"
#include "apps/app_manager/runtime.h"
#include "apps/app_store/runtime.h"
#include "apps/audio/runtime.h"
#include "apps/console/runtime.h"
#include "apps/core/runtime.h"
#include "apps/domotica/runtime.h"
#include "apps/event_rx/runtime.h"
#include "apps/event_tx/runtime.h"
#include "apps/flappy/runtime.h"
#include "apps/fenix/runtime.h"
#include "apps/fountain/runtime.h"
#include "apps/fullscreen/runtime.h"
#include "apps/groveguard/runtime.h"
#include "apps/gyroaccel/runtime.h"
#include "apps/hardware/runtime.h"
#include "apps/hello_world/runtime.h"
#include "apps/input/runtime.h"
#include "apps/launcher/runtime.h"
#include "apps/level/runtime.h"
#include "apps/log/runtime.h"
#include "apps/orientation/runtime.h"
#include "apps/performance/runtime.h"
#include "apps/pocket_cube/runtime.h"
#include "apps/power/runtime.h"
#include "apps/ram/runtime.h"
#include "apps/registry/runtime.h"
#include "apps/riddim/runtime.h"
#include "apps/spectacle/runtime.h"
#include "apps/storage/runtime.h"
#include "apps/system/runtime.h"
#include "apps/theme/runtime.h"
#include "apps/time/runtime.h"
#include "apps/text/runtime.h"
#include "apps/todo/runtime.h"
#include "apps/video/runtime.h"

// The target-selected catalogue owns descriptors, not application implementations.
namespace {

[[maybe_unused]] bool app_id_is( const char* left, const char* right ) {
    if ( !left || !right ) return false;

    while ( *left && *right && *left == *right ) {
        ++left;
        ++right;
    }

    return *left == *right;
}

[[maybe_unused]] void apply_manifest( PocketOSApp& app ) {
    const char* display_name = app.id;

    if ( app_id_is( app.id, "APPSTORE" ) )
        display_name = "Store";
    else if ( app_id_is( app.id, "FULLSCREEN" ) )
        display_name = "Full Screen";
    else if ( app_id_is( app.id, "GYROACCEL" ) )
        display_name = "Gyro + Accel";
    else if ( app_id_is( app.id, "EVENTTX" ) )
        display_name = "Event Sender";
    else if ( app_id_is( app.id, "EVENTRX" ) )
        display_name = "Event Receiver";
    else if ( app_id_is( app.id, "TEXT" ) )
        display_name = "Text";
    else if ( app_id_is( app.id, "TODO" ) )
        display_name = "TODO";
    else if ( app_id_is( app.id, "POCKETCUBE" ) )
        display_name = "PocketCube";
    else if ( app_id_is( app.id, "GROVEGUARD" ) )
        display_name = "Groveguard";
    else if ( app_id_is( app.id, "SYSTEM" ) )
        display_name = "System";
    else if ( app_id_is( app.id, "HARDWARE" ) )
        display_name = "Hardware";
    else if ( app_id_is( app.id, "CONSOLE" ) )
        display_name = "Console";
    else if ( app_id_is( app.id, "SPECTACLE" ) )
        display_name = "Spectacle";

    uint32_t required = PocketOSCapabilityVideo;
    uint32_t optional = PocketOSCapabilityTouch | PocketOSCapabilityButtons;

    if ( app_id_is( app.id, "AUDIO" ) || app_id_is( app.id, "RIDDIM" ) )
        required |= PocketOSCapabilityAudioOut;

    if ( app_id_is( app.id, "TEXT" ) ) required |= PocketOSCapabilityStorage;
    if ( app_id_is( app.id, "STORAGE" ) ) required |= PocketOSCapabilityStorage;

    if ( app_id_is( app.id, "ALARM" ) ) {
        display_name = "Alarm";
        required |= PocketOSCapabilityRTC | PocketOSCapabilityAudioOut | PocketOSCapabilityStorage;
    }

    if ( app_id_is( app.id, "TIME" ) ) {
        display_name = "Time";
        required |= PocketOSCapabilityRTC;
    }

    if ( app_id_is( app.id, "LEVEL" ) || app_id_is( app.id, "GYROACCEL" ) ||
        app_id_is( app.id, "ORIENTATION" ) )
        required |= PocketOSCapabilityOrientation;

    if ( app_id_is( app.id, "POWER" ) ) required |= PocketOSCapabilityPower;

    if ( app_id_is( app.id, "AIR" ) || app_id_is( app.id, "DOMOTICA" ) )
        required |= PocketOSCapabilityNetwork;

    if ( app_id_is( app.id, "APPSTORE" ) ) required |= PocketOSCapabilityNetwork | PocketOSCapabilityStorage;
    if ( app_id_is( app.id, "TODO" ) || app_id_is( app.id, "RIDDIM" ) ) required |= PocketOSCapabilityStorage;
    if ( app_id_is( app.id, "POCKETCUBE" ) ) optional |= PocketOSCapabilityStorage;
    if ( app_id_is( app.id, "CONSOLE" ) ) optional |= PocketOSCapabilitySerial;
    app.manifest = { display_name, POCKETOS_VERSION, POCKETOS_VERSION, required, optional };
}

} // namespace

#if POCKET_OS_HAS_APPS
PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp APPS[] = {
#if POCKET_OS_APP_LAUNCHER
        pocket_os_launcher_app(),
#endif
#if POCKET_OS_APP_HARDWARE
        pocket_os_hardware_app(),
#endif
#if POCKET_OS_APP_SPECTACLE
        pocket_os_spectacle_app(),
#endif
#if POCKET_OS_APP_GROVEGUARD
        pocket_os_groveguard_app(),
#endif
#if POCKET_OS_APP_CORE
        pocket_os_core_app(),
#endif
#if POCKET_OS_APP_VIDEO
        pocket_os_video_app(),
#endif
#if POCKET_OS_APP_INPUT
        pocket_os_input_app(),
#endif
#if POCKET_OS_APP_AUDIO
        pocket_os_audio_app(),
#endif
#if POCKET_OS_APP_RIDDIM
        pocket_os_riddim_app(),
#endif
#if POCKET_OS_APP_STORAGE
        pocket_os_storage_app(),
#endif
#if POCKET_OS_APP_ALARM
        pocket_os_alarm_app(),
#endif
#if POCKET_OS_APP_TIME
        pocket_os_time_app(),
#endif
#if POCKET_OS_APP_LEVEL
        pocket_os_level_app(),
#endif
#if POCKET_OS_APP_GYROACCEL
        pocket_os_gyroaccel_app(),
#endif
#if POCKET_OS_APP_ORIENTATION
        pocket_os_orientation_app(),
#endif
#if POCKET_OS_APP_POWER
        pocket_os_power_app(),
#endif
#if POCKET_OS_APP_AIR
        pocket_os_air_app(),
#endif
#if POCKET_OS_APP_PERF
        pocket_os_performance_app(),
#endif
#if POCKET_OS_APP_REGISTRY
        pocket_os_registry_app(),
#endif
#if POCKET_OS_APP_LOG
        pocket_os_log_app(),
#endif
#if POCKET_OS_APP_APPMGR
        pocket_os_app_manager_app(),
#endif
#if POCKET_OS_APP_THEME
        pocket_os_theme_app(),
#endif
#if POCKET_OS_APP_ANIMATION
        pocket_os_animation_app(),
#endif
#if POCKET_OS_APP_FOUNTAIN
        pocket_os_fountain_app(),
#endif
#if POCKET_OS_APP_CONSOLE
        pocket_os_console_app(),
#endif
#if POCKET_OS_APP_HELLO
        pocket_os_hello_world_app(),
#endif
#if POCKET_OS_APP_RAM
        pocket_os_ram_app(),
#endif
#if POCKET_OS_APP_FULLSCREEN
        pocket_os_fullscreen_app(),
#endif
#if POCKET_OS_APP_DOMOTICA
        pocket_os_domotica_app(),
#endif
#if POCKET_OS_APP_APPSTORE
        pocket_os_app_store_app(),
#endif
#if POCKET_OS_APP_FLAPPY
        pocket_os_flappy_app(),
#endif
#if POCKET_OS_APP_POCKETCUBE
        pocket_os_pocket_cube_app(),
#endif
#if POCKET_OS_APP_FENIX
        pocket_os_fenix_app(),
#endif
#if POCKET_OS_APP_TODO
        pocket_os_todo_app(),
#endif
#if POCKET_OS_APP_TEXT
        pocket_os_text_app(),
#endif
#if POCKET_OS_APP_EVENTTX
        pocket_os_event_tx_app(),
#endif
#if POCKET_OS_APP_EVENTRX
        pocket_os_event_rx_app(),
#endif
#if POCKET_OS_APP_SYSTEM
        pocket_os_system_app(),
#endif
    };
    count = sizeof( APPS ) / sizeof( APPS[0] );

    // Stable app identity, independent of catalogue order and theme.
    static constexpr struct {
        const char* id;
        uint16_t color;
    } palette[] = {
        { "SPECTACLE", 0x7a98 },
        { "GROVEGUARD", 0x342a },
        { "CORE", 0x532f },
        { "SYSTEM", 0x2cbd },
        { "VIDEO", 0x23d9 },
        { "INPUT", 0x0473 },
        { "AUDIO", 0xdbc6 },
        { "RIDDIM", 0xba32 },
        { "STORAGE", 0x5336 },
        { "ALARM", 0xda8a },
        { "TIME", 0x3bf7 },
        { "LEVEL", 0x53e8 },
        { "GYROACCEL", 0x7395 },
        { "ORIENTATION", 0x3bf2 },
        { "POWER", 0xa3c4 },
        { "AIR", 0x33f5 },
        { "PERF", 0x2470 },
        { "REGISTRY", 0x7329 },
        { "LOG", 0x82ee },
        { "APPMGR", 0x4b75 },
        { "THEME", 0x9ab3 },
        { "ANIMATION", 0xbaee },
        { "FOUNTAIN", 0x3455 },
        { "CONSOLE", 0x31c8 },
        { "HELLO", 0x53f3 },
        { "RAM", 0x6352 },
        { "FULLSCREEN", 0x42ee },
        { "DOMOTICA", 0xa366 },
        { "APPSTORE", 0x2cbd },
        { "FLAPPY", 0x6c47 },
        { "POCKETCUBE", 0xc327 },
        { "TODO", 0x35DF },
        { "EVENTTX", 0x8ab0 },
        { "EVENTRX", 0x5b74 },
    };

    for ( size_t i = 0; i < count; ++i ) {
        apply_manifest( APPS[i] );
        for ( const auto& entry : palette )
            if ( strcmp( APPS[i].id, entry.id ) == 0 ) {
                APPS[i].accent = entry.color;
                break;
            }
    }
    return APPS;
}
#else
PocketOSApp* pocket_os_default_apps( size_t& count ) {
    count = 0;
    return nullptr;
}
#endif
