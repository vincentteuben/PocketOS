//
//  #     # #   # #   # #   #
//  #     # ##  # #   #  # #
//  #     # # # # #   #   #
//  #     # #  ## #   #  # #
//  ##### # #   #  ###  #   #
//
//  PocketOS - linux console - settings
//

#pragma once

#define POCKET_OS_TARGET_NAME "linux_console"
#define POCKET_OS_DRIVER_SERIAL 1
#define POCKET_OS_DRIVER_SENSORS 1
#define POCKET_OS_DRIVER_STORAGE 1
#define POCKET_OS_SERVICE_DATETIME 1
#define POCKET_OS_SERVICE_STORAGE 1
#define POCKET_OS_SERVICE_LOGGING 1
#define POCKET_OS_TARGET_CAPABILITIES ( POCKETOS_CAP_SERIAL | POCKETOS_CAP_RTC | POCKETOS_CAP_STORAGE )
#define POCKETOS_CONTRACT_BACKENDS 1
#define POCKETOS_SILK_ENABLED 0
