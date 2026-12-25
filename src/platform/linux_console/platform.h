//
//  ####  #      ###  ##### #####
//  #   # #     #   #   #     #
//  ####  #     #####   #     #
//  #     #     #   #   #     #
//  #     ##### #   #   #     #
//
//  PocketOS - linux console - native providers
//

#pragma once

// Includes
#include "pocketos/platform.h"
#include "pocketos/contract_backends.h"
#include "pocketos/contracts/Clock.h"
#include "pocketos/contracts/Console.h"
#include "pocketos/contracts/Memory.h"
#include "ram_filesystem.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <sys/sysinfo.h>

namespace linux_console {

// The VM has a separate bounded byte stream, never the operator's stdin.
class GuestConsole final : public Console {
public:

    uint32_t available() const override { return input_size_; }

    uint32_t read( void* data, uint32_t capacity ) override {
        const auto count = std::min( capacity, input_size_ );

        if ( count ) {
            std::memcpy( data, input_.data(), count );
            std::memmove( input_.data(), input_.data() + count, input_size_ - count );
            input_size_ -= count;
        }

        return count;
    }

    uint32_t write( const void* data, uint32_t size ) override {
        const auto count = std::min( size, uint32_t( output_.size() ) - output_size_ );
        if ( count ) std::memcpy( output_.data() + output_size_, data, count );
        output_size_ += count;
        return count;
    }

    bool feed( const uint8_t* data, size_t size ) {
        if ( size > input_.size() - input_size_ ) return false;
        if ( size ) std::memcpy( input_.data() + input_size_, data, size );
        input_size_ += uint32_t( size );
        return true;
    }

    void drain() {
        std::printf( "VM output (%u bytes):", output_size_ );

        for ( uint32_t i = 0; i < output_size_; ++i )
            std::printf( " %02x", unsigned( output_[i] ) );

        std::puts( "" );
        output_size_ = 0;
    }

private:
    std::array<uint8_t, 512> input_{}, output_{};
    uint32_t input_size_ = 0, output_size_ = 0;
};


class HostClock final : public Clock {
public:

    bool get( DateTime& value ) const override {
        const auto seconds = std::time( nullptr );
        std::tm utc{};

        if ( seconds < 0 || !gmtime_r( &seconds, &utc ) ) return false;

        value = { { uint16_t( utc.tm_year + 1900 ), uint8_t( utc.tm_mon + 1 ), uint8_t( utc.tm_mday ) },
            { uint8_t( utc.tm_hour ), uint8_t( utc.tm_min ), uint8_t( utc.tm_sec ) } };
        return true;
    }

    bool get_time( Time& value ) const override {
        DateTime date{};
        if ( !get( date ) ) return false;
        value = date.time;
        return true;
    }

    bool get_date( Date& value ) const override {
        DateTime date{};
        if ( !get( date ) ) return false;
        value = date.date;
        return true;
    }

    int64_t now() const override { return std::time( nullptr ); }

    // Neither a guest nor its VM may change the Linux system clock.
    bool set_time( const Time& ) override { return false; }

    bool set_date( const Date& ) override { return false; }

    bool set( const DateTime& ) override { return false; }
};


class HostMemory final : public Memory {
public:

    uint64_t get_total() const override {
        struct sysinfo info {};
        return sysinfo( &info ) == 0 ? uint64_t( info.totalram ) * info.mem_unit : 0;
    }

    uint64_t get_free() const override {
        struct sysinfo info {};
        return sysinfo( &info ) == 0 ? uint64_t( info.freeram ) * info.mem_unit : 0;
    }
};


struct Platform {
    using Steady = std::chrono::steady_clock;
    const Steady::time_point started = Steady::now();
    bool reset = false;
    GuestConsole guest;
    HostClock clock;
    HostMemory memory;
    RamFilesystem files;
    PocketOSContractBackends backends{};

