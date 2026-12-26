//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - settings
//

#pragma once

// ============================================================================
// PocketOS target configuration bridge
// ============================================================================
// Every build target contributes exactly one pocket_os_settings.h through its
// include path.  Core, drivers, services and apps consume only these feature
// switches; they never need to know which concrete platform is selected.
// ============================================================================

// Public semantic capability bits. Target settings may compose these into
// POCKET_OS_TARGET_CAPABILITIES without depending on a concrete device model.
#define POCKETOS_CAP_VIDEO       (1u << 0)
#define POCKETOS_CAP_TOUCH       (1u << 1)
#define POCKETOS_CAP_BUTTONS     (1u << 2)
#define POCKETOS_CAP_AUDIO_OUT   (1u << 3)
#define POCKETOS_CAP_AUDIO_IN    (1u << 4)
#define POCKETOS_CAP_ORIENTATION (1u << 5)
#define POCKETOS_CAP_RTC         (1u << 6)
#define POCKETOS_CAP_POWER       (1u << 7)
#define POCKETOS_CAP_STORAGE     (1u << 8)
#define POCKETOS_CAP_NETWORK     (1u << 9)
#define POCKETOS_CAP_SERIAL      (1u << 10)

// Includes
#include "pocket_os_settings.h"
#ifndef POCKET_OS_TARGET_NAME
#define POCKET_OS_TARGET_NAME "unknown"
#endif

// A target may place large zero-initialized graphics caches in external RAM.
#ifndef POCKETOS_LARGE_BSS
#define POCKETOS_LARGE_BSS
#endif

// Launcher icon mask cache: desktop targets may opt into one mask per tile.
#ifndef POCKETOS_LAUNCHER_ICON_CACHE_SLOTS
#define POCKETOS_LAUNCHER_ICON_CACHE_SLOTS 1
#endif
#if POCKETOS_LAUNCHER_ICON_CACHE_SLOTS < 1 || POCKETOS_LAUNCHER_ICON_CACHE_SLOTS > 12
#error "POCKETOS_LAUNCHER_ICON_CACHE_SLOTS must be 1..12"
#endif

// Shell / Silk --------------------------------------------------------------
#ifndef POCKETOS_TITLE_BAR_ON
#define POCKETOS_TITLE_BAR_ON 1
#endif
#ifndef POCKETOS_SILK_ENABLED
#define POCKETOS_SILK_ENABLED 1
#endif
#ifndef POCKETOS_SILK_PRESS_SCALE_PERCENT
#define POCKETOS_SILK_PRESS_SCALE_PERCENT 104
#endif
#ifndef POCKETOS_SILK_SCROLL_FRICTION
#define POCKETOS_SILK_SCROLL_FRICTION 88
#endif
#ifndef POCKETOS_SILK_RUBBER_BAND
#define POCKETOS_SILK_RUBBER_BAND 1
#endif
#ifndef POCKETOS_ORIENTATION_SWAP_AXES
#define POCKETOS_ORIENTATION_SWAP_AXES 0
#endif
#ifndef POCKETOS_DEFAULT_ORIENTATION
#define POCKETOS_DEFAULT_ORIENTATION 0
#endif

#if POCKETOS_DEFAULT_ORIENTATION != 0 && POCKETOS_DEFAULT_ORIENTATION != 90 &&                               \
    POCKETOS_DEFAULT_ORIENTATION != 180 && POCKETOS_DEFAULT_ORIENTATION != 270
#error "POCKETOS_DEFAULT_ORIENTATION must be 0, 90, 180, or 270"
#endif

