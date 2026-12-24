//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - contract storage
//

#pragma once

// Internal synchronous bridge: paths are scoped by Core to the app namespace;
// neither a file pointer nor a pointer-bearing resource crosses the VM boundary.
// Includes
#include "abi/application.h"
#include "abi/contract_operations.h"
#include "pocketos/internal.h"
#include "pocketos/contracts/File.h"
#if defined( POCKETOS_CONTRACT_BACKENDS ) || defined( POCKETOS_RAITH_NULL ) || defined( POCKETOS_RAITH_LINUX )
#include "pocketos/contracts/Filesystem.h"
#include "pocketos/contract_backends.h"
#endif
#include "runtime/contract_file_scope.h"

namespace pocketos_contract_storage_detail {
using R = File::Result;
using M = File::Mode;

inline uint32_t get32( const uint8_t* p ) {
    return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8 ) | ( uint32_t( p[2] ) << 16 ) |
        ( uint32_t( p[3] ) << 24 );
}

inline void put32( uint8_t* p, uint32_t n ) {
    for ( unsigned i = 0; i < 4; ++i )
        p[i] = static_cast<uint8_t>( n >> ( i * 8 ) );
}

inline bool path_from( const uint8_t* p, size_t n, char ( &path )[128] ) {
    if ( !p || !n || n >= sizeof( path ) ) return false;

    for ( size_t i = 0; i < n; ++i ) {
        if ( !p[i] ) return false;
        path[i] = static_cast<char>( p[i] );
    }

    path[n] = 0;
    return true;
}

struct ScopedFile {
    File* file = nullptr;

    ScopedFile() = default;

    ScopedFile( const ScopedFile& ) = delete;

    ScopedFile& operator=( const ScopedFile& ) = delete;

    ~ScopedFile() { delete file; }

    R open( PocketOSAbiAppHandle* h, const char* path, M mode ) {
        void* raw = nullptr;
        const auto result =
            static_cast<R>( h->os->app_storage_open( h->app_id, path, static_cast<uint8_t>( mode ), raw ) );

        file = static_cast<File*>( raw );
        if ( result == R::Ok && !file ) return R::IoError;
        return result;
    }

    R close( R earlier ) {
        if ( !file ) return earlier;

        const auto closed = file->close();
        delete file;
        file = nullptr;
        return earlier == R::Ok ? closed : earlier;
    }
};

// Retain the File::Result domain (AlreadyExists, NoSpace etc.) when the
// backend ran; transport permission/unsupported/invalid remain ABI errors.
inline PocketOSAbiStatus wire_result( R r, uint8_t* out, size_t n, size_t* actual ) {
    if ( r == R::AccessDenied ) return POCKETOS_ABI_PERMISSION_DENIED;
    if ( r == R::NotSupported ) return POCKETOS_ABI_CAPABILITY_MISSING;
    if ( static_cast<uint8_t>( r ) > static_cast<uint8_t>( R::IoError ) ) return POCKETOS_ABI_BACKEND_FAILURE;
    if ( r == R::InvalidArgument ) return POCKETOS_ABI_INVALID_ARGUMENT;
    out[0] = static_cast<uint8_t>( r );
    *actual = n;
    return POCKETOS_ABI_OK;
}

