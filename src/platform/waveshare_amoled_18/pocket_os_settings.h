//
//   ###  #   #  ###  #     ##### ####
//  #   # ## ## #   # #     #     #   #
//  ##### # # # #   # #     ####  #   #
//  #   # #   # #   # #     #     #   #
//  #   # #   #  ###  ##### ##### ####
//
//  PocketOS - waveshare amoled 18 - pocket os settings
//

#pragma once
#define POCKET_OS_TARGET_NAME "waveshare_amoled_18"
#define POCKETOS_DEFAULT_ORIENTATION 0
#define POCKET_OS_DRIVER_VIDEO 1
#define POCKET_OS_DRIVER_INPUT 1
#define POCKET_OS_DRIVER_SERIAL 1
#define POCKET_OS_DRIVER_STORAGE 1
#define POCKET_OS_DRIVER_SENSORS 1
#define POCKET_OS_SERVICE_VIDEO 1
#define POCKET_OS_SERVICE_INPUT 1
#define POCKET_OS_SERVICE_THEME 1
#define POCKET_OS_SERVICE_LOGGING 1
#define POCKET_OS_SERVICE_STORAGE 1
#define POCKET_OS_SERVICE_DATETIME 1
#define POCKET_OS_TARGET_CAPABILITIES (POCKETOS_CAP_VIDEO | POCKETOS_CAP_TOUCH | POCKETOS_CAP_SERIAL | POCKETOS_CAP_STORAGE | POCKETOS_CAP_RTC)
#define POCKET_OS_APP_LAUNCHER 1
#define POCKET_OS_APP_SYSTEM 1
#define POCKET_OS_APP_FENIX 1
#define POCKET_OS_APP_TIME 1
// Hold all nine visible vector masks; avoid rerasterizing on every frame.
#define POCKETOS_LAUNCHER_ICON_CACHE_SLOTS 9
// Cache exact resampled alpha for the native UI's 12/16/24px type.
#ifndef POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS
#define POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS 64
#endif
#define POCKETOS_GRAPHICS_GLYPH_CACHE_EDGE 24
#define POCKETOS_VIDEO_PROFILE_DRAW 1
#define POCKET_OS_APP_CORE 1
#define POCKET_OS_APP_VIDEO 1
#define POCKET_OS_APP_INPUT 1
#define POCKET_OS_APP_THEME 1
#define POCKET_OS_APP_FOUNTAIN 1
#define POCKET_OS_APP_HELLO 1
#define POCKET_OS_APP_CONSOLE 1
#define POCKET_OS_APP_APPMGR 1
#define POCKET_OS_APP_LOG 1
#define POCKET_OS_APP_ANIMATION 1
#define POCKET_OS_APP_RAM 1
#define POCKET_OS_APP_STORAGE 1
#define POCKET_OS_APP_FULLSCREEN 1