// Network/application distribution. Targets override these in their local
// pocket_os_settings.h; credentials never live in Core source.
#ifndef POCKETOS_WIFI_ESSID
#define POCKETOS_WIFI_ESSID ""
#endif
#ifndef POCKETOS_WIFI_PASSWORD
#define POCKETOS_WIFI_PASSWORD ""
#endif
#ifndef POCKETOS_APP_SERVER_URL
#define POCKETOS_APP_SERVER_URL "http://pocketos-apps:8080"
#endif
#ifndef POCKETOS_IDENTITY_OWNER
#define POCKETOS_IDENTITY_OWNER "unclaimed"
#endif
#ifndef POCKETOS_IDENTITY_ADDRESS
#define POCKETOS_IDENTITY_ADDRESS POCKET_OS_TARGET_NAME "-0001"
#endif
// Configure endpoints per deployment; do not commit credentials.
#ifndef POCKETOS_DOMOTICA_OFF_URL
#define POCKETOS_DOMOTICA_OFF_URL ""
#endif
#ifndef POCKETOS_DOMOTICA_FULL_URL
#define POCKETOS_DOMOTICA_FULL_URL ""
#endif
#ifndef POCKETOS_DOMOTICA_COZY_URL
#define POCKETOS_DOMOTICA_COZY_URL ""
#endif
#ifndef POCKETOS_DOMOTICA_PAUPER_URL
#define POCKETOS_DOMOTICA_PAUPER_URL ""
#endif

// Drivers --------------------------------------------------------------------
#ifndef POCKET_OS_DRIVER_VIDEO
#define POCKET_OS_DRIVER_VIDEO 0
#endif
#ifndef POCKET_OS_DRIVER_AUDIO
#define POCKET_OS_DRIVER_AUDIO 0
#endif
#ifndef POCKET_OS_DRIVER_INPUT
#define POCKET_OS_DRIVER_INPUT 0
#endif
#ifndef POCKET_OS_DRIVER_SENSORS
#define POCKET_OS_DRIVER_SENSORS 0
#endif
#ifndef POCKET_OS_DRIVER_STORAGE
#define POCKET_OS_DRIVER_STORAGE 0
#endif
#ifndef POCKET_OS_DRIVER_NETWORK
#define POCKET_OS_DRIVER_NETWORK 0
#endif
#ifndef POCKET_OS_DRIVER_SERIAL
#define POCKET_OS_DRIVER_SERIAL 0
#endif

// A target can override this when a driver exposes only part of a device's
// semantics (for example output-only audio or buttons without touch).
#ifndef POCKET_OS_TARGET_CAPABILITIES
#define POCKET_OS_TARGET_CAPABILITIES ( \
    (POCKET_OS_DRIVER_VIDEO ? POCKETOS_CAP_VIDEO : 0u) | \
    (POCKET_OS_DRIVER_INPUT ? (POCKETOS_CAP_TOUCH | POCKETOS_CAP_BUTTONS) : 0u) | \
    (POCKET_OS_DRIVER_AUDIO ? (POCKETOS_CAP_AUDIO_OUT | POCKETOS_CAP_AUDIO_IN) : 0u) | \
    (POCKET_OS_DRIVER_SENSORS ? POCKETOS_CAP_ORIENTATION : 0u) | \
    (POCKET_OS_SERVICE_DATETIME ? POCKETOS_CAP_RTC : 0u) | \
    (POCKET_OS_SERVICE_POWER ? POCKETOS_CAP_POWER : 0u) | \
    (POCKET_OS_DRIVER_STORAGE ? POCKETOS_CAP_STORAGE : 0u) | \
    (POCKET_OS_DRIVER_NETWORK ? POCKETOS_CAP_NETWORK : 0u) | \
    (POCKET_OS_DRIVER_SERIAL ? POCKETOS_CAP_SERIAL : 0u))
#endif

// Services -------------------------------------------------------------------
#ifndef POCKET_OS_SERVICE_VIDEO
#define POCKET_OS_SERVICE_VIDEO 0
#endif
#ifndef POCKET_OS_SERVICE_DATETIME
#define POCKET_OS_SERVICE_DATETIME 0
#endif
#ifndef POCKET_OS_SERVICE_ORIENTATION
#define POCKET_OS_SERVICE_ORIENTATION 0
#endif
#ifndef POCKET_OS_SERVICE_POWER
#define POCKET_OS_SERVICE_POWER 0
#endif
#ifndef POCKET_OS_SERVICE_STORAGE
#define POCKET_OS_SERVICE_STORAGE 0
#endif
#ifndef POCKET_OS_SERVICE_NETWORK
#define POCKET_OS_SERVICE_NETWORK 0
#endif
#ifndef POCKET_OS_SERVICE_AUDIO
#define POCKET_OS_SERVICE_AUDIO 0
#endif
#ifndef POCKET_OS_SERVICE_THEME
#define POCKET_OS_SERVICE_THEME 0
#endif
#ifndef POCKET_OS_SERVICE_LOGGING
#define POCKET_OS_SERVICE_LOGGING 0
#endif
#ifndef POCKET_OS_SERVICE_INPUT
#define POCKET_OS_SERVICE_INPUT 0
#endif

