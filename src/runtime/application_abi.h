//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - application abi
//

#pragma once

// Includes
#include "abi/application.h"

class PocketOS;

// Bind an app identity to Core's capability-limited C ABI. The returned table
// has static lifetime; its opaque handle remains stable for each registered
// app until the owning PocketOS instance is destroyed.
PocketOSApplicationAbi pocket_os_application_abi( PocketOS& os, const char* app_id );
