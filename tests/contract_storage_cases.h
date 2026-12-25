//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - contract storage cases
//

#pragma once
// Includes
#include "pocketos/contracts/File.h"
namespace contract_storage_tests {
using R = File::Result;
using M = File::Mode;

struct Disk {
    uint16_t frame[6] = {};
    uint8_t bytes[32] = {};
    uint32_t size = 0;
    bool exists = false, live = false, fail_close = false, fail_replace = false;
    unsigned opens = 0, releases = 0, flushes = 0;
    Resource binary{ 0x10001, Resource::Type::Binary, 3, bytes };

    struct Stream final : File {
        Disk& d;
        M mode;
        uint32_t cursor = 0;
        bool closed = false;

        Stream( Disk& disk, M m ) : d( disk ), mode( m ) { d.live = true; }

        ~Stream() override {
            d.live = false;
            ++d.releases;
        }

        R read( void* data, uint32_t cap, uint32_t& n ) override {
            n = 0;
            if ( closed ) return R::InvalidArgument;
            n = d.size - cursor;
            if ( n > cap ) n = cap;
            if ( n > 2 ) n = 2;

            auto* p = static_cast<uint8_t*>( data );

            for ( uint32_t i = 0; i < n; ++i )
                p[i] = d.bytes[cursor + i];

            cursor += n;
            return R::Ok;
        }

        R write( const void* data, uint32_t cap, uint32_t& n ) override {
            n = 0;
            if ( closed ) return R::InvalidArgument;
            if ( mode == M::Read ) return R::AccessDenied;
            n = sizeof( d.bytes ) - cursor;
            if ( n > cap ) n = cap;
            if ( n > 2 ) n = 2;

            auto* p = static_cast<const uint8_t*>( data );

            for ( uint32_t i = 0; i < n; ++i )
                d.bytes[cursor + i] = p[i];

            cursor += n;
            if ( cursor > d.size ) d.size = cursor;
            return cap && !n ? R::NoSpace : R::Ok;
        }

        R seek( uint32_t n ) override {
            if ( closed || n > d.size ) return R::InvalidArgument;
            cursor = n;
            return R::Ok;
        }

        R tell( uint32_t& n ) const override {
            n = cursor;
            return closed ? R::InvalidArgument : R::Ok;
        }

        R size( uint32_t& n ) const override {
            n = d.size;
            return closed ? R::InvalidArgument : R::Ok;
        }

        R flush() override {
            if ( closed ) return R::InvalidArgument;
            ++d.flushes;
            return R::Ok;
        }

        R close() override {
            if ( closed ) return R::Ok;

            if ( d.fail_close ) {
                d.fail_close = false;
                return R::IoError;
            }

            closed = true;
            return R::Ok;
        }
    };