inline PocketOSAbiStatus whole_read( PocketOSAbiAppHandle* h, uint16_t op, const uint8_t* in, size_t len,
    uint8_t* out, size_t cap, size_t* actual ) {
    char path[128];
    if ( !path_from( in, len, path ) ) return POCKETOS_ABI_INVALID_ARGUMENT;
    if ( cap < 5 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

    ScopedFile f;
    auto r = f.open( h, path, M::Read );
    uint32_t bytes = 0;

    if ( r == R::Ok ) r = f.file->size( bytes );

    if ( op == POCKETOS_CONTRACT_FILESYSTEM_GET_SIZE ) {
        r = f.close( r );
        put32( out + 1, r == R::Ok ? bytes : 0 );
        return wire_result( r, out, 5, actual );
    }

    if ( r == R::Ok && bytes > cap - 5 ) r = R::BufferTooSmall;

    if ( r == R::Ok ) {
        uint32_t total = 0;

        while ( total < bytes ) {
            uint32_t got = 0;
            r = f.file->read( out + 5 + total, bytes - total, got );

            if ( got > bytes - total || ( r == R::Ok && got == 0 ) ) {
                r = R::IoError;
                break;
            }

            total += got;
            if ( r != R::Ok ) break;
        }

        uint32_t check = 0;
        if ( r == R::Ok && ( f.file->size( check ) != R::Ok || check != bytes ) ) r = R::IoError;
    }

    r = f.close( r );

    if ( r != R::Ok )
        for ( size_t i = 5; i < cap; ++i )
            out[i] = 0;

    put32( out + 1, r == R::Ok || r == R::BufferTooSmall ? bytes : 0 );
    return wire_result( r, out, r == R::Ok ? 5 + bytes : 5, actual );
}

inline PocketOSAbiStatus whole_write( PocketOSAbiAppHandle* h, uint16_t op, const uint8_t* in, size_t len,
    uint8_t* out, size_t cap, size_t* actual ) {
    char path[128];

    if ( !in || !len || size_t( in[0] ) >= len || !path_from( in + 1, in[0], path ) )
        return POCKETOS_ABI_INVALID_ARGUMENT;
    if ( cap < 1 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

    const bool update = op == POCKETOS_CONTRACT_FILESYSTEM_UPDATE;

    // Existing-file preflight on the serialized Core owner, with no simultaneous handles.
    if ( update ) {
        ScopedFile check;
        auto r = check.open( h, path, M::ReadWrite );

        r = check.close( r );
        if ( r != R::Ok ) return wire_result( r, out, 1, actual );
    }

    ScopedFile f;
    auto r = f.open( h, path, update ? M::Truncate : M::CreateNew );
    uint32_t total = 0;
    const size_t offset = 1u + in[0];
    const auto bytes = static_cast<uint32_t>( len - offset );

    while ( r == R::Ok && total < bytes ) {
        uint32_t got = 0;
        r = f.file->write( in + offset + total, bytes - total, got );

        if ( got > bytes - total || ( r == R::Ok && got == 0 ) ) {
            r = R::IoError;
            break;
        }

        total += got;
    }

    r = f.close( r );
    return wire_result( r, out, 1, actual );
}

// A scope is only made active by a trusted PocketOSVmInstance invocation.
// Tokens identify the single lease, not an address. Never accept a stale token.
inline PocketOSAbiStatus file_result( R r, uint8_t* out, size_t n, size_t* actual ) {
    if ( static_cast<uint8_t>( r ) > static_cast<uint8_t>( R::IoError ) ) return POCKETOS_ABI_BACKEND_FAILURE;
    out[0] = static_cast<uint8_t>( r );
    *actual = n;
    return POCKETOS_ABI_OK;
}

inline PocketOSAbiStatus file_call( PocketOSAbiAppHandle* h, uint16_t op, const uint8_t* in, size_t len,
    uint8_t* out, size_t cap, size_t* actual ) {
    auto* scope = h->os->state_->contract_file_scope;
    if ( !scope || !scope->active ) return POCKETOS_ABI_CAPABILITY_MISSING;

    if ( op == POCKETOS_CONTRACT_FILESYSTEM_OPEN ) {
        char path[128];

        if ( !in || len < 2 || in[0] > static_cast<uint8_t>( M::Truncate ) ||
            !path_from( in + 1, len - 1, path ) )
            return POCKETOS_ABI_INVALID_ARGUMENT;
        if ( cap < 5 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;
        if ( scope->file || scope->token == UINT32_MAX ) return POCKETOS_ABI_BACKEND_FAILURE;

        ScopedFile f;
        const auto mode = static_cast<M>( in[0] );
        const auto r = f.open( h, path, mode );

        if ( r == R::Ok ) {
            scope->file = f.file;
            f.file = nullptr;
            ++scope->token;
            scope->closed = false;
            scope->writable = mode != M::Read;
            put32( out + 1, scope->token );
        }

        return wire_result( r, out, 5, actual );
    }

    const bool read = op == POCKETOS_CONTRACT_FILE_READ, write = op == POCKETOS_CONTRACT_FILE_WRITE;
    const bool seek = op == POCKETOS_CONTRACT_FILE_SEEK, tell = op == POCKETOS_CONTRACT_FILE_TELL,
               size = op == POCKETOS_CONTRACT_FILE_SIZE;

    if ( !in || len < 4 || ( !write && len != ( read || seek ? 8u : 4u ) ) )
        return POCKETOS_ABI_INVALID_ARGUMENT;

    const size_t minimum = read || write || tell || size ? 5u : 1u;
    if ( cap < minimum ) return POCKETOS_ABI_BUFFER_TOO_SMALL;
    if ( !scope->token || get32( in ) != scope->token ) return POCKETOS_ABI_INVALID_ARGUMENT;

    if ( !scope->file ) {
        if ( op == POCKETOS_CONTRACT_FILE_CLOSE && scope->closed )
            return file_result( R::Ok, out, 1, actual );
        return file_result( R::InvalidArgument, out, minimum, actual );
    }

    auto& f = *scope->file;
    uint32_t transferred = 0;
    R r = R::InvalidArgument;

    if ( read ) {
        const uint32_t requested = get32( in + 4 );
        if ( requested > cap - 5 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;
        r = f.read( out + 5, requested, transferred );
        if ( transferred > requested ) return POCKETOS_ABI_BACKEND_FAILURE;
        put32( out + 1, transferred );
        return file_result( r, out, 5 + transferred, actual );
    }

    if ( write ) {
        const uint32_t requested = static_cast<uint32_t>( len - 4 );
        r = !requested        ? R::Ok
            : scope->writable ? f.write( in + 4, requested, transferred )
                              : R::AccessDenied;
        if ( transferred > requested ) return POCKETOS_ABI_BACKEND_FAILURE;
        put32( out + 1, transferred );
        return file_result( r, out, 5, actual );
    }

    if ( seek )
        r = f.seek( get32( in + 4 ) );
    else if ( tell )
        r = f.tell( transferred );
    else if ( size )
        r = f.size( transferred );
    else if ( op == POCKETOS_CONTRACT_FILE_FLUSH )
        r = f.flush();
    else if ( op == POCKETOS_CONTRACT_FILE_CLOSE ) {
        r = f.close();
        if ( r == R::Ok ) {
            delete scope->file;
            scope->file = nullptr;
            scope->closed = true;
            scope->writable = false;
        }
    }

    if ( tell || size ) put32( out + 1, r == R::Ok ? transferred : 0 );
    return file_result( r, out, minimum, actual );
}

inline PocketOSAbiStatus resource(
    PocketOSAbiAppHandle* h, const uint8_t* in, size_t len, uint8_t* out, size_t cap, size_t* actual ) {
    if ( len != 4 || !in ) return POCKETOS_ABI_INVALID_ARGUMENT;
    if ( cap < 9 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

    const uint32_t id = get32( in );
    const Resource* r = pocket_os_builtin_resource( id );

    if ( !r && h->os->platform_.resource_retrieve )
        r = h->os->platform_.resource_retrieve( h->os->platform_.user, id );

    if ( !r ) return POCKETOS_ABI_NOT_FOUND;
    if ( r->id != id || ( r->size && !r->data ) ) return POCKETOS_ABI_BACKEND_FAILURE;

    // PocketOS images/fonts/audio/textures contain native pointers, and vector
    // descriptors lack a canonical wire representation. Never copy those.
    if ( r->type != Resource::Type::Binary && r->type != Resource::Type::Text )
        return POCKETOS_ABI_CAPABILITY_MISSING;
    if ( r->size > cap - 9 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;
    put32( out, r->id );
    out[4] = static_cast<uint8_t>( r->type );
    put32( out + 5, r->size );

    const auto* payload = static_cast<const uint8_t*>( r->data );

    for ( uint32_t i = 0; i < r->size; ++i )
        out[9 + i] = payload[i];

    *actual = 9 + r->size;
    return POCKETOS_ABI_OK;
}
} // namespace pocketos_contract_storage_detail


inline PocketOSAbiStatus pocketos_contract_storage( PocketOSAbiAppHandle* h, uint16_t op,
    const uint8_t* input, size_t input_size, uint8_t* output, size_t output_capacity, size_t* output_size ) {
    using namespace pocketos_contract_storage_detail;

    if ( op >= POCKETOS_CONTRACT_FILE_READ && op <= POCKETOS_CONTRACT_FILESYSTEM_OPEN )
        return file_call( h, op, input, input_size, output, output_capacity, output_size );

    // Conservative serialization: no whole-file mutation or second open
    // while any VM holds a file lease on this Core.
    if ( op >= POCKETOS_CONTRACT_FILESYSTEM_CREATE && op <= POCKETOS_CONTRACT_FILESYSTEM_LIST &&
        h->os->state_->contract_file_scope && h->os->state_->contract_file_scope->file )
        return POCKETOS_ABI_BACKEND_FAILURE;

    switch ( op ) {
    case POCKETOS_CONTRACT_FILESYSTEM_READ:
    case POCKETOS_CONTRACT_FILESYSTEM_GET_SIZE:
        return whole_read( h, op, input, input_size, output, output_capacity, output_size );
    case POCKETOS_CONTRACT_FILESYSTEM_CREATE:
    case POCKETOS_CONTRACT_FILESYSTEM_UPDATE:
        return whole_write( h, op, input, input_size, output, output_capacity, output_size );
    case POCKETOS_CONTRACT_RESOURCE_MANAGER_RETRIEVE:
        return resource( h, input, input_size, output, output_capacity, output_size );
#if defined( POCKETOS_CONTRACT_BACKENDS ) || defined( POCKETOS_RAITH_NULL ) || defined( POCKETOS_RAITH_LINUX )
    case POCKETOS_CONTRACT_FILESYSTEM_REMOVE:
    case POCKETOS_CONTRACT_FILESYSTEM_RENAME:
    case POCKETOS_CONTRACT_FILESYSTEM_LIST: {
        const auto* backends = h->os->platform_.contract_backends;
        if ( !backends || !backends->filesystem ) return POCKETOS_ABI_CAPABILITY_MISSING;

        const auto& state = *h->os->state_;
        const auto permissions = state.apps[state.current_app].permissions;

        if ( !( permissions & PocketOSPermissionStorageRead ) ||
            ( op != POCKETOS_CONTRACT_FILESYSTEM_LIST && !( permissions & PocketOSPermissionStorageWrite ) ) )
            return POCKETOS_ABI_PERMISSION_DENIED;

        size_t n = input_size;
        const uint8_t* source = input;
        char from[128], to[128], full_from[256], full_to[256];

        if ( op == POCKETOS_CONTRACT_FILESYSTEM_RENAME ) {
            if ( n < 3 || !input[0] || input[0] >= n - 1 ) return POCKETOS_ABI_INVALID_ARGUMENT;
            source = input + 1;
            n = input[0];

            if ( !path_from( input + 1 + n, input_size - 1 - n, to ) ||
                !h->os->app_storage_resolve( h->app_id, to, full_to ) )
                return POCKETOS_ABI_INVALID_ARGUMENT;
        }

        // Root enumeration uses the app namespace itself, never the global root.
        if ( op == POCKETOS_CONTRACT_FILESYSTEM_LIST && !n ) {
            if ( !h->os->app_storage_resolve( h->app_id, "_", full_from ) )
                return POCKETOS_ABI_INVALID_ARGUMENT;

            size_t k = 0;

            while ( full_from[k] )
                ++k;

            full_from[k - 2] = 0;
        } else if ( !path_from( source, n, from ) ||
            !h->os->app_storage_resolve( h->app_id, from, full_from ) )
            return POCKETOS_ABI_INVALID_ARGUMENT;

        if ( op == POCKETOS_CONTRACT_FILESYSTEM_REMOVE || op == POCKETOS_CONTRACT_FILESYSTEM_RENAME ) {
            if ( output_capacity < 1 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

            auto status = op == POCKETOS_CONTRACT_FILESYSTEM_REMOVE
                ? backends->filesystem->remove( full_from )
                : backends->filesystem->rename( full_from, full_to );
            return wire_result( status, output, 1, output_size );
        }

        if ( output_capacity < 3 ) return POCKETOS_ABI_BUFFER_TOO_SMALL;
        struct Listing {
            uint8_t* out;
            size_t cap;
            size_t used = 3;
            uint16_t count = 0;
            bool overflow = false;
            bool invalid = false;
        };

        Listing list{ output, output_capacity };
        auto cb = []( const char* name, bool dir, void* context ) {
            auto& l = *static_cast<Listing*>( context );

            if ( !name ) {
                l.invalid = true;
                return false;
            }

            size_t n = 0;

            while ( n < 128 && name[n] )
                ++n;

            if ( !n || n >= 128 || ( n == 1 && name[0] == '.' ) ||
                ( n == 2 && name[0] == '.' && name[1] == '.' ) ) {
                l.invalid = true;
                return false;
            }

            for ( size_t i = 0; i < n; ++i ) {
                const char c = name[i];
                if ( c == '/' || c == '\\' ) {
                    l.invalid = true;
                    return false;
                }
            }

            if ( n + 2 > l.cap - l.used ) {
                l.overflow = true;
                return false;
            }

            l.out[l.used++] = dir ? 1 : 0;
            l.out[l.used++] = uint8_t( n );

            for ( size_t i = 0; i < n; ++i )
                l.out[l.used++] = uint8_t( name[i] );

            ++l.count;
            return true;
        };
        auto status = backends->filesystem->list( full_from, cb, &list );

        if ( list.invalid ) return POCKETOS_ABI_BACKEND_FAILURE;
        if ( list.overflow ) return POCKETOS_ABI_BUFFER_TOO_SMALL;

        if ( status != R::Ok ) {
            for ( size_t i = 1; i < output_capacity; ++i )
                output[i] = 0;
            return wire_result( status, output, 1, output_size );
        }

        output[1] = uint8_t( list.count );
        output[2] = uint8_t( list.count >> 8 );
        return wire_result( status, output, list.used, output_size );
    }
#endif
    default:
        return POCKETOS_ABI_CAPABILITY_MISSING;
    }
}
