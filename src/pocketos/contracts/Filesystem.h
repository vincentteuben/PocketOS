//
//  ##### ##### #     #####  #### #   #  #### ##### ##### #   #
//  #       #   #     #     #      # #  #       #   #     ## ##
//  ####    #   #     ####   ###    #    ###    #   ####  # # #
//  #       #   #     #         #   #       #   #   #     #   #
//  #     ##### ##### ##### ####    #   ####    #   ##### #   #
//
//  PocketOS - filesystem contract
//
//  Work with files without knowing where their data lives.
//
//                       Application
//                            |
//                      +-----v------+
//                      | Filesystem |
//                      +-----+------+
//                            |
//               +------------+------------+
//               |            |            |
//           +---v---+    +---v---+    +---v---+
//           | SD    |    | Flash |    |  RAM  |
//           +-------+    +-------+    +-------+
//
//      Whole-file operations or a File handle.
//      The backend decides how the bytes are stored.
//

#pragma once

// Includes
#include <stdint.h>
#include "File.h"

class Filesystem {
public:
    // Use the same result codes as the File contract.
    using Result = File::Result;

    // Lists immediate children; names are borrowed during the callback.
    // Returning false from the callback ends enumeration successfully.
    // Callback for each immediate directory entry.
    using ListCallback = bool (*)( const char* name, bool directory,
                                 void* context );

    // Destroy the filesystem.
    virtual ~Filesystem() = default;

    // On success, caller owns the File object and must close then delete it.
    // The filesystem must outlive its files. On failure, file is nullptr.
    // Caller serializes access; no simultaneous handles or whole-file
    // mutations of the same path unless the backend documents support.
    // Legacy backends may return NotSupported.
    // Open a file and return a handle to it.
    virtual Result open( const char*, File::Mode, File*& file ) {
        file = nullptr; // No handle is provided by this legacy fallback.
        return Result::NotSupported; // Tell the caller that opening handles is not supported.
    }

    // Paths are UTF-8, slash-separated, relative to the virtual filesystem root.
    // Create fails if the path already exists; update fails if it does not.
    // Update replaces the entire file. Read never truncates silently.
    // On successful read, size receives the number of bytes read;
    // on BufferTooSmall it receives the required capacity.
    // Create a new file from the supplied data.
    virtual Result create( const char* path, const void* data,
                           uint32_t size ) = 0;
    // Read the complete contents of a file.
    virtual Result read( const char* path, void* data, uint32_t capacity,
                         uint32_t& size ) = 0;
    // Replace the contents of an existing file.
    virtual Result update( const char* path, const void* data,
                           uint32_t size ) = 0;
    // Remove the requested path.
    virtual Result remove( const char* path ) = 0;

    // Get the size of a file in bytes.
    virtual Result get_size( const char* path, uint32_t& size ) const = 0;

    // Rename a path.
    virtual Result rename( const char* from, const char* to ) = 0;

    // Enumerate the immediate children of a directory.
    virtual Result list( const char* path, ListCallback callback,
                         void* context ) const = 0;
};
