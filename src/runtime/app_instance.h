//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - app instance
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

#include "abi/application.h"
#include "vm/vm.h"

enum class PocketOSAppBackend : uint8_t { Native, PosPackage, PvmPackage };

struct PocketOSAppInstance;
using PocketOSRuntimeInit = bool ( * )( PocketOSAppInstance&, PocketOSApplicationAbi& );
using PocketOSRuntimeTick = bool ( * )( PocketOSAppInstance&, PocketOSApplicationAbi& );
using PocketOSRuntimeEvent = bool ( * )(
    PocketOSAppInstance&, PocketOSApplicationAbi&, const PocketOSAbiEvent& );
using PocketOSRuntimeExit = void ( * )( PocketOSAppInstance&, PocketOSApplicationAbi& );

struct PocketOSAppInstance {
    uint32_t struct_size = sizeof( PocketOSAppInstance );
    PocketOSAppBackend backend = PocketOSAppBackend::Native;
    const void* definition = nullptr;
    size_t definition_size = 0;
    void* state = nullptr;
    PocketOSRuntimeInit init = nullptr;
    PocketOSRuntimeTick tick = nullptr;
    PocketOSRuntimeEvent event = nullptr;
    PocketOSRuntimeExit exit = nullptr;
};

inline bool pocket_os_runtime_valid( const PocketOSAppInstance& instance ) {
    if ( instance.struct_size < sizeof( PocketOSAppInstance ) || !instance.definition || !instance.tick )
        return false;
    switch ( instance.backend ) {
    case PocketOSAppBackend::Native:
        return true;
    case PocketOSAppBackend::PosPackage:
        return instance.definition_size > 0 && instance.definition_size <= 768;
    case PocketOSAppBackend::PvmPackage:
        // Validated PVM1 code body: the 16-byte header was already parsed
        // by the VM and is not borrowed as part of this definition.
        return instance.definition_size > 0 && instance.definition_size <= POCKETOS_VM_BODY_BYTES &&
            instance.state && instance.init && instance.event && instance.exit;
    default:
        return false;
    }
}
