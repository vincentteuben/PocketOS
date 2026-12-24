//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - legacy adapter
//

// Exercise the real legacy platform adapter without opening an SDL window.
// Includes
#include "pocketos/platform.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

int main() {
    const auto platform = pocket_os_platform_default();
    namespace fs = std::filesystem;

    const auto original = fs::current_path();
    const auto sandbox = original / "adapter-sandbox";

    assert( fs::create_directory( sandbox ) );
    fs::current_path( sandbox );

    const char* path = "apps/test.dat";
    using R = PocketOSStorageReadResult;
    char probe[8];
    size_t found = 0;

    assert(
        platform.storage_read_checked( platform.user, path, probe, sizeof( probe ), &found ) == R::Missing );
    assert( platform.storage_write( platform.user, path, "original", 8 ) );
    assert( !platform.storage_write( platform.user, path, nullptr, 1 ) );

    char bytes[16] = {};
    size_t read = 0;

    assert( platform.storage_read( platform.user, path, bytes, sizeof( bytes ), &read ) );
    assert( read == 8 && std::memcmp( bytes, "original", 8 ) == 0 );
    assert( platform.storage_read_checked( platform.user, path, bytes, 4, &read ) == R::BufferTooSmall );
    assert( platform.storage_read_checked( platform.user, path, bytes, sizeof( bytes ), &read ) == R::Ok );
    assert( platform.storage_write( platform.user, path, "new", 3 ) );
    assert( platform.storage_read( platform.user, path, bytes, sizeof( bytes ), &read ) );
    assert( read == 3 && std::memcmp( bytes, "new", 3 ) == 0 );
    assert( fs::is_regular_file( path ) );
    assert( std::distance( fs::directory_iterator( "apps" ), fs::directory_iterator() ) == 1 );

    // Rename onto a directory must fail and clean up its temporary file.
    assert( fs::create_directory( "apps/blocked" ) );
    assert( !platform.storage_write( platform.user, "apps/blocked", "x", 1 ) );
    assert( fs::is_directory( "apps/blocked" ) );
    assert( std::distance( fs::directory_iterator( "apps" ), fs::directory_iterator() ) == 2 );

    char out[8] = "stale";

    // Rejection occurs before any DNS resolution or socket connection.
    const std::string too_large( 2048, 'x' );

    assert( platform.network_http( platform.user, "POST", "http://example.invalid/", too_large.c_str(), out,
                sizeof( out ) ) == -5 );
    assert( out[0] == 0 );

    const std::string bad_authority = "http://" + std::string( 200, 'x' ) + "/";
    assert( platform.network_http(
                platform.user, "GET", bad_authority.c_str(), nullptr, out, sizeof( out ) ) == -2 );
    fs::current_path( original );
    fs::remove_all( sandbox );
    std::puts( "Legacy adapter: atomic replacement, cleanup and HTTP request bounds PASS" );
}
