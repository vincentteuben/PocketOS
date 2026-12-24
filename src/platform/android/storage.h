//
//   ###  #   # ####  ####   ###  ##### ####
//  #   # ##  # #   # #   # #   #   #   #   #
//  ##### # # # #   # ####  #   #   #   #   #
//  #   # #  ## #   # #  #  #   #   #   #   #
//  #   # #   # ####  #   #  ###  ##### ####
//
//  PocketOS - android - storage
//

#pragma once
// Includes
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#include "pocketos/storage_result.h"

namespace pocketos_android {
// Legacy PocketOS app paths: files inside the private apps directory only.
// No absolute paths, nested paths or traversal.
inline bool app_path( const char* path ) {
    if ( !path || std::strncmp( path, "apps/", 5 ) != 0 || !path[5] ) return false;

    const char* name = path + 5;
    if ( name[0] == '.' || std::strlen( name ) > 100 ) return false;

    for ( const char* c = name; *c; ++c )
        if ( !( ( *c >= 'a' && *c <= 'z' ) || ( *c >= 'A' && *c <= 'Z' ) || ( *c >= '0' && *c <= '9' ) ||
                 *c == '_' || *c == '-' || *c == '.' ) )
            return false;

    return true;
}

inline bool read_file( const std::string& root, const char* path, void* out, size_t cap, size_t* n ) {
    if ( n ) *n = 0;
    if ( !app_path( path ) || ( !out && cap ) ) return false;

    FILE* f = std::fopen( ( root + "/" + path ).c_str(), "rb" );
    if ( !f ) return false;

    size_t got = cap ? std::fread( out, 1, cap, f ) : 0;
    const bool ok = std::fgetc( f ) == EOF && !std::ferror( f );

    std::fclose( f );
    if ( n ) *n = got;
    return ok;
}

inline PocketOSStorageReadResult read_file_checked(
    const std::string& root, const char* path, void* out, size_t cap, size_t* n ) {
    using R = PocketOSStorageReadResult;
    if ( n ) *n = 0;
    if ( !app_path( path ) || !out || !cap || !n ) return R::InvalidArgument;

    struct stat status {};
    if ( ::stat( root.c_str(), &status ) != 0 || !S_ISDIR( status.st_mode ) ) return R::Unavailable;

    FILE* f = std::fopen( ( root + "/" + path ).c_str(), "rb" );
    if ( !f ) return errno == ENOENT ? R::Missing : R::IoError;
    *n = std::fread( out, 1, cap, f );

    const int next = std::fgetc( f );
    const bool error = std::ferror( f );

    std::fclose( f );
    return error ? R::IoError : next != EOF ? R::BufferTooSmall : R::Ok;
}

inline bool write_file( const std::string& root, const char* path, const void* data, size_t n ) {
    if ( !app_path( path ) || ( !data && n ) ) return false;

    const std::string dir = root + "/apps";
    if ( ::mkdir( dir.c_str(), 0700 ) != 0 && errno != EEXIST ) return false;

    const std::string target = root + "/" + path, temp = target + ".tmp";
    FILE* f = std::fopen( temp.c_str(), "wb" );

    if ( !f ) return false;

    bool ok =
        ( !n || std::fwrite( data, 1, n, f ) == n ) && std::fflush( f ) == 0 && ::fsync( ::fileno( f ) ) == 0;
    if ( std::fclose( f ) != 0 ) ok = false;
    if ( ok ) ok = std::rename( temp.c_str(), target.c_str() ) == 0;
    if ( !ok ) std::remove( temp.c_str() );
    return ok;
}
}
