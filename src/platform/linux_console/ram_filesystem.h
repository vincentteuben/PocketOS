//
//  ####   ###  #   #
//  #   # #   # ## ##
//  ####  ##### # # #
//  #   # #   # #   #
//  #   # #   # #   #
//
//  PocketOS - linux console - bounded guest RAM filesystem
//

#pragma once

// Includes
#include "pocketos/contracts/Filesystem.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <new>
#include <string>
#include <set>

namespace linux_console {

// The guest cannot name a Linux file. Each boot has 16 fixed-size files.
class RamFilesystem final : public Filesystem {
    static constexpr size_t FileBytes = 4096;

    struct Entry {
        std::string path;
        std::array<uint8_t, FileBytes> data{};
        uint32_t size = 0;
    };

    class Cursor final : public File {
    public:

        Cursor( Entry& entry, bool writable ) : entry_( entry ), writable_( writable ) {}

        Result read( void* data, uint32_t capacity, uint32_t& transferred ) override {
            transferred = 0;
            if ( closed_ || ( capacity && !data ) ) return Result::InvalidArgument;

            transferred = std::min( capacity, entry_.size - position_ );
            if ( transferred ) std::memcpy( data, entry_.data.data() + position_, transferred );
            position_ += transferred;
            return Result::Ok;
        }

        Result write( const void* data, uint32_t size, uint32_t& transferred ) override {
            transferred = 0;
            if ( closed_ || ( size && !data ) ) return Result::InvalidArgument;
            if ( !writable_ ) return Result::AccessDenied;
            if ( size > FileBytes - position_ ) return Result::NoSpace;

            if ( size ) std::memcpy( entry_.data.data() + position_, data, size );
            position_ += size;
            entry_.size = std::max( entry_.size, position_ );
            transferred = size;
            return Result::Ok;
        }

        Result seek( uint32_t offset ) override {
            if ( closed_ || offset > entry_.size ) return Result::InvalidArgument;
            position_ = offset;
            return Result::Ok;
        }

        Result tell( uint32_t& offset ) const override {
            offset = closed_ ? 0 : position_;
            return closed_ ? Result::InvalidArgument : Result::Ok;
        }

        Result size( uint32_t& bytes ) const override {
            bytes = closed_ ? 0 : entry_.size;
            return closed_ ? Result::InvalidArgument : Result::Ok;
        }

        Result flush() override { return closed_ ? Result::InvalidArgument : Result::Ok; }

        Result close() override {
            closed_ = true;
            return Result::Ok;
        }

    private:
        Entry& entry_;
        uint32_t position_ = 0;
        bool writable_;
        bool closed_ = false;
    };

public:

    Result open( const char* path, File::Mode mode, File*& file ) override {
        file = nullptr;
        if ( !valid_path( path ) || mode > File::Mode::Truncate ) return Result::InvalidArgument;

        auto* entry = find( path );
        if ( mode == File::Mode::CreateNew && entry ) return Result::AlreadyExists;
        if ( !entry && ( mode == File::Mode::Read || mode == File::Mode::ReadWrite ) )
            return Result::NotFound;

        if ( !entry ) {
            if ( conflicts( path ) ) return Result::InvalidArgument;
            entry = find( "" );
            if ( !entry ) return Result::NoSpace;
        }

        auto* cursor = new ( std::nothrow ) Cursor( *entry, mode != File::Mode::Read );
        if ( !cursor ) return Result::NoSpace;

        if ( entry->path.empty() || mode == File::Mode::Truncate ) {
            entry->path = path;
            entry->size = 0;
        }

        file = cursor;
        return Result::Ok;
    }

    Result create( const char* path, const void* data, uint32_t size ) override {
        return replace( path, data, size, File::Mode::CreateNew );
    }

    Result update( const char* path, const void* data, uint32_t size ) override {
        if ( !valid_path( path ) || ( size && !data ) ) return Result::InvalidArgument;

        auto* entry = find( path );
        if ( !entry ) return Result::NotFound;
        if ( size > FileBytes ) return Result::NoSpace;

        // Fixed RAM capacity: validate before the only mutation. No heap,
        // open/truncate sequence or temporary file is needed here.
        if ( size ) std::memmove( entry->data.data(), data, size );
        entry->size = size;
        return Result::Ok;
    }

