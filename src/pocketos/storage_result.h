//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - storage result
//

#pragma once
// Includes
#include <stdint.h>

// Result-bearing extension of the legacy whole-file read; the bool API is
// unchanged. Missing is reported only by adapters that can prove absence.
enum class PocketOSStorageResult : uint8_t {
    Ok,
    Missing,
    Unavailable,
    InvalidArgument,
    AccessDenied,
    BufferTooSmall,
    IoError
};

using PocketOSStorageReadResult = PocketOSStorageResult;