// Default applications -------------------------------------------------------
// Screenshot, kiosk and other focused targets can set every app to 0 except the single app
// it wants to render.  The app ABI and the large default-app source file do not
// need to change.
#ifndef POCKET_OS_APP_LAUNCHER
#define POCKET_OS_APP_LAUNCHER 0
#endif
#ifndef POCKET_OS_APP_VIDEO
#define POCKET_OS_APP_VIDEO 0
#endif
#ifndef POCKET_OS_APP_ALARM
#define POCKET_OS_APP_ALARM 0
#endif
#ifndef POCKET_OS_APP_TIME
#define POCKET_OS_APP_TIME 0
#endif
#ifndef POCKET_OS_APP_LEVEL
#define POCKET_OS_APP_LEVEL 0
#endif
#ifndef POCKET_OS_APP_GYROACCEL
#define POCKET_OS_APP_GYROACCEL 0
#endif
#ifndef POCKET_OS_APP_ORIENTATION
#define POCKET_OS_APP_ORIENTATION 0
#endif
#ifndef POCKET_OS_APP_POWER
#define POCKET_OS_APP_POWER 0
#endif
#ifndef POCKET_OS_APP_AIR
#define POCKET_OS_APP_AIR 0
#endif
#ifndef POCKET_OS_APP_PERF
#define POCKET_OS_APP_PERF 0
#endif
#ifndef POCKET_OS_APP_REGISTRY
#define POCKET_OS_APP_REGISTRY 0
#endif
#ifndef POCKET_OS_APP_LOG
#define POCKET_OS_APP_LOG 0
#endif
#ifndef POCKET_OS_APP_APPMGR
#define POCKET_OS_APP_APPMGR 0
#endif
#ifndef POCKET_OS_APP_THEME
#define POCKET_OS_APP_THEME 0
#endif
#ifndef POCKET_OS_APP_ANIMATION
#define POCKET_OS_APP_ANIMATION 0
#endif
#ifndef POCKET_OS_APP_FOUNTAIN
#define POCKET_OS_APP_FOUNTAIN 0
#endif
#ifndef POCKET_OS_APP_CONSOLE
#define POCKET_OS_APP_CONSOLE 0
#endif
#ifndef POCKET_OS_APP_HELLO
#define POCKET_OS_APP_HELLO 0
#endif
#ifndef POCKET_OS_APP_SYSTEM
#define POCKET_OS_APP_SYSTEM 0
#endif
#ifndef POCKET_OS_APP_CORE
#define POCKET_OS_APP_CORE 0
#endif
#ifndef POCKET_OS_APP_INPUT
#define POCKET_OS_APP_INPUT 0
#endif
#ifndef POCKET_OS_APP_AUDIO
#define POCKET_OS_APP_AUDIO 0
#endif
#ifndef POCKET_OS_APP_RIDDIM
#define POCKET_OS_APP_RIDDIM 0
#endif
#ifndef POCKET_OS_APP_STORAGE
#define POCKET_OS_APP_STORAGE 0
#endif
#ifndef POCKET_OS_APP_RAM
#define POCKET_OS_APP_RAM 0
#endif
#ifndef POCKET_OS_APP_FLAPPY
#define POCKET_OS_APP_FLAPPY 0
#endif
#ifndef POCKET_OS_APP_GROVEGUARD
#define POCKET_OS_APP_GROVEGUARD 0
#endif
#ifndef POCKET_OS_APP_DOMOTICA
#define POCKET_OS_APP_DOMOTICA 0
#endif
#ifndef POCKET_OS_APP_APPSTORE
#define POCKET_OS_APP_APPSTORE 0
#endif
#ifndef POCKET_OS_APP_FULLSCREEN
#define POCKET_OS_APP_FULLSCREEN 0
#endif
#ifndef POCKET_OS_APP_EVENTTX
#define POCKET_OS_APP_EVENTTX 0
#endif
#ifndef POCKET_OS_APP_EVENTRX
#define POCKET_OS_APP_EVENTRX 0
#endif

