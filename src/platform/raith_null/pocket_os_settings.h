//
//  ####   ###  ##### ##### #   # #   # #   # #     #
//  #   # #   #   #     #   #   # ##  # #   # #     #
//  ####  #####   #     #   ##### # # # #   # #     #
//  #  #  #   #   #     #   #   # #  ## #   # #     #
//  #   # #   # #####   #   #   # #   #  ###  ##### #####
//
//  PocketOS - raith null - pocket os settings
//

#pragma once

// Same built-in catalogue as the original desktop target.
// Includes
#include "../linux_sdl/pocket_os_settings.h"
#undef POCKET_OS_TARGET_NAME
#define POCKET_OS_TARGET_NAME "raith_null"
#define POCKETOS_DEFAULT_ORIENTATION 90
#undef POCKETCUBE_RENDER_WIDTH
#undef POCKETCUBE_RENDER_HEIGHT
#define POCKETCUBE_RENDER_WIDTH 400
#define POCKETCUBE_RENDER_HEIGHT 240

// Shared RAITH desktop and headless alarm feature.
#define POCKET_OS_APP_ALARM 1