    Result read( const char* path, void* data, uint32_t capacity, uint32_t& size ) override {
        size = 0;
        if ( !valid_path( path ) || ( capacity && !data ) ) return Result::InvalidArgument;

        const auto* entry = find( path );
        if ( !entry ) return Result::NotFound;
        size = entry->size;
        if ( size > capacity ) return Result::BufferTooSmall;
        if ( size ) std::memcpy( data, entry->data.data(), size );
        return Result::Ok;
    }

    Result remove( const char* path ) override {
        if ( !valid_path( path ) ) return Result::InvalidArgument;

        auto* entry = find( path );
        if ( !entry ) return Result::NotFound;

        entry->path.clear();
        entry->size = 0;
        return Result::Ok;
    }

    Result get_size( const char* path, uint32_t& size ) const override {
        size = 0;
        if ( !valid_path( path ) ) return Result::InvalidArgument;

        const auto* entry = find( path );
        if ( !entry ) return Result::NotFound;
        size = entry->size;
        return Result::Ok;
    }

    Result rename( const char* from, const char* to ) override {
        if ( !valid_path( from ) || !valid_path( to ) ) return Result::InvalidArgument;

        auto* entry = find( from );
        if ( !entry ) return Result::NotFound;
        if ( find( to ) ) return Result::AlreadyExists;
        if ( conflicts( to, entry ) ) return Result::InvalidArgument;

        entry->path = to;
        return Result::Ok;
    }

    Result list( const char* path, ListCallback callback, void* context ) const override {
        if ( !path || !callback ) return Result::InvalidArgument;

        const std::string root = "appdata/VMHOST";
        if ( path != root && !valid_path( path ) ) return Result::InvalidArgument;

        const std::string prefix = std::string( path ) + "/";
        std::set<std::string> seen;

        for ( const auto& entry : entries_ ) {
            if ( entry.path.compare( 0, prefix.size(), prefix ) != 0 ) continue;

            const auto child = entry.path.substr( prefix.size() );
            const auto slash = child.find( '/' );
            const auto name = child.substr( 0, slash );

            if ( seen.insert( name ).second &&
                !callback( name.c_str(), slash != std::string::npos, context ) )
                return Result::Ok;
        }

        return path == root || !seen.empty() ? Result::Ok : Result::NotFound;
    }

private:

    // Core provides canonical, app-scoped names. Reject everything else as
    // well, so legacy whole-file callers cannot escape the virtual namespace.
    static bool valid_path( const char* path ) {
        constexpr char root[] = "appdata/VMHOST/";
        if ( !path || std::strncmp( path, root, sizeof( root ) - 1 ) != 0 ) return false;

        const char* p = path + sizeof( root ) - 1;
        size_t length = 0;

        for ( ; *p; ++p ) {
            if ( ++length > 127 ) return false;
            if ( !( ( *p >= 'a' && *p <= 'z' ) || ( *p >= 'A' && *p <= 'Z' ) || ( *p >= '0' && *p <= '9' ) ||
                     *p == '_' || *p == '-' || *p == '.' || *p == '/' ) )
                return false;
        }

        if ( !length ) return false;

        const std::string relative = path + sizeof( root ) - 1;
        size_t start = 0;

        for ( size_t i = 0; i <= relative.size(); ++i ) {
            if ( i != relative.size() && relative[i] != '/' ) continue;
            if ( i == start || relative[i - 1] == '.' ) return false;
            start = i + 1;
        }

        return true;
    }

    Entry* find( const char* path ) {
        for ( auto& entry : entries_ )
            if ( entry.path == path ) return &entry;
        return nullptr;
    }

    const Entry* find( const char* path ) const {
        for ( const auto& entry : entries_ )
            if ( entry.path == path ) return &entry;
        return nullptr;
    }

    bool conflicts( const std::string& path, const Entry* ignore = nullptr ) const {
        for ( const auto& entry : entries_ ) {
            if ( &entry == ignore || entry.path.empty() ) continue;
            if ( entry.path.compare( 0, path.size() + 1, path + "/" ) == 0 ||
                path.compare( 0, entry.path.size() + 1, entry.path + "/" ) == 0 )
                return true;
        }

        return false;
    }

    Result replace( const char* path, const void* data, uint32_t size, File::Mode mode ) {
        if ( size > FileBytes ) return Result::NoSpace;
        if ( size && !data ) return Result::InvalidArgument;

        File* file = nullptr;
        const auto result = open( path, mode, file );

        if ( result != Result::Ok ) return result;

        uint32_t written = 0;
        const auto status = file->write( data, size, written );

        file->close();
        delete file;
        return status;
    }

    std::array<Entry, 16> entries_{};
};

} // namespace linux_console