#ifndef POCKET_OS_APP_TEXT
#define POCKET_OS_APP_TEXT 0
#endif

#ifndef POCKET_OS_APP_TODO
#define POCKET_OS_APP_TODO 0
#endif
#ifndef POCKET_OS_APP_FENIX
#define POCKET_OS_APP_FENIX 0
#endif
// Full island scene is opt-in on profiles with sufficient graphics RAM.
#ifndef POCKET_OS_FENIX_ISLAND
#define POCKET_OS_FENIX_ISLAND 0
#endif

#ifndef POCKET_OS_APP_POCKETCUBE
#define POCKET_OS_APP_POCKETCUBE 0
#endif

#ifndef POCKET_OS_APP_SPECTACLE
#define POCKET_OS_APP_SPECTACLE 0
#endif

// PocketCube renders into a bounded application-owned surface and lets the
// Core graphics API scale it to the current display.
#ifndef POCKETCUBE_RENDER_WIDTH
#define POCKETCUBE_RENDER_WIDTH 92
#endif
#ifndef POCKETCUBE_RENDER_HEIGHT
#define POCKETCUBE_RENDER_HEIGHT 112
#endif
#ifndef POCKETCUBE_VIEW_DISTANCE
#define POCKETCUBE_VIEW_DISTANCE 28
#endif

#ifndef POCKET_OS_APP_HARDWARE
#define POCKET_OS_APP_HARDWARE 0
#endif

#define POCKET_OS_HAS_APPS (POCKET_OS_APP_SYSTEM || POCKET_OS_APP_HARDWARE || POCKET_OS_APP_LAUNCHER || POCKET_OS_APP_CORE || \
      POCKET_OS_APP_VIDEO || POCKET_OS_APP_INPUT || POCKET_OS_APP_AUDIO || \
      POCKET_OS_APP_STORAGE || POCKET_OS_APP_ALARM || POCKET_OS_APP_TIME || POCKET_OS_APP_LEVEL || \
      POCKET_OS_APP_GYROACCEL || POCKET_OS_APP_ORIENTATION || POCKET_OS_APP_POWER || \
      POCKET_OS_APP_AIR || POCKET_OS_APP_PERF || POCKET_OS_APP_REGISTRY || \
      POCKET_OS_APP_LOG || POCKET_OS_APP_APPMGR || POCKET_OS_APP_THEME || \
      POCKET_OS_APP_ANIMATION || POCKET_OS_APP_FOUNTAIN || \
      POCKET_OS_APP_CONSOLE || POCKET_OS_APP_HELLO || POCKET_OS_APP_RAM || \
      POCKET_OS_APP_FLAPPY || POCKET_OS_APP_GROVEGUARD || \
      POCKET_OS_APP_DOMOTICA || \
      POCKET_OS_APP_APPSTORE || POCKET_OS_APP_FULLSCREEN || \
      POCKET_OS_APP_EVENTTX || POCKET_OS_APP_EVENTRX || \
      POCKET_OS_APP_TEXT || POCKET_OS_APP_TODO || POCKET_OS_APP_FENIX || POCKET_OS_APP_POCKETCUBE || POCKET_OS_APP_SPECTACLE || POCKET_OS_APP_RIDDIM)

#if ( POCKET_OS_APP_DOMOTICA || POCKET_OS_APP_APPSTORE ) && !POCKET_OS_SERVICE_NETWORK
#error "DOMOTICA and APPSTORE require POCKET_OS_SERVICE_NETWORK"
#endif

#if POCKET_OS_APP_APPSTORE && !POCKET_OS_SERVICE_STORAGE
#error "APPSTORE requires POCKET_OS_SERVICE_STORAGE"
#endif

#if POCKET_OS_APP_TEXT && ( !POCKET_OS_SERVICE_STORAGE || !POCKET_OS_SERVICE_INPUT || !POCKET_OS_SERVICE_THEME )
#error "TEXT requires storage, input and theme services"
#endif

#if POCKET_OS_APP_TODO && !POCKET_OS_SERVICE_STORAGE
#error "TODO requires POCKET_OS_SERVICE_STORAGE"
#endif

#if POCKET_OS_APP_VIDEO && !POCKET_OS_SERVICE_VIDEO
#error "POCKET_OS_APP_VIDEO requires POCKET_OS_SERVICE_VIDEO"
#endif

