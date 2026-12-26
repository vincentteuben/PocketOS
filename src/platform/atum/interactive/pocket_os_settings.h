//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - interactive - pocket os settings
//

#pragma once
#define POCKET_OS_TARGET_NAME "atum_web_interactive"
// Fit the full app catalog within ATUM's pinned 1 MiB boot storage.
#define POCKETOS_COMPACT_BOOT_LOGO 1
#define POCKETOS_DEFAULT_ORIENTATION 90
#define POCKET_OS_DRIVER_VIDEO 1
#define POCKET_OS_DRIVER_INPUT 1
#define POCKET_OS_DRIVER_AUDIO 1
#define POCKET_OS_DRIVER_STORAGE 1
#define POCKET_OS_SERVICE_VIDEO 1
#define POCKET_OS_SERVICE_INPUT 1
#define POCKET_OS_SERVICE_AUDIO 1
#define POCKET_OS_SERVICE_STORAGE 1
#define POCKET_OS_SERVICE_THEME 1
#define POCKET_OS_TARGET_CAPABILITIES (POCKETOS_CAP_VIDEO | POCKETOS_CAP_TOUCH | POCKETOS_CAP_AUDIO_OUT | POCKETOS_CAP_STORAGE | POCKETOS_CAP_RTC | POCKETOS_CAP_ORIENTATION | POCKETOS_CAP_POWER | POCKETOS_CAP_NETWORK)
#define POCKET_OS_APP_LAUNCHER 1
#define POCKET_OS_APP_CORE 1
#define POCKET_OS_APP_SYSTEM 1
#define POCKET_OS_APP_VIDEO 1
#define POCKET_OS_APP_INPUT 1
#define POCKET_OS_APP_AUDIO 1
#define POCKET_OS_APP_RIDDIM 1
#define POCKETOS_WASM_AUDIO 1
#define POCKET_OS_APP_STORAGE 1
#define POCKET_OS_APP_THEME 1
#define POCKET_OS_APP_FOUNTAIN 1
#define POCKET_OS_APP_HELLO 1
#define POCKET_OS_APP_TODO 1
#define POCKET_OS_APP_TEXT 1
#define POCKET_OS_APP_ANIMATION 1
#define POCKET_OS_APP_FULLSCREEN 1
#define POCKET_OS_APP_CONSOLE 1
#define POCKET_OS_SERVICE_LOGGING 1
#define POCKET_OS_APP_RAM 1
#define POCKET_OS_APP_REGISTRY 1
#define POCKET_OS_APP_LOG 1
#define POCKET_OS_APP_APPMGR 1
#define POCKET_OS_APP_FLAPPY 1
#define POCKET_OS_APP_GROVEGUARD 1
#define POCKET_OS_APP_EVENTTX 1
#define POCKET_OS_APP_EVENTRX 1
#define POCKET_OS_DRIVER_SENSORS 1
#define POCKET_OS_SERVICE_DATETIME 1
#define POCKET_OS_APP_TIME 1
#define POCKET_OS_APP_POCKETCUBE 1
#define POCKET_OS_APP_PERF 1
#define POCKET_OS_WEB_IMU 1
#define POCKET_OS_SERVICE_ORIENTATION 1
#define POCKET_OS_APP_LEVEL 1
#define POCKET_OS_APP_GYROACCEL 1
#define POCKET_OS_APP_ORIENTATION 1
#define POCKET_OS_WEB_POWER 1
#define POCKET_OS_SERVICE_POWER 1
#define POCKET_OS_APP_POWER 1
#define POCKET_OS_WEB_NETWORK 1
#define POCKET_OS_DRIVER_NETWORK 1
#define POCKET_OS_SERVICE_NETWORK 1
#define POCKET_OS_APP_AIR 1
#define POCKET_OS_APP_DOMOTICA 1
#define POCKET_OS_APP_APPSTORE 1
#define POCKETOS_APP_SERVER_URL "/pocketos-api"
#define POCKETOS_DOMOTICA_OFF_URL "/pocketos-api/scene/off"
#define POCKETOS_DOMOTICA_FULL_URL "/pocketos-api/scene/full"
#define POCKETOS_DOMOTICA_COZY_URL "/pocketos-api/scene/cozy"
#define POCKETOS_DOMOTICA_PAUPER_URL "/pocketos-api/scene/pauper"

// Full hosted catalogue publishes display names/accent metadata alongside
// service telemetry. Match the RAITH desktop registry/state budget.
#define POCKETOS_SERVICE_REGISTRY_CAPACITY 432
#define POCKETOS_STATE_STORAGE_BYTES 120832


// A bounded coverage cache avoids resampling the approved font atlases on each
// repeated UI draw. 64 x 48 x 48 bytes, plus tags; browser target only.
#define POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS 64
#define POCKETOS_GRAPHICS_GLYPH_CACHE_EDGE 48

#define POCKET_OS_APP_FENIX 1
#define POCKET_OS_FENIX_ISLAND 1
