//
//  #     ##### #   # #   # #   #  #### ####  #
//  #       #   ##  # #   #  # #  #     #   # #
//  #       #   # # # #   #   #    ###  #   # #
//  #       #   #  ## #   #  # #      # #   # #
//  ##### ##### #   #  ###  #   # ####  ####  #####
//
//  PocketOS - linux sdl - pocket os settings
//

#pragma once

// ============================================================================
// PocketOS target settings: linux_sdl
// ============================================================================
// Desktop simulator for the complete default application catalogue.
// ============================================================================

// Drivers
#define POCKET_OS_DRIVER_VIDEO 1
#define POCKET_OS_DRIVER_AUDIO 1
#define POCKET_OS_DRIVER_INPUT 1
#define POCKET_OS_DRIVER_SENSORS 1
#define POCKET_OS_DRIVER_STORAGE 1
#define POCKET_OS_DRIVER_NETWORK 1
#define POCKET_OS_DRIVER_SERIAL 1

// Services
#define POCKET_OS_SERVICE_VIDEO 1
#define POCKET_OS_SERVICE_DATETIME 1
#define POCKET_OS_SERVICE_ORIENTATION 1
#define POCKET_OS_SERVICE_POWER 1
#define POCKET_OS_SERVICE_STORAGE 1
#define POCKET_OS_SERVICE_NETWORK 1
#define POCKET_OS_SERVICE_AUDIO 1
#define POCKET_OS_SERVICE_THEME 1
#define POCKET_OS_SERVICE_LOGGING 1
#define POCKET_OS_SERVICE_INPUT 1

// Default applications
#define POCKET_OS_APP_LAUNCHER 1
#define POCKET_OS_APP_CORE 1
#define POCKET_OS_APP_SYSTEM 1
#define POCKET_OS_APP_VIDEO 1
#define POCKET_OS_APP_INPUT 1
#define POCKET_OS_APP_AUDIO 1
#define POCKET_OS_APP_STORAGE 1
#define POCKET_OS_APP_TIME 1
#define POCKET_OS_APP_LEVEL 1
#define POCKET_OS_APP_GYROACCEL 1
#define POCKET_OS_APP_ORIENTATION 1
#define POCKET_OS_APP_POWER 1
#define POCKET_OS_APP_AIR 1
#define POCKET_OS_APP_PERF 1
#define POCKET_OS_APP_REGISTRY 1
#define POCKET_OS_APP_LOG 1
#define POCKET_OS_APP_APPMGR 1
#define POCKET_OS_APP_THEME 1
#define POCKET_OS_APP_ANIMATION 1
#define POCKET_OS_APP_FOUNTAIN 1
#define POCKET_OS_APP_CONSOLE 1
#define POCKET_OS_APP_HELLO 1
#define POCKET_OS_APP_RAM 1
#define POCKET_OS_APP_FULLSCREEN 1
#define POCKET_OS_APP_DOMOTICA 1
#define POCKET_OS_APP_APPSTORE 1
#define POCKET_OS_APP_FLAPPY 1
#define POCKET_OS_APP_GROVEGUARD 1
#define POCKET_OS_APP_EVENTTX 1
#define POCKET_OS_APP_EVENTRX 1
#define POCKET_OS_APP_TODO 1
#define POCKET_OS_APP_TEXT 1
#define POCKET_OS_APP_POCKETCUBE 1

// Half-resolution software renderer; scales exactly 2x to 368x448.
#define POCKETCUBE_RENDER_WIDTH 184
#define POCKETCUBE_RENDER_HEIGHT 224
#define POCKETCUBE_VIEW_DISTANCE 30

#define POCKETOS_WIFI_ESSID "PocketOS"
#define POCKETOS_WIFI_PASSWORD "change-me"
#define POCKETOS_APP_SERVER_URL "http://127.0.0.1:8088"

#define POCKET_OS_TARGET_NAME "linux_sdl"

// Keep all nine visible vector icon masks on hosted desktop targets.
#define POCKETOS_LAUNCHER_ICON_CACHE_SLOTS 9

// Full hosted catalogue publishes display names/accent metadata alongside
// service telemetry. Match the RAITH desktop registry/state budget.
#define POCKETOS_SERVICE_REGISTRY_CAPACITY 432
#define POCKETOS_STATE_STORAGE_BYTES 120832

#define POCKET_OS_APP_FENIX 1
#define POCKET_OS_FENIX_ISLAND 1