#if POCKET_OS_APP_VIDEO && !POCKET_OS_SERVICE_THEME
#error "POCKET_OS_APP_VIDEO quick actions require POCKET_OS_SERVICE_THEME"
#endif

#if POCKET_OS_APP_ALARM &&                                                                                   \
    ( !POCKET_OS_SERVICE_DATETIME || !POCKET_OS_SERVICE_AUDIO || !POCKET_OS_SERVICE_STORAGE )
#error "POCKET_OS_APP_ALARM requires DATETIME, AUDIO and STORAGE services"
#endif

#if POCKET_OS_APP_TIME && !POCKET_OS_SERVICE_DATETIME
#error "POCKET_OS_APP_TIME requires POCKET_OS_SERVICE_DATETIME"
#endif

#if POCKET_OS_APP_LEVEL && !POCKET_OS_SERVICE_ORIENTATION
#error "POCKET_OS_APP_LEVEL requires POCKET_OS_SERVICE_ORIENTATION"
#endif

#if ( POCKET_OS_APP_GYROACCEL || POCKET_OS_APP_ORIENTATION ) && !POCKET_OS_SERVICE_ORIENTATION
#error "GYROACCEL and ORIENTATION apps require POCKET_OS_SERVICE_ORIENTATION"
#endif

#if POCKET_OS_APP_POWER && !POCKET_OS_SERVICE_POWER
#error "POCKET_OS_APP_POWER requires POCKET_OS_SERVICE_POWER"
#endif

#if POCKET_OS_APP_AIR && !POCKET_OS_SERVICE_NETWORK
#error "POCKET_OS_APP_AIR requires POCKET_OS_SERVICE_NETWORK"
#endif

#if POCKET_OS_APP_LOG && !POCKET_OS_SERVICE_LOGGING
#error "POCKET_OS_APP_LOG requires POCKET_OS_SERVICE_LOGGING"
#endif

#if POCKET_OS_APP_THEME && !POCKET_OS_SERVICE_THEME
#error "POCKET_OS_APP_THEME requires POCKET_OS_SERVICE_THEME"
#endif

#if POCKET_OS_APP_INPUT && !POCKET_OS_SERVICE_INPUT
#error "POCKET_OS_APP_INPUT requires POCKET_OS_SERVICE_INPUT"
#endif

#if POCKET_OS_APP_AUDIO && !POCKET_OS_SERVICE_AUDIO
#error "POCKET_OS_APP_AUDIO requires POCKET_OS_SERVICE_AUDIO"
#endif

#if POCKET_OS_APP_STORAGE && !POCKET_OS_SERVICE_STORAGE
#error "POCKET_OS_APP_STORAGE requires POCKET_OS_SERVICE_STORAGE"
#endif

#if POCKET_OS_SERVICE_VIDEO && !POCKET_OS_DRIVER_VIDEO
#error "POCKET_OS_SERVICE_VIDEO requires POCKET_OS_DRIVER_VIDEO"
#endif

#if ( POCKET_OS_SERVICE_DATETIME || POCKET_OS_SERVICE_ORIENTATION || POCKET_OS_SERVICE_POWER ) &&            \
    !POCKET_OS_DRIVER_SENSORS
#error "DATETIME, ORIENTATION and POWER services require POCKET_OS_DRIVER_SENSORS"
#endif

#if POCKET_OS_SERVICE_STORAGE && !POCKET_OS_DRIVER_STORAGE
#error "POCKET_OS_SERVICE_STORAGE requires POCKET_OS_DRIVER_STORAGE"
#endif

#if POCKET_OS_SERVICE_NETWORK && !POCKET_OS_DRIVER_NETWORK
#error "POCKET_OS_SERVICE_NETWORK requires POCKET_OS_DRIVER_NETWORK"
#endif

#if POCKET_OS_SERVICE_AUDIO && !POCKET_OS_DRIVER_AUDIO
#error "POCKET_OS_SERVICE_AUDIO requires POCKET_OS_DRIVER_AUDIO"
#endif

#if POCKET_OS_SERVICE_INPUT && !POCKET_OS_DRIVER_INPUT
#error "POCKET_OS_SERVICE_INPUT requires POCKET_OS_DRIVER_INPUT"
#endif