    PocketOSPlatform platform() {
        PocketOSPlatform p{};
        p.user = this;
        p.millis = []( void* ) { return 0u; };
        p.video_width = 3;
        p.video_height = 2;
        p.video_framebuffer = []( void* u, size_t* n ) {
            *n = 6;
            return static_cast<Disk*>( u )->frame;
        };
        p.storage_open = []( void* u, const char* path, uint8_t mode, void*& out ) -> uint8_t {
            auto& d = *static_cast<Disk*>( u );
            out = nullptr;
            EXPECT_STREQ( path, "appdata/APPSTORE/x" );
            if ( strcmp( path, "appdata/APPSTORE/x" ) ) return uint8_t( R::InvalidArgument );
            ++d.opens;

            const auto m = static_cast<M>( mode );
            if ( d.live ) return uint8_t( R::IoError );
            if ( m == M::CreateNew && d.exists ) return uint8_t( R::AlreadyExists );
            if ( ( m == M::Read || m == M::ReadWrite ) && !d.exists ) return uint8_t( R::NotFound );

            if ( m == M::Truncate || m == M::CreateNew ) {
                d.exists = true;
                d.size = 0;
            }

            out = new Stream( d, m );
            return uint8_t( R::Ok );
        };
        p.storage_replace = []( void* u, const char* path, const void* data, uint32_t n ) -> uint8_t {
            auto& d = *static_cast<Disk*>( u );
            EXPECT_STREQ( path, "appdata/APPSTORE/x" );
            if ( strcmp( path, "appdata/APPSTORE/x" ) ) return uint8_t( R::InvalidArgument );
            if ( !d.exists ) return uint8_t( R::NotFound );
            if ( d.fail_replace || n > sizeof( d.bytes ) ) return uint8_t( R::NoSpace );

            memcpy( d.bytes, data, n );
            d.size = n;
            return uint8_t( R::Ok );
        };
        p.resource_retrieve = []( void* u, uint32_t id ) -> const Resource* {
            return id == 0x10001 ? &static_cast<Disk*>( u )->binary : nullptr;
        };
        return p;
    }
};

using vm_instance_tests::Bytes;
using vm_instance_tests::append16;
using vm_instance_tests::package;
using vm_instance_tests::read32;

void call(
    Bytes& code, uint16_t op, uint16_t in, uint16_t len, uint16_t out, uint16_t cap, uint16_t result ) {
    code.push_back( 0x13 );
    for ( uint16_t word : { op, in, len, out, cap, result } )
        append16( code, word );
}

void constant( Bytes& code, uint16_t dst, uint32_t value ) {
    code.push_back( 0x09 );
    append16( code, dst );

    for ( unsigned n = 0; n < 4; ++n )
        code.push_back( uint8_t( value >> ( n * 8 ) ) );
}

bool allowed( void*, uint16_t op ) {
    return op >= POCKETOS_CONTRACT_FILE_READ && op <= POCKETOS_CONTRACT_FILESYSTEM_LIST;
}

TEST( ContractStorage_RealScopedFileLifecycleAndPartialCounts ) {
    Disk disk;
    auto os = std::make_unique<PocketOS>( disk.platform() );

    EXPECT_TRUE( os->init() );
    EXPECT_TRUE( os->app_launch( "APPSTORE" ) );

    Bytes code;
    constant( code, 0, 0x7802 ); // CreateNew, relative path x
    call( code, POCKETOS_CONTRACT_FILESYSTEM_OPEN, 0, 2, 16, 5, 32 );
    constant( code, 21, 0x00030201 );
    call( code, POCKETOS_CONTRACT_FILE_WRITE, 17, 7, 40, 5, 48 ); // partial 2/3
    call( code, POCKETOS_CONTRACT_FILE_TELL, 17, 4, 56, 5, 64 );
    call( code, POCKETOS_CONTRACT_FILE_SIZE, 17, 4, 72, 5, 80 );
    constant( code, 21, 0 );
    call( code, POCKETOS_CONTRACT_FILE_SEEK, 17, 8, 88, 1, 96 );
    constant( code, 21, 3 );
    call( code, POCKETOS_CONTRACT_FILE_READ, 17, 8, 104, 8, 112 );
    call( code, POCKETOS_CONTRACT_FILE_READ, 17, 8, 120, 8, 128 ); // EOF
    call( code, POCKETOS_CONTRACT_FILE_FLUSH, 17, 4, 136, 1, 144 );
    call( code, POCKETOS_CONTRACT_FILE_CLOSE, 17, 4, 152, 1, 160 ); // first fails
    call( code, POCKETOS_CONTRACT_FILE_CLOSE, 17, 4, 168, 1, 176 );
    call( code, POCKETOS_CONTRACT_FILE_CLOSE, 17, 4, 184, 1, 192 ); // repeated succeeds
    code.push_back( 0 );

    const auto halted = uint16_t( code.size() );
    code.push_back( 0 );
    disk.fail_close = true;

    auto p = package( code, 512, halted, halted, halted );
    PocketOSVmInstance vm;

    EXPECT_TRUE( vm.load( *os, "APPSTORE", p.data(), p.size(), nullptr, nullptr, allowed ) );
    EXPECT_TRUE( vm.start() );

    const auto* mem = vm.vm().memory;

    for ( size_t addr : { 32u, 48u, 64u, 80u, 96u, 112u, 128u, 144u, 160u, 176u, 192u } )
        EXPECT_EQ( read32( mem + addr ), 0u );

    EXPECT_EQ( read32( mem + 17 ), 1u );
    EXPECT_EQ( read32( mem + 41 ), 2u );
    EXPECT_EQ( read32( mem + 57 ), 2u );
    EXPECT_EQ( read32( mem + 73 ), 2u );
    EXPECT_EQ( read32( mem + 105 ), 2u );
    EXPECT_EQ( mem[109], 1u );
    EXPECT_EQ( mem[110], 2u );
    EXPECT_EQ( read32( mem + 121 ), 0u );
    EXPECT_EQ( mem[152], uint8_t( R::IoError ) );
    EXPECT_EQ( mem[168], 0u );
    EXPECT_EQ( mem[184], 0u );
    EXPECT_EQ( disk.opens, 1u );
    EXPECT_EQ( disk.releases, 1u );
    EXPECT_EQ( disk.flushes, 1u );
    EXPECT_FALSE( disk.live );
    EXPECT_TRUE( vm.stop() );
}

TEST( ContractStorage_WholeFileAndResourceTransport ) {
    Disk disk;
    auto os = std::make_unique<PocketOS>( disk.platform() );

    EXPECT_TRUE( os->init() );
    EXPECT_TRUE( os->app_launch( "APPSTORE" ) );

    const auto host = pocket_os_application_abi( *os, "APPSTORE" );
    uint8_t out[32] = {};
    size_t n = 0;
    auto dispatch = [&]( uint16_t op, const uint8_t* in, size_t len, size_t cap ) {
        return host.contracts->call( host.handle, op, in, len, out, cap, &n );
    };
    const uint8_t path[] = { 'x' }, initial[] = { 1, 'x', 9, 8, 7 }, updated[] = { 1, 'x', 6, 5 };

    EXPECT_EQ(
        dispatch( POCKETOS_CONTRACT_FILESYSTEM_UPDATE, updated, sizeof( updated ), 1 ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], uint8_t( R::NotFound ) );
    EXPECT_EQ(
        dispatch( POCKETOS_CONTRACT_FILESYSTEM_CREATE, initial, sizeof( initial ), 1 ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 0u );
    EXPECT_EQ(
        dispatch( POCKETOS_CONTRACT_FILESYSTEM_CREATE, initial, sizeof( initial ), 1 ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], uint8_t( R::AlreadyExists ) );
    EXPECT_EQ( dispatch( POCKETOS_CONTRACT_FILESYSTEM_READ, path, 1, 6 ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], uint8_t( R::BufferTooSmall ) );
    EXPECT_EQ( read32( out + 1 ), 3u );
    EXPECT_EQ( n, 5u );
    EXPECT_EQ( dispatch( POCKETOS_CONTRACT_FILESYSTEM_READ, path, 1, 32 ), POCKETOS_ABI_OK );
    EXPECT_EQ( n, 8u );
    EXPECT_EQ( out[5], 9u );
    EXPECT_EQ( out[7], 7u );

    // A provider with no space returns its precise status, and a legacy
    // stream-only provider fails closed without opening/truncating anything.
    disk.fail_replace = true;

    const auto opens = disk.opens;
    EXPECT_EQ(
        dispatch( POCKETOS_CONTRACT_FILESYSTEM_UPDATE, updated, sizeof( updated ), 1 ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], uint8_t( R::NoSpace ) );
    EXPECT_EQ( disk.size, 3u );
    EXPECT_EQ( disk.bytes[0], 9u );
    EXPECT_EQ( disk.bytes[1], 8u );
    EXPECT_EQ( disk.bytes[2], 7u );
    EXPECT_EQ( disk.opens, opens );
    disk.fail_replace = false;

    const auto replace = os->platform_.storage_replace;
    os->platform_.storage_replace = nullptr;
    EXPECT_EQ( dispatch( POCKETOS_CONTRACT_FILESYSTEM_UPDATE, updated, sizeof( updated ), 1 ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( disk.opens, opens );
    EXPECT_EQ( disk.size, 3u );
    EXPECT_EQ( disk.bytes[0], 9u );
    os->platform_.storage_replace = replace;

    EXPECT_EQ(
        dispatch( POCKETOS_CONTRACT_FILESYSTEM_UPDATE, updated, sizeof( updated ), 1 ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 0u );
    EXPECT_EQ( dispatch( POCKETOS_CONTRACT_FILESYSTEM_GET_SIZE, path, 1, 5 ), POCKETOS_ABI_OK );
    EXPECT_EQ( read32( out + 1 ), 2u );

    const uint8_t bad[] = { '.', '.', '/', 'x' };
    const auto before = disk.opens;

    EXPECT_EQ( dispatch( POCKETOS_CONTRACT_FILESYSTEM_READ, bad, 4, 32 ), POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ( disk.opens, before );

    const uint8_t id[] = { 1, 0, 1, 0 };
    EXPECT_EQ( dispatch( POCKETOS_CONTRACT_RESOURCE_MANAGER_RETRIEVE, id, 4, 32 ), POCKETOS_ABI_OK );
    EXPECT_EQ( n, 12u );
    EXPECT_EQ( out[9], 6u );

    const uint8_t crown[] = { 1, 0, 0, 0 };
    EXPECT_EQ( dispatch( POCKETOS_CONTRACT_RESOURCE_MANAGER_RETRIEVE, crown, 4, 32 ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( n, 0u );
    EXPECT_FALSE( disk.live );
}

TEST( ContractStorage_LeaseIsolationAndFaultCleanup ) {
    Disk disk;
    auto os = std::make_unique<PocketOS>( disk.platform() );

    EXPECT_TRUE( os->init() );
    EXPECT_TRUE( os->app_launch( "APPSTORE" ) );

    Bytes code;
    constant( code, 0, 0x7802 );
    call( code, POCKETOS_CONTRACT_FILESYSTEM_OPEN, 0, 2, 16, 5, 32 );
    code.push_back( 0 );

    const uint16_t fault = uint16_t( code.size() );
    code.push_back( 0x0c );
    append16( code, fault );

    const uint16_t exit = uint16_t( code.size() );
    code.push_back( 0 );

    auto p = package( code, 512, fault, exit, exit );
    PocketOSVmInstance vm, other;

    EXPECT_TRUE( vm.load( *os, "APPSTORE", p.data(), p.size(), nullptr, nullptr, allowed ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( disk.live );

    auto noop = package( { 0 } );
    EXPECT_TRUE( other.load( *os, "APPSTORE", noop.data(), noop.size() ) );
    EXPECT_FALSE( other.start() );

    auto native = pocket_os_application_abi( *os, "APPSTORE" );
    uint8_t token[] = { 1, 0, 0, 0 }, out[1] = {};
    size_t n = 0;

    EXPECT_EQ( native.contracts->call( native.handle, POCKETOS_CONTRACT_FILE_CLOSE, token, 4, out, 1, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_FALSE( vm.update() );
    EXPECT_EQ( vm.state(), PocketOSVmInstanceState::Faulted );
    EXPECT_FALSE( disk.live );
    EXPECT_EQ( disk.releases, 1u );
    EXPECT_TRUE( other.start() );
    EXPECT_TRUE( other.stop() );
}

TEST( ContractStorage_SwitchAbandonsLeaseWithoutExit ) {
    Disk disk;
    auto os = std::make_unique<PocketOS>( disk.platform() );

    EXPECT_TRUE( os->init() );
    EXPECT_TRUE( os->app_launch( "APPSTORE" ) );

    Bytes code;
    constant( code, 0, 0x7802 );
    call( code, POCKETOS_CONTRACT_FILESYSTEM_OPEN, 0, 2, 16, 5, 32 );
    code.push_back( 0 );

    const auto exit = uint16_t( code.size() );
    constant( code, 64, 0x1234 ); // must not run when abandoned
    code.push_back( 0 );

    const auto halt = uint16_t( code.size() - 1 );

    PocketOSVmInstance vm, other;
    const auto bytes = package( code, 512, halt, halt, exit );

    EXPECT_TRUE( vm.load( *os, "APPSTORE", bytes.data(), bytes.size(), nullptr, nullptr, allowed ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( disk.live );
    EXPECT_TRUE( os->app_launch( "HELLO" ) );
    EXPECT_EQ( vm.state(), PocketOSVmInstanceState::Exited );
    EXPECT_FALSE( disk.live );
    EXPECT_EQ( disk.releases, 1u );
    EXPECT_EQ( read32( vm.vm().memory + 64 ), 0u );
    EXPECT_FALSE( vm.abandon() );
    EXPECT_FALSE( vm.stop() );

    const auto noop = package( { 0 } );
    EXPECT_TRUE( other.load( *os, "HELLO", noop.data(), noop.size() ) );
    EXPECT_TRUE( other.start() );
    EXPECT_TRUE( other.abandon() );
    EXPECT_EQ( other.state(), PocketOSVmInstanceState::Exited );
    EXPECT_FALSE( other.update() );
    EXPECT_TRUE( os->app_launch( "APPSTORE" ) );
    EXPECT_TRUE( vm.load( *os, "APPSTORE", noop.data(), noop.size() ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( vm.stop() );
}
} // namespace contract_storage_tests
