//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - contract file scope
//

#pragma once
// Includes
#include <stdint.h>
class File;
class Socket;

// Native-only single handle lease owned by a PocketOSVmInstance.
struct PocketOSContractFileScope {
    File* file = nullptr;
    uint32_t token = 0;
    bool closed = false;
    bool writable = false;
    bool active = false; // only during a trusted VM invocation
    Socket* socket = nullptr;
    uint32_t socket_handle = 0;
    uint32_t socket_token = 0;

    bool leased() const { return file || socket_handle; }

    void release();
};