    Platform() {
        backends.console = &guest;
        backends.clock = &clock;
        backends.memory = &memory;
        backends.filesystem = &files;
    }

    uint64_t micros() const {
        return uint64_t(
            std::chrono::duration_cast<std::chrono::microseconds>( Steady::now() - started ).count() );
    }

    static Platform& from( void* user ) { return *static_cast<Platform*>( user ); }

    static void update( void* user, PocketOSPlatformState* state ) {
        state->serial_ready = true;
        state->storage_ready = true;

        // The entire virtual medium is only 64 KiB (rounds down to 0 MiB).
        state->storage_total_mb = state->storage_free_mb = 0;

        Clock::DateTime utc{};
        state->rtc_ready = from( user ).clock.get( utc );

        if ( state->rtc_ready ) {
            state->rtc_year = utc.date.year;
            state->rtc_month = utc.date.month;
            state->rtc_day = utc.date.day;
            state->rtc_hour = state->rtc_alarm_hour = utc.time.hour;
            state->rtc_minute = state->rtc_alarm_minute = utc.time.minute;
            state->rtc_second = state->rtc_alarm_second = utc.time.second;
        }
    }

    PocketOSPlatform make() {
        PocketOSPlatform p{};
        p.user = this;
        p.video_width = p.video_height = p.button_count = 0;
        p.video_format = PocketOSPixelFormat::None;
        p.init = []( void* user, PocketOSPlatformState* state ) {
            update( user, state );
            return true;
        };
        p.update = update;
        p.micros = []( void* user ) { return uint32_t( from( user ).micros() ); };
        p.millis = []( void* user ) { return uint32_t( from( user ).micros() / 1000 ); };
        p.monotonic_micros = []( void* user ) { return from( user ).micros(); };
        p.serial_write = p.console_write = []( void*, const char* line ) {
            std::puts( line );
            std::fflush( stdout );
        };
        p.restart = []( void* user ) { from( user ).reset = true; };
        p.contract_backends = &backends;
        p.storage_open = []( void* user, const char* path, uint8_t mode, void*& handle ) {
            File* file = nullptr;
            const auto result = from( user ).files.open( path, File::Mode( mode ), file );

            handle = file;
            return uint8_t( result );
        };
        p.storage_replace = []( void* user, const char* path, const void* data, uint32_t size ) {
            return uint8_t( from( user ).files.update( path, data, size ) );
        };
        p.storage_read = []( void* user, const char* path, void* data, size_t cap, size_t* size ) {
            uint32_t bytes = 0;
            const auto result = from( user ).files.read(
                path, data, uint32_t( std::min( cap, size_t( UINT32_MAX ) ) ), bytes );

            if ( size ) *size = bytes;
            return result == File::Result::Ok;
        };
        p.storage_read_checked = []( void* user, const char* path, void* data, size_t cap, size_t* size ) {
            uint32_t bytes = 0;
            const auto result = from( user ).files.read(
                path, data, uint32_t( std::min( cap, size_t( UINT32_MAX ) ) ), bytes );

            if ( size ) *size = bytes;

            switch ( result ) {
            case File::Result::Ok:
                return PocketOSStorageResult::Ok;
            case File::Result::NotFound:
                return PocketOSStorageResult::Missing;
            case File::Result::InvalidArgument:
                return PocketOSStorageResult::InvalidArgument;
            case File::Result::BufferTooSmall:
                return PocketOSStorageResult::BufferTooSmall;
            default:
                return PocketOSStorageResult::IoError;
            }
        };
        p.storage_write = []( void* user, const char* path, const void* data, size_t size ) {
            if ( size > UINT32_MAX ) return false;

            auto& files = from( user ).files;
            uint32_t previous = 0;
            const auto result = files.get_size( path, previous ) == File::Result::Ok
                ? files.update( path, data, uint32_t( size ) )
                : files.create( path, data, uint32_t( size ) );

            return result == File::Result::Ok;
        };
        return p;
    }
};

} // namespace linux_console
