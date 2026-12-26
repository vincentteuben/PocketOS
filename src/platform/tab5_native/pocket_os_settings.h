//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - pocket os settings
//

#pragma once

// PocketOS target settings: tab5_native
// 1 = compiled/registered in this target, 0 = omitted from the OS image.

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

// Default apps
#define POCKET_OS_APP_LAUNCHER 1
#define POCKET_OS_APP_CORE 1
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
#define POCKET_OS_APP_EVENTTX 1
#define POCKET_OS_APP_EVENTRX 1


// Target identity (documentation/diagnostics only).
#define POCKET_OS_TARGET_NAME "tab5_native"

#define POCKET_OS_APP_HARDWARE 1

#define POCKET_OS_APP_SYSTEM 1
#define POCKET_OS_APP_TODO 1
#define POCKET_OS_APP_TEXT 1
#define POCKET_OS_APP_ALARM 1
#define POCKETOS_NATIVE_TOUCH_UI 1
// Keep the full native-density vector caches out of scarce internal SRAM.
// Host integration tests use ordinary static storage.
#ifdef ESP_PLATFORM
// Includes
#include "sdkconfig.h"
#include "esp_attr.h"
#if !CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY
#error "Tab5 native requires external BSS for the launcher and SILK caches"
#endif
#define POCKETOS_LARGE_BSS EXT_RAM_BSS_ATTR
#endif
#define POCKETOS_LAUNCHER_ICON_CACHE_SLOTS 12
#define POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS (720u * 1280u)
#define POCKETOS_GRAPHICS_RETAINED_REGIONS 1
#define POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS 128
#define POCKETOS_GRAPHICS_GLYPH_CACHE_EDGE 48
// Cache large System telemetry glyphs in external RAM as well.
#define POCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS 16
#define POCKETOS_DEADLINE_PACING 1
#define POCKETOS_NATIVE_DAMAGE_TILES 1
#define POCKETOS_VIDEO_PROFILE_DRAW 1
#define POCKETOS_SERVICE_REGISTRY_CAPACITY 432
// Bound registry probes on PSRAM-heavy targets; keep tiny targets unchanged.
#define POCKETOS_REGISTRY_HASH_INDEX 1
#define POCKETOS_STATE_STORAGE_BYTES 131072
#define POCKET_OS_TARGET_CAPABILITIES (POCKETOS_CAP_VIDEO | POCKETOS_CAP_TOUCH | POCKETOS_CAP_AUDIO_OUT | POCKETOS_CAP_AUDIO_IN | POCKETOS_CAP_ORIENTATION | POCKETOS_CAP_RTC | POCKETOS_CAP_POWER | POCKETOS_CAP_STORAGE | POCKETOS_CAP_NETWORK | POCKETOS_CAP_SERIAL)

#define POCKET_OS_APP_FENIX 1
#define POCKET_OS_FENIX_ISLAND 1
