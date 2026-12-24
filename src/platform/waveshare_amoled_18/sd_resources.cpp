//
//   ###  #   #  ###  #     ##### ####
//  #   # ## ## #   # #     #     #   #
//  ##### # # # #   # #     ####  #   #
//  #   # #   # #   # #     #     #   #
//  #   # #   #  ###  ##### ##### ####
//
//  PocketOS - waveshare amoled 18 - sd resources
//

// Keep Arduino FS and the contract File in separate translation units.
// Reuse the same RAITH + PocketOS read-only resource adapter as Tab5 SD.
// Includes
#include "sd_resources.h"
#include "raith_mounted_readonly.h"
#include "pocketos/managed_resources.h"
namespace {
raith::MountedReadOnlyFilesystem volume( "/sdcard" );
constexpr pocketos::ManagedResources::Entry entries[] = {
    { static_cast<uint32_t>( PocketOSResourceId::ExternalTexture ), Resource::Type::Texture, nullptr,
        "resources/texture.p565" },
    { static_cast<uint32_t>( PocketOSResourceId::ExternalBinary ), Resource::Type::Binary, nullptr,
        "resources/data.bin" } };
pocketos::ManagedResources resources( volume, entries, 2, 64u * 1024u );
}


const Resource* waveshare_sd_resource( void*, uint32_t id ) {
    return resources.retrieve( id );
}

uint8_t waveshare_sd_open( void*, const char* path, uint8_t mode, void*& handle ) {
    File* file = nullptr;
    auto r = volume.open( path, static_cast<File::Mode>( mode ), file );

    handle = file;
    return static_cast<uint8_t>( r );
}
