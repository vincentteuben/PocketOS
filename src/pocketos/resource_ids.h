//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - resource ids
//

#pragma once
// Includes
#include <stdint.h>

// PocketOS system resource IDs. The payloads of these embedded entries
// are process-local immutable PocketOSImage, PocketOSFont or PocketOSAudioClip
// descriptors, respectively; they are not serialized asset formats.
enum class PocketOSResourceId : uint32_t {
    Crown = 1,
    FontSmall = 2,
    FontNormal = 3,
    BootSound = 4,
    IconBase = 0x1000,
    // Optional hosted assets, never override the embedded system IDs.
    ExternalTexture = 0x10000,
    ExternalBinary = 0x10001
};

// Offsets are the stable PocketOSIcon enum values; never reorder that enum.
constexpr uint32_t pocket_os_icon_resource_id( uint32_t icon_index ) {
    return static_cast<uint32_t>( PocketOSResourceId::IconBase ) + icon_index;
}
