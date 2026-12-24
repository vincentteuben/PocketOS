//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - app file
//

#pragma once
// Includes
#include "pocketos/app.h"

// Hosted RAITH targets use the upstream contract directly. Other targets
// can use the offline snapshot without exposing File to every platform TU.
#if defined( POCKETOS_RAITH_LINUX ) || defined( POCKETOS_RAITH_NULL )
#include "File.h"
#else
#include "pocketos/contracts/File.h"
#endif

// File paths are relative to the calling application's private stream
// namespace. All currently defined writable modes also permit reads.
// On success the caller owns the File: close, check result, then delete.
// Close all streams before app exit or a system reset.
inline File::Result pocket_os_open_file(
    PocketOSAppContext& context, const char* path, File::Mode mode, File*& file ) {
    void* handle = nullptr;
    file = nullptr;

    const auto result =
        static_cast<File::Result>( context.open_file_handle( path, static_cast<uint8_t>( mode ), handle ) );
    if ( result == File::Result::Ok ) file = static_cast<File*>( handle );
    return result;
}
