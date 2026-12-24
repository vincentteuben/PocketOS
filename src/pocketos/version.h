//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - version
//

#pragma once

// Includes
#include <stdint.h>

#define POCKETOS_VERSION_MAJOR 1
#define POCKETOS_VERSION_MINOR 1
#define POCKETOS_VERSION_PATCH 0
#define POCKETOS_VERSION_STRING "1.1.0"

struct PocketOSVersion {
    uint16_t major = 0;
    uint16_t minor = 0;
    uint16_t patch = 0;
};

constexpr PocketOSVersion POCKETOS_VERSION = {
    POCKETOS_VERSION_MAJOR,
    POCKETOS_VERSION_MINOR,
    POCKETOS_VERSION_PATCH,
};

constexpr bool pocket_os_version_at_least( PocketOSVersion available, PocketOSVersion required ) {
    return available.major != required.major
        ? available.major > required.major
        : ( available.minor != required.minor ? available.minor > required.minor
                                              : available.patch >= required.patch );
}
