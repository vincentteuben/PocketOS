//
//  #####  ###  ####  #####
//    #   #   # #   # #
//    #   ##### ####  ####
//    #   #   # #   #     #
//    #   #   # ####  ####
//
//  PocketOS - tab5 - sd resources
//

// No Arduino FS headers in this translation unit: the contract File and
// the SDK's File aliases must not collide.
#ifdef POCKETOS_TAB5_SD_RESOURCES
// Includes
#include "sd_resources.h"
#include "raith_mounted_readonly.h"
#include "pocketos/managed_resources.h"

namespace {
raith::MountedReadOnlyFilesystem volume( "/sd" );
constexpr pocketos::ManagedResources::Entry entries[] = {
    { static_cast<uint32_t>( PocketOSResourceId::ExternalTexture ), Resource::Type::Texture, nullptr,
        "resources/texture.p565" },
    { static_cast<uint32_t>( PocketOSResourceId::ExternalBinary ), Resource::Type::Binary, nullptr,
        "resources/data.bin" } };
pocketos::ManagedResources resources( volume, entries, 2, 64u * 1024u );
}


const Resource* tab5_sd_resource( void*, uint32_t id ) {
    return resources.retrieve( id );
}

uint8_t tab5_sd_open( void*, const char* path, uint8_t mode, void*& handle ) {
    File* file = nullptr;
    auto r = volume.open( path, static_cast<File::Mode>( mode ), file );

    handle = file;
    return static_cast<uint8_t>( r );
}
#endif
