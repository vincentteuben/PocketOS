//
//  #####  ###  ####  #####
//    #   #   # #   # #
//    #   ##### ####  ####
//    #   #   # #   #     #
//    #   #   # ####  ####
//
//  PocketOS - tab5 - pocket os settings
//

#pragma once
#define POCKET_OS_TARGET_NAME "tab5"
#define POCKETOS_DEFAULT_ORIENTATION 90
#define POCKET_OS_DRIVER_VIDEO 1
#define POCKET_OS_DRIVER_INPUT 1
#define POCKET_OS_DRIVER_SERIAL 1
#define POCKET_OS_SERVICE_VIDEO 1
#define POCKET_OS_SERVICE_INPUT 1
#define POCKET_OS_SERVICE_THEME 1
#define POCKET_OS_SERVICE_LOGGING 1
#ifdef POCKETOS_TAB5_SD_RESOURCES
#define POCKET_OS_DRIVER_STORAGE 1
#define POCKET_OS_SERVICE_STORAGE 1
#define POCKET_OS_APP_STORAGE 1
#define POCKET_OS_TARGET_CAPABILITIES (POCKETOS_CAP_VIDEO | POCKETOS_CAP_TOUCH | POCKETOS_CAP_SERIAL | POCKETOS_CAP_STORAGE)
#else
#define POCKET_OS_TARGET_CAPABILITIES (POCKETOS_CAP_VIDEO | POCKETOS_CAP_TOUCH | POCKETOS_CAP_SERIAL)
#endif
#define POCKET_OS_APP_LAUNCHER 1
#define POCKET_OS_APP_SYSTEM 1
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
#define POCKET_OS_APP_FULLSCREEN 1
// One mask per visible launcher app avoids cyclic raster cache eviction.
// 12 * 7200 bytes of mask storage, versus 3 * 7200 previously.
#define POCKETOS_LAUNCHER_ICON_CACHE_SLOTS 12
#define POCKET_OS_APP_SPECTACLE 1
