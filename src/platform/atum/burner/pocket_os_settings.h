//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - burner - pocket os settings
//

#pragma once

// BURNER: the original desktop catalogue, with network disabled.
// Includes
#include "../../linux_sdl/pocket_os_settings.h"
#undef POCKET_OS_TARGET_NAME
#define POCKET_OS_TARGET_NAME "atum_burner"
#define POCKETOS_SDL_PORTRAIT_WIDTH 480
#define POCKETOS_SDL_PORTRAIT_HEIGHT 800
#define POCKETOS_DEFAULT_ORIENTATION 90
#undef POCKETCUBE_RENDER_WIDTH
#undef POCKETCUBE_RENDER_HEIGHT
#define POCKETCUBE_RENDER_WIDTH 400
#define POCKETCUBE_RENDER_HEIGHT 240
#undef POCKET_OS_DRIVER_NETWORK
#undef POCKET_OS_SERVICE_NETWORK
#undef POCKET_OS_APP_AIR
#undef POCKET_OS_APP_DOMOTICA
#undef POCKET_OS_APP_APPSTORE
#define POCKET_OS_DRIVER_NETWORK 0
#define POCKET_OS_SERVICE_NETWORK 0
#define POCKET_OS_APP_AIR 0
#define POCKET_OS_APP_DOMOTICA 0
#define POCKET_OS_APP_APPSTORE 0
// Keep the initial 800x480 landscape layout; no automatic rotation.
#undef POCKET_OS_SERVICE_ORIENTATION
#undef POCKET_OS_APP_LEVEL
#undef POCKET_OS_APP_GYROACCEL
#undef POCKET_OS_APP_ORIENTATION
#define POCKET_OS_SERVICE_ORIENTATION 0
#define POCKET_OS_APP_LEVEL 0
#define POCKET_OS_APP_GYROACCEL 0
#define POCKET_OS_APP_ORIENTATION 0
