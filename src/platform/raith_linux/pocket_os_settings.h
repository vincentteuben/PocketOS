//
//  ####   ###  ##### ##### #   # #     ##### #   # #   # #   #
//  #   # #   #   #     #   #   # #       #   ##  # #   #  # #
//  ####  #####   #     #   ##### #       #   # # # #   #   #
//  #  #  #   #   #     #   #   # #       #   #  ## #   #  # #
//  #   # #   # #####   #   #   # ##### ##### #   #  ###  #   #
//
//  PocketOS - raith linux - pocket os settings
//

#pragma once
// Includes
#include "../raith_null/pocket_os_settings.h"
#undef POCKET_OS_TARGET_NAME
#define POCKET_OS_TARGET_NAME "raith_linux"
#define POCKET_OS_APP_RIDDIM 1
#define POCKET_OS_APP_SPECTACLE 1

// Keep all nine visible vector icon masks on hosted desktop targets.
#define POCKETOS_LAUNCHER_ICON_CACHE_SLOTS 9

// The 33-app desktop catalogue publishes 99 APPMGR metadata entries in
// addition to the complete driver/service bridge. Leave room for commands
// created after startup (theme toggles, settings, app-specific state).
#define POCKETOS_SERVICE_REGISTRY_CAPACITY 432
#define POCKETOS_STATE_STORAGE_BYTES 120832
