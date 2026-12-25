//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - vm contract bridge
//

// Includes
#include "foundation/test.h"
#include "vm/vm.h"
#include "abi/contract_operations.h"
#include <vector>

struct PocketOSAbiAppHandle {
    unsigned reads = 0, writes = 0, draws = 0, invalidations = 0;
    PocketOSAbiStatus next_status = POCKETOS_ABI_OK;
    PocketOSAbiValue input{};
    PocketOSAbiValue output{};
    int32_t args[8] = {};
    char text[256] = {};
    unsigned contract_calls = 0;
    uint16_t operation = 0;
    uint8_t input_bytes[512] = {};
    size_t input_size = 0, output_capacity = 0, reported_size = 1;
    uint32_t now_us = 0xffffffffu, clock_step = 0, draw_us = 0;
    bool http_wait = false;
};


namespace {
using Bytes = std::vector<uint8_t>;
using Status = PocketOSVmStatus;

uint32_t le32( const uint8_t* p ) {
    return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8 ) | ( uint32_t( p[2] ) << 16 ) |
        ( uint32_t( p[3] ) << 24 );
}

void append16( Bytes& data, uint16_t n ) {
    data.push_back( static_cast<uint8_t>( n ) );
    data.push_back( static_cast<uint8_t>( n >> 8 ) );
}

Bytes package(
    const Bytes& code, uint16_t memory = 512, uint16_t update = 0, uint16_t event = 0, uint16_t exit = 0 ) {
    Bytes out = { 'P', 'V', 'M', '1' };
    append16( out, memory );
    append16( out, static_cast<uint16_t>( code.size() ) );
    append16( out, 0 );
    append16( out, update );
    append16( out, event );
    append16( out, exit );
    out.insert( out.end(), code.begin(), code.end() );
    return out;
}

bool load( PocketOSVm& vm, const Bytes& code, uint16_t mem = 512 ) {
    const auto p = package( code, mem );
    return pocket_os_vm_load( vm, p.data(), p.size() ) && pocket_os_vm_instantiate( vm );
}

void append_registry( Bytes& code, uint8_t op, uint16_t address ) {
    code.push_back( op );
    append16( code, address );
    code.insert( code.end(), { 5, 6, 'A', 'U', 'D', 'I', 'O', 'v', 'o', 'l', 'u', 'm', 'e' } );
}

void append_contract( Bytes& code, uint16_t operation, uint16_t input, uint16_t input_size, uint16_t output,
    uint16_t capacity, uint16_t result ) {
    code.push_back( 0x13 );
    for ( uint16_t w : { operation, input, input_size, output, capacity, result } )
        append16( code, w );
}

Bytes contract( uint16_t operation, uint16_t input = 0, uint16_t input_size = 3, uint16_t output = 8,
    uint16_t capacity = 4, uint16_t result = 16 ) {
    Bytes code;
    append_contract( code, operation, input, input_size, output, capacity, result );
    code.push_back( 0 );
    return code;
}

bool contract_policy( void* user, uint16_t operation ) {
    return !user || operation == *static_cast<const uint16_t*>( user );
}

PocketOSAbiStatus contract_callback( PocketOSAbiAppHandle* h, uint16_t operation, const uint8_t* input,
    size_t input_size, uint8_t* output, size_t capacity, size_t* written ) {
    ++h->contract_calls;
    h->operation = operation;
    h->input_size = input_size;
    h->output_capacity = capacity;
    memcpy( h->input_bytes, input, input_size );

    if ( h->http_wait && operation == POCKETOS_CONTRACT_HTTP_GET && input_size >= 4 )
        h->now_us += le32( input ) * 1000u;

    for ( size_t i = 0; i < capacity; ++i ) {
        EXPECT_EQ( output[i], 0u );
        output[i] = 0x42; // Deliberately fill the entire span, including unused tail.
    }

    *written = h->reported_size;
    return h->next_status;
}

uint32_t status_word( PocketOSAbiStatus s ) {
    return static_cast<uint32_t>( s );
}

bool equal( const char* actual, size_t count, const char* expected ) {
    return count == strlen( expected ) && memcmp( actual, expected, count ) == 0;
}

bool policy( void* user, bool write, const char* service, size_t sn, const char* key, size_t kn ) {
    return ( !write || ( user && *static_cast<const bool*>( user ) ) ) && equal( service, sn, "AUDIO" ) &&
        equal( key, kn, "volume" );
}

PocketOSAbiStatus svc_get(
    PocketOSAbiAppHandle* h, const char* s, size_t sn, const char* k, size_t kn, PocketOSAbiValue* out ) {
    EXPECT_TRUE( equal( s, sn, "AUDIO" ) && equal( k, kn, "volume" ) );
    EXPECT_EQ( out->struct_size, sizeof( *out ) );
    ++h->reads;
    if ( h->next_status == POCKETOS_ABI_OK ) *out = h->output;
    return h->next_status;
}

PocketOSAbiStatus svc_set(
    PocketOSAbiAppHandle* h, const char*, size_t, const char*, size_t, const PocketOSAbiValue* value ) {
    EXPECT_EQ( value->struct_size, sizeof( *value ) );
    h->input = *value;
    ++h->writes;
    return h->next_status;
}

uint32_t capabilities( PocketOSAbiAppHandle* ) {
    return 0x89abcdefu;
}

uint32_t millis( PocketOSAbiAppHandle* ) {
    return 123456789u;
}

uint32_t micros( PocketOSAbiAppHandle* h ) {
    h->now_us += h->clock_step;
    return h->now_us;
}

uint16_t width( PocketOSAbiAppHandle* ) {
    return 800;
}

uint16_t height( PocketOSAbiAppHandle* ) {
    return 480;
}

PocketOSAbiStatus millis64( PocketOSAbiAppHandle* h, uint64_t* out ) {
    *out = 0x1234567887654321ull;
    return h->next_status;
}

PocketOSAbiStatus micros64( PocketOSAbiAppHandle* h, uint64_t* out ) {
    *out = 0xfedcba9876543210ull;
    return h->next_status;
}

PocketOSAbiStatus invalidate( PocketOSAbiAppHandle* h ) {
    ++h->invalidations;
    return h->next_status;
}

PocketOSAbiStatus clear( PocketOSAbiAppHandle* h, uint16_t c ) {
    h->args[0] = c;
    ++h->draws;
    h->now_us += h->draw_us;
    return h->next_status;
}

PocketOSAbiStatus pixel( PocketOSAbiAppHandle* h, int32_t x, int32_t y, uint16_t c ) {
    h->args[0] = x;
    h->args[1] = y;
    h->args[2] = c;
    ++h->draws;
    return h->next_status;
}

PocketOSAbiStatus line( PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t x1, int32_t y1, uint16_t c ) {
    h->args[0] = x;
    h->args[1] = y;
    h->args[2] = x1;
    h->args[3] = y1;
    h->args[4] = c;
    ++h->draws;
    return h->next_status;
}

PocketOSAbiStatus rect( PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t w, int32_t ht, uint16_t c,
    uint32_t filled, int32_t r ) {
    h->args[0] = x;
    h->args[1] = y;
    h->args[2] = w;
    h->args[3] = ht;
    h->args[4] = c;
    h->args[5] = filled;
    h->args[6] = r;
    ++h->draws;
    return h->next_status;
}

PocketOSAbiStatus circle(
    PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t r, uint16_t c, uint32_t filled ) {
    h->args[0] = x;
    h->args[1] = y;
    h->args[2] = r;
    h->args[3] = c;
    h->args[4] = filled;
    ++h->draws;
    return h->next_status;
}

PocketOSAbiStatus draw_text(
    PocketOSAbiAppHandle* h, int32_t x, int32_t y, uint32_t sz, uint16_t c, const char* t, size_t n ) {
    h->args[0] = x;
    h->args[1] = y;
    h->args[2] = sz;
    h->args[3] = c;
    memcpy( h->text, t, n );
    h->text[n] = 0;
    ++h->draws;
    return h->next_status;
}

struct Host {
    PocketOSAbiAppHandle handle{};
    PocketOSAbiSystemApi system{ sizeof( system ), POCKETOS_APP_ABI_VERSION, capabilities, millis, micros,
        width, height, invalidate, nullptr, millis64, micros64 };
    PocketOSAbiServiceApi services{ sizeof( services ), POCKETOS_APP_ABI_VERSION, svc_get, svc_set };
    PocketOSAbiGraphicsApi graphics{
        sizeof( graphics ), POCKETOS_APP_ABI_VERSION, clear, pixel, line, rect, circle, draw_text };
    PocketOSAbiIoApi io{
        sizeof( io ), POCKETOS_APP_ABI_VERSION, nullptr, nullptr, nullptr, nullptr, nullptr };
    PocketOSAbiContractApi contracts{ sizeof( contracts ), POCKETOS_APP_ABI_VERSION, contract_callback };
    PocketOSApplicationAbi abi{
        sizeof( abi ), POCKETOS_APP_ABI_VERSION, &handle, &system, &services, &graphics, &io, &contracts };

    Host() {
        handle.output.struct_size = sizeof( handle.output );
        handle.output.type = POCKETOS_ABI_VALUE_INT;
        handle.output.int_value = 75;
    }

    Status run( PocketOSVm& vm ) { return pocket_os_vm_run( vm, abi, PocketOSVmLifecycle::Init ); }
};
}


TEST( LegacyAndOwnedPackage ) {
    auto p = package(
        { 1, 0x1f, 0xf8, 0, 2, 4, 0, 6, 0, 1, 0xff, 0xff, 5, 'H', 'e', 'l', 'l', 'o', 0, 3, 14, 0, 0 }, 16, 4,
        19, 19 );
    PocketOSVm vm;

    EXPECT_TRUE( pocket_os_vm_load( vm, p.data(), p.size() ) );
    EXPECT_TRUE( pocket_os_vm_instantiate( vm ) );
    p.assign( p.size(), 0xff ); // Caller may overwrite/release the source package.

    PocketOSVm copy = vm;
    memset( vm.code, 0xff, sizeof( vm.code ) ); // Copy has independent code.

    Host h;
    EXPECT_EQ( h.run( copy ), Status::Halted );
    EXPECT_EQ( h.handle.draws, 1u );
    EXPECT_EQ( h.handle.args[0], 0xf81f );
    EXPECT_EQ( pocket_os_vm_run( copy, h.abi, PocketOSVmLifecycle::Update ), Status::Halted );
    EXPECT_STREQ( h.handle.text, "Hello" );
    EXPECT_EQ( h.handle.args[0], 4 );
    EXPECT_EQ( h.handle.args[1], 6 );

    PocketOSAbiEvent event{};
    event.struct_size = sizeof( event );
    event.x = -2;
    EXPECT_EQ( pocket_os_vm_run( copy, h.abi, PocketOSVmLifecycle::Event, &event ), Status::Halted );
    EXPECT_EQ( copy.memory[14], 0xfe );
    EXPECT_EQ( copy.memory[15], 0xff );
}

TEST( TypedRegistryRoundtripAndExactMemoryLayout ) {
    Bytes code;
    append_registry( code, 4, 0 );
    append_registry( code, 5, 0 );
    code.push_back( 0 );

    PocketOSVm vm;
    Host h;
    const bool writable = true;

    for ( uint32_t type : { uint32_t( POCKETOS_ABI_VALUE_BOOL ), uint32_t( POCKETOS_ABI_VALUE_INT ),
              uint32_t( POCKETOS_ABI_VALUE_FLOAT ), uint32_t( POCKETOS_ABI_VALUE_STRING ) } ) {
        EXPECT_TRUE( load( vm, code, 44 ) );
        vm.service_policy = policy;
        vm.service_policy_user = const_cast<bool*>( &writable );
        h.handle.output = {};
        h.handle.output.struct_size = sizeof( PocketOSAbiValue );
        h.handle.output.type = type;
        h.handle.output.int_value = type == POCKETOS_ABI_VALUE_BOOL ? 1 : -123;
        h.handle.output.float_value = 2.5f;
        strcpy( h.handle.output.string_value, "ok" );
        EXPECT_EQ( h.run( vm ), Status::Halted );
        EXPECT_EQ( h.handle.input.type, type );

        uint8_t expected[POCKETOS_VM_VALUE_BYTES] = {};
        expected[0] = static_cast<uint8_t>( type );

        if ( type == POCKETOS_ABI_VALUE_BOOL ) {
            expected[4] = 1;
            EXPECT_EQ( h.handle.input.int_value, 1 );
        }

        if ( type == POCKETOS_ABI_VALUE_INT ) {
            expected[4] = 0x85;
            expected[5] = expected[6] = expected[7] = 0xff;
            EXPECT_EQ( h.handle.input.int_value, -123 );
        }

        if ( type == POCKETOS_ABI_VALUE_FLOAT ) {
            expected[6] = 0x20;
            expected[7] = 0x40;
            EXPECT_TRUE( h.handle.input.float_value == 2.5f );
        }

        if ( type == POCKETOS_ABI_VALUE_STRING ) {
            expected[4] = 'o';
            expected[5] = 'k';
            EXPECT_STREQ( h.handle.input.string_value, "ok" );
        }

        EXPECT_TRUE( memcmp( vm.memory, expected, sizeof( expected ) ) == 0 );
    }

    EXPECT_EQ( h.handle.reads, 4u );
    EXPECT_EQ( h.handle.writes, 4u );
}

TEST( RegistryConstPermissionAndHostResult ) {
    Bytes code{ 6, 0, 0, 2, 75, 0, 0, 0 };
    append_registry( code, 5, 0 );
    code.push_back( 0 );

    PocketOSVm vm;
    Host h;

    EXPECT_TRUE( load( vm, code, 44 ) );
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( h.handle.writes, 0u );
    EXPECT_TRUE( load( vm, code, 44 ) );
    vm.service_policy = policy;
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( h.handle.writes, 0u );

    bool writable = true;
    EXPECT_TRUE( load( vm, code, 44 ) );
    vm.service_policy = policy;
    vm.service_policy_user = &writable;
    h.handle.next_status = POCKETOS_ABI_BACKEND_FAILURE;
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_BACKEND_FAILURE );
    EXPECT_EQ( h.handle.input.int_value, 75 );
    EXPECT_TRUE( load( vm, code, 44 ) );
    vm.service_policy = policy;
    vm.service_policy_user = &writable;
    h.handle.next_status = POCKETOS_ABI_OK;
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_OK );
    EXPECT_EQ( h.handle.input.int_value, 75 );

    Bytes get;
    append_registry( get, 4, 0 );
    get.push_back( 0 );
    EXPECT_TRUE( load( vm, get, 44 ) );
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( h.handle.reads, 0u );
}

TEST( RegistryRejectsInvalidHostValuesAndMemoryCells ) {
    Bytes get;
    append_registry( get, 4, 0 );
    get.push_back( 0 );

    PocketOSVm vm;
    Host h;

    EXPECT_TRUE( load( vm, get, 44 ) );
    vm.service_policy = policy;
    h.handle.output.type = 99;
    EXPECT_EQ( h.run( vm ), Status::InvalidValue );
    EXPECT_EQ( le32( vm.memory ), 0u );
    EXPECT_TRUE( load( vm, get, 44 ) );
    vm.service_policy = policy;
    h.handle.output.type = POCKETOS_ABI_VALUE_STRING;
    memset( h.handle.output.string_value, 'x', sizeof( h.handle.output.string_value ) );
    EXPECT_EQ( h.run( vm ), Status::InvalidValue );
    EXPECT_TRUE( load( vm, get, 44 ) );
    vm.service_policy = policy;
    h.handle.output.type = POCKETOS_ABI_VALUE_BOOL;
    h.handle.output.int_value = 2;
    EXPECT_EQ( h.run( vm ), Status::InvalidValue );
    EXPECT_TRUE( load( vm, get, 44 ) );
    vm.service_policy = policy;
    h.handle.output.type = POCKETOS_ABI_VALUE_EMPTY;
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( le32( vm.memory ), 0u );

    Bytes set{ 6, 0, 0, 1, 1, 0, 0, 0, 9, 4, 0, 2, 0, 0, 0 }; // Malformed BOOL produced at runtime.
    append_registry( set, 5, 0 );
    set.push_back( 0 );

    bool writable = true;
    EXPECT_TRUE( load( vm, set, 44 ) );
    vm.service_policy = policy;
    vm.service_policy_user = &writable;
    EXPECT_EQ( h.run( vm ), Status::InvalidValue );
    EXPECT_EQ( h.handle.writes, 0u );
}

TEST( HostTableSizeVersionAndMissingCallbacks ) {
    PocketOSVm vm;
    Host h;

    EXPECT_TRUE( load( vm, { 1, 0, 0, 0 } ) );
    h.graphics.clear = nullptr;
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_TRUE( load( vm, { 1, 0, 0, 0 } ) );
    h.graphics.struct_size = 8;
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_TRUE( load( vm, { 1, 0, 0, 0 } ) );
    h.graphics.struct_size = sizeof( h.graphics );
    h.graphics.version = 0;
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_UNSUPPORTED_VERSION );
    EXPECT_TRUE( load( vm, { 0 } ) );
    h.abi.version = 0;
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_UNSUPPORTED_VERSION );
    EXPECT_EQ( h.handle.draws, 0u );
}

TEST( SystemGetAndArithmetic ) {
    PocketOSVm vm;
    Host h;

    EXPECT_TRUE( load( vm,
        { 7, 0, 0, 0, 7, 4, 0, 1, 7, 8, 0, 2, 7, 12, 0, 3, 7, 16, 0, 4, 8, 9, 20, 0, 1, 0, 0, 0, 10, 24, 0, 8,
            0, 20, 0, 11, 28, 0, 24, 0, 20, 0, 0 },
        32 ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( le32( vm.memory + 0 ), 0x89abcdefu );
    EXPECT_EQ( le32( vm.memory + 4 ), 123456789u );
    EXPECT_EQ( le32( vm.memory + 8 ), 0xffffffffu );
    EXPECT_EQ( le32( vm.memory + 12 ), 800u );
    EXPECT_EQ( le32( vm.memory + 16 ), 480u );
    EXPECT_EQ( le32( vm.memory + 24 ), 0u );
    EXPECT_EQ( le32( vm.memory + 28 ), 0xffffffffu );
    EXPECT_EQ( h.handle.invalidations, 1u );
}

TEST( SystemTime64AppendOnlyAndProviderFailures ) {
    PocketOSVm vm;
    Host h;

    EXPECT_TRUE( load( vm, { 18, 0, 0, 0, 18, 8, 0, 1, 0 }, 16 ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );

    const uint8_t expected[16] = {
        0x21, 0x43, 0x65, 0x87, 0x78, 0x56, 0x34, 0x12, 0x10, 0x32, 0x54, 0x76, 0x98, 0xba, 0xdc, 0xfe };
    EXPECT_TRUE( memcmp( vm.memory, expected, sizeof( expected ) ) == 0 );
    h.system.struct_size = POCKETOS_ABI_SYSTEM_V1_SIZE;
    EXPECT_TRUE( load( vm, { 7, 0, 0, 1, 0 }, 4 ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( le32( vm.memory ), 123456789u );
    EXPECT_TRUE( load( vm, { 18, 0, 0, 0, 0 }, 8 ) );
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_CAPABILITY_MISSING );

    // A provider may expose millis64 without the later micros64 slot.
    h.system.struct_size = offsetof( PocketOSAbiSystemApi, micros64 );
    EXPECT_TRUE( load( vm, { 18, 0, 0, 0, 0 }, 8 ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_TRUE( load( vm, { 18, 0, 0, 1, 0 }, 8 ) );
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_CAPABILITY_MISSING );
    h.system.struct_size = sizeof( h.system );
    h.system.millis64 = nullptr;
    EXPECT_TRUE( load( vm, { 18, 0, 0, 0, 0 }, 8 ) );
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_CAPABILITY_MISSING );
    h.handle.next_status = POCKETOS_ABI_BACKEND_FAILURE;
    EXPECT_TRUE( load( vm, { 18, 0, 0, 1, 0 }, 8 ) );
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_BACKEND_FAILURE );
    EXPECT_EQ( le32( vm.memory ), 0u ); // provider failure does not alter memory
    EXPECT_FALSE( load( vm, { 18, 0, 0, 2, 0 }, 8 ) );
    EXPECT_EQ( vm.status, Status::InvalidInstruction );
    EXPECT_FALSE( load( vm, { 18, 1, 0, 1, 0 }, 8 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
}

TEST( BranchTargetsAndInstructionBudget ) {
    PocketOSVm vm;
    Host h;

    // 0: const=0; 7: JZ 15; 12: clear; 15: HALT
    Bytes code{ 9, 0, 0, 0, 0, 0, 0, 13, 0, 0, 15, 0, 1, 0, 0, 0 };

    EXPECT_TRUE( load( vm, code, 4 ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( h.handle.draws, 0u );
    code[3] = 1;
    EXPECT_TRUE( load( vm, code, 4 ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( h.handle.draws, 1u );
    EXPECT_TRUE( load( vm, { 12, 0, 0 }, 0 ) );
    vm.budget = 3;
    EXPECT_EQ( h.run( vm ), Status::BudgetExceeded );
    EXPECT_EQ( vm.instructions_executed, 3u );
    EXPECT_EQ( vm.last_pc, 0u );
    EXPECT_EQ( vm.last_opcode, 12u );
    EXPECT_TRUE( load( vm, { 12, 0, 0 }, 0 ) );
    vm.budget = 0xffffffffu;
    EXPECT_EQ( h.run( vm ), Status::BudgetExceeded );
    EXPECT_TRUE( load( vm, { 0 } ) );
    vm.budget = 0;
    EXPECT_EQ( h.run( vm ), Status::BudgetExceeded );
}

TEST( GraphicsDispatchAndArguments ) {
    PocketOSVm vm;
    Host h;

    EXPECT_TRUE( load( vm, { 14, 0xfe, 0xff, 3, 0, 0, 0xf8, 0 } ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( h.handle.args[0], -2 );
    EXPECT_EQ( h.handle.args[1], 3 );
    EXPECT_EQ( h.handle.args[2], 0xf800 );
    EXPECT_TRUE( load( vm, { 15, 1, 0, 2, 0, 3, 0, 4, 0, 0x1f, 0, 0 } ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( h.handle.args[0], 1 );
    EXPECT_EQ( h.handle.args[3], 4 );
    EXPECT_EQ( h.handle.args[4], 0x1f );
    EXPECT_TRUE( load( vm, { 16, 1, 0, 2, 0, 6, 0, 8, 0, 0, 0xf8, 1, 2, 0, 0 } ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( h.handle.args[2], 6 );
    EXPECT_EQ( h.handle.args[3], 8 );
    EXPECT_EQ( h.handle.args[5], 1 );
    EXPECT_EQ( h.handle.args[6], 2 );
    EXPECT_TRUE( load( vm, { 17, 2, 0, 3, 0, 4, 0, 0xe0, 7, 0, 0 } ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( h.handle.args[2], 4 );
    EXPECT_EQ( h.handle.args[3], 0x7e0 );
    EXPECT_EQ( h.handle.args[4], 0 );
    EXPECT_EQ( h.handle.draws, 4u );
}

TEST( MalformedInstructionStreamsAndStaticMemoryBounds ) {
    PocketOSVm vm;
    EXPECT_FALSE( load( vm, { 0, 0xff } ) );
    EXPECT_EQ( vm.status, Status::InvalidInstruction );
    EXPECT_FALSE( load( vm, { 1, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidPackage );
    EXPECT_FALSE( load( vm, { 1, 0, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidPackage ); // no fallthrough
    EXPECT_FALSE( load( vm, { 12, 1, 0, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidPackage );
    EXPECT_FALSE( load( vm, { 12, 9, 0, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidPackage );

    auto p = package( { 1, 0, 0, 0 }, 0, 1 );
    EXPECT_FALSE( pocket_os_vm_load( vm, p.data(), p.size() ) );
    EXPECT_EQ( vm.status, Status::InvalidPackage );
    EXPECT_FALSE( load( vm, { 3, 3, 0, 0 }, 4 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, { 6, 0, 0, 1, 2, 0, 0, 0, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidValue );
    EXPECT_FALSE( load( vm, { 6, 0, 0, 3, 0, 0, 0x80, 0x7f, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidValue );
    EXPECT_FALSE( load( vm, { 6, 0, 0, 4, 40, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidValue );
    EXPECT_FALSE( load( vm, { 6, 0, 0, 4, 1, 0, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidValue );
    EXPECT_FALSE( load( vm, { 4, 0, 0, 0, 1, 'x', 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidInstruction );
    EXPECT_FALSE( load( vm, { 4, 0, 0, 1, 1, 'x', 0, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidInstruction );
    EXPECT_FALSE( load( vm, { 7, 0, 0, 5, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidInstruction );
    EXPECT_FALSE( load( vm, { 7, 1, 0, 0, 0 }, 4 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, { 17, 0, 0, 0, 0, 1, 0x10, 0, 0, 1, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidValue ); // radius 4097
    EXPECT_FALSE( load( vm, { 2, 0, 0, 0, 0, 3, 0, 0, 0, 0 } ) );
    EXPECT_EQ( vm.status, Status::InvalidInstruction );
}

TEST( TruncatedPackagesAndInvalidLifecycle ) {
    PocketOSVm vm;
    Host h;
    auto p = package( { 6, 0, 0, 4, 2, 'O', 'K', 0 }, 44 );

    for ( size_t n = 0; n < p.size(); ++n )
        EXPECT_FALSE( pocket_os_vm_load( vm, p.data(), n ) );

    EXPECT_TRUE( pocket_os_vm_load( vm, p.data(), p.size() ) );
    EXPECT_EQ(
        pocket_os_vm_run( vm, h.abi, static_cast<PocketOSVmLifecycle>( 255 ) ), Status::InvalidPackage );
    EXPECT_TRUE( load( vm, { 0 } ) );

    PocketOSAbiEvent event{};
    event.struct_size = 0;
    EXPECT_EQ( pocket_os_vm_run( vm, h.abi, PocketOSVmLifecycle::Event, &event ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_INVALID_ARGUMENT );
}

TEST( ContractInstructionDispatchEveryFrozenOperationAndPrivilege ) {
    PocketOSVm vm;
    Host h;
    unsigned calls = 0, privileged = 0;

    for ( uint16_t op = 1; op <= POCKETOS_CONTRACT_OPERATION_COUNT; ++op ) {
        EXPECT_TRUE( load( vm, contract( op ), 24 ) );
        memset( vm.memory, 0xee, 24 );
        EXPECT_EQ( h.run( vm ), Status::Halted );
        EXPECT_EQ( le32( vm.memory + 16 ), status_word( POCKETOS_ABI_PERMISSION_DENIED ) );
        EXPECT_EQ( le32( vm.memory + 20 ), 0u );
        EXPECT_EQ( h.handle.contract_calls, calls );
        EXPECT_EQ( le32( vm.memory + 8 ), 0u );
        EXPECT_TRUE( load( vm, contract( op ), 24 ) );
        memset( vm.memory, 0xee, 24 );
        vm.contract_policy = contract_policy;
        vm.memory[0] = 0x12;
        vm.memory[1] = 0x34;
        vm.memory[2] = 0x56;
        EXPECT_EQ( h.run( vm ), Status::Halted );

        if ( pocketos_contract_operation_privileged( op ) ) {
            ++privileged;
            EXPECT_EQ( h.handle.contract_calls, calls );
            EXPECT_EQ( le32( vm.memory + 16 ), status_word( POCKETOS_ABI_PERMISSION_DENIED ) );
            EXPECT_EQ( le32( vm.memory + 20 ), 0u );
            EXPECT_EQ( le32( vm.memory + 8 ), 0u );
        } else if ( op == POCKETOS_CONTRACT_HTTP_GET ) {
            // HTTP's time-bearing input is validated before dispatch. The
            // generic three-byte fixture is intentionally not a valid request.
            EXPECT_EQ( h.handle.contract_calls, calls );
            EXPECT_EQ( le32( vm.memory + 16 ), status_word( POCKETOS_ABI_INVALID_ARGUMENT ) );
            EXPECT_EQ( le32( vm.memory + 20 ), 0u );
        } else {
            EXPECT_EQ( h.handle.contract_calls, ++calls );
            EXPECT_EQ( h.handle.operation, op );
            EXPECT_EQ( h.handle.input_size, 3u );
            EXPECT_EQ( h.handle.output_capacity, 4u );
            EXPECT_EQ( h.handle.input_bytes[0], 0x12u );
            EXPECT_EQ( h.handle.input_bytes[1], 0x34u );
            EXPECT_EQ( h.handle.input_bytes[2], 0x56u );
            EXPECT_EQ( le32( vm.memory + 16 ), status_word( POCKETOS_ABI_OK ) );
            EXPECT_EQ( le32( vm.memory + 20 ), 1u );
            EXPECT_EQ( le32( vm.memory + 8 ), 0x42u );
        }

        EXPECT_EQ( vm.memory[0], 0x12u );
        EXPECT_EQ( vm.memory[1], 0x34u );
        EXPECT_EQ( vm.memory[2], 0x56u );
        EXPECT_EQ( vm.memory[7], 0xeeu );
        EXPECT_EQ( vm.memory[12], 0xeeu );
    }

    EXPECT_EQ( privileged, 8u );
    EXPECT_EQ( calls, 78u ); // The remaining (HTTP) route is tested with a valid request below.
}

TEST( ContractInstructionBoundsAndUnknownIds ) {
    PocketOSVm vm;
    Host h;
    const uint16_t op = POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_X;

    for ( uint16_t bad :
        { uint16_t( 0 ), uint16_t( POCKETOS_CONTRACT_OPERATION_COUNT + 1 ), uint16_t( 0xffff ) } ) {
        EXPECT_FALSE( load( vm, contract( bad ), 24 ) );
        EXPECT_EQ( vm.status, Status::InvalidInstruction );
    }

    const auto code = contract( op );

    for ( size_t n = 1; n < code.size(); ++n ) {
        EXPECT_FALSE( load( vm, Bytes( code.begin(), code.begin() + n ), 24 ) );
        EXPECT_EQ( vm.status, Status::InvalidPackage );
    }

    EXPECT_FALSE( load( vm, contract( op, 0xffff, 0 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 22, 3 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 0, 0xffff ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 0, 3, 23, 2 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 0, 3, 8, 4, 17 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 0, 3, 2, 4 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 15, 3, 8, 4 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 0, 3, 13, 4 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, contract( op, 0, 3, 8, 4, 9 ), 24 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );

    // Empty spans may coincide with the fixed status cell, or point to the exact end.
    EXPECT_TRUE( load( vm, contract( op, 0, 0, 24, 0, 0 ), 24 ) );
    vm.contract_policy = contract_policy;
    h.handle.reported_size = 0;
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( h.handle.input_size, 0u );
    EXPECT_EQ( h.handle.output_capacity, 0u );
    EXPECT_EQ( le32( vm.memory ), status_word( POCKETOS_ABI_OK ) );

    // Runtime checks follow the exact same decoder as load-time checks.
    EXPECT_TRUE( load( vm, code, 24 ) );
    vm.contract_policy = contract_policy;
    vm.code[7] = 0xff;
    vm.code[8] = 0xff; // Corrupted output address.
    EXPECT_EQ( h.run( vm ), Status::MemoryBounds );
    EXPECT_EQ( h.handle.contract_calls, 1u );
}

TEST( ContractInstructionRecoverableFailuresAndLegacyAbi ) {
    PocketOSVm vm;
    Host h;
    const uint16_t operation = POCKETOS_CONTRACT_AUDIO_AVAILABLE;
    const auto code = contract( operation );
    auto setup = [&]() {
        EXPECT_TRUE( load( vm, code, 24 ) );
        vm.contract_policy = contract_policy;
        memset( vm.memory, 0xaa, 24 );
    };
    auto failure = [&]( PocketOSAbiStatus status ) {
        EXPECT_EQ( h.run( vm ), Status::Halted );
        EXPECT_EQ( vm.host_status, POCKETOS_ABI_OK );
        EXPECT_EQ( le32( vm.memory + 16 ), status_word( status ) );
        EXPECT_EQ( le32( vm.memory + 20 ), 0u );
        EXPECT_EQ( le32( vm.memory + 8 ), 0u );
        EXPECT_EQ( vm.memory[7], 0xaau );
        EXPECT_EQ( vm.memory[12], 0xaau );
    };

    h.abi.struct_size = POCKETOS_APP_ABI_V1_SIZE;
    EXPECT_EQ( pocketos_application_abi_validate( &h.abi ), POCKETOS_ABI_OK );
    EXPECT_TRUE( load( vm, { 1, 0, 0, 0 } ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    setup();
    failure( POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( h.handle.contract_calls, 0u );
    h.abi.struct_size = sizeof( h.abi );
    h.abi.contracts = nullptr;
    setup();
    failure( POCKETOS_ABI_CAPABILITY_MISSING );
    h.abi.contracts = &h.contracts;
    h.contracts.struct_size = 8;
    setup();
    failure( POCKETOS_ABI_INVALID_ARGUMENT );
    h.contracts.struct_size = sizeof( h.contracts );
    h.contracts.version = 0;
    setup();
    failure( POCKETOS_ABI_UNSUPPORTED_VERSION );
    h.contracts.version = POCKETOS_APP_ABI_VERSION;
    h.contracts.call = nullptr;
    setup();
    failure( POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( h.handle.contract_calls, 0u );
    h.contracts.call = contract_callback;

    uint16_t other = POCKETOS_CONTRACT_AUDIO_WRITE;
    setup();
    vm.contract_policy_user = &other;
    failure( POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( h.handle.contract_calls, 0u );

    for ( PocketOSAbiStatus status :
        { POCKETOS_ABI_INVALID_ARGUMENT, POCKETOS_ABI_PERMISSION_DENIED, POCKETOS_ABI_CAPABILITY_MISSING,
            POCKETOS_ABI_BUFFER_TOO_SMALL, POCKETOS_ABI_NOT_FOUND, POCKETOS_ABI_BACKEND_FAILURE } ) {
        h.handle.next_status = status;
        setup();
        failure( status );
    }

    h.handle.next_status = POCKETOS_ABI_OK;
    h.handle.reported_size = 5;
    setup();
    failure( POCKETOS_ABI_BACKEND_FAILURE );
    h.handle.reported_size = static_cast<size_t>( -1 );
    setup();
    failure( POCKETOS_ABI_BACKEND_FAILURE );
    EXPECT_EQ( h.handle.contract_calls, 8u );

    // A caller can branch on explicit contract error status and continue.
    Bytes branch;
    append_contract( branch, operation, 0, 0, 0, 0, 0 );
    branch.insert( branch.end(), { 0x0d, 0, 0, 25, 0, 0x09, 8, 0, 0x34, 0x12, 0, 0, 0 } );
    EXPECT_TRUE( load( vm, branch, 12 ) );
    vm.contract_policy = contract_policy;
    h.handle.reported_size = 0;
    h.handle.next_status = POCKETOS_ABI_CAPABILITY_MISSING;
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( le32( vm.memory + 8 ), 0x1234u );
    EXPECT_TRUE( load( vm, branch, 12 ) );
    vm.contract_policy = contract_policy;
    h.handle.next_status = POCKETOS_ABI_OK;
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( le32( vm.memory + 8 ), 0u );
}

TEST( U8GetPackedByteZeroExtensionAndAliasing ) {
    PocketOSVm vm;
    Host h;

    // Maximum valid source and destination, with source inside the destination.
    EXPECT_TRUE( load( vm, { 0x14, 0xfc, 1, 0xff, 1, 0 } ) );
    vm.memory[507] = 0x42;
    vm.memory[508] = 0xaa;
    vm.memory[509] = 0xbb;
    vm.memory[510] = 0xcc;
    vm.memory[511] = 0xfe;
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( le32( vm.memory + 508 ), 0xfeu );
    EXPECT_EQ( vm.memory[507], 0x42u );
    EXPECT_TRUE( load( vm, { 0x14, 0, 0, 4, 0, 0 }, 5 ) );
    vm.memory[4] = 0x80;
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_EQ( le32( vm.memory ), 0x80u );
    EXPECT_EQ( vm.memory[4], 0x80u );
    EXPECT_FALSE( load( vm, { 0x14, 0xfd, 1, 0xff, 1, 0 } ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, { 0x14, 0xfc, 1, 0, 2, 0 } ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_FALSE( load( vm, { 0x14, 0, 0, 0 }, 4 ) );
    EXPECT_EQ( vm.status, Status::InvalidPackage );
    EXPECT_TRUE( load( vm, { 0x14, 0, 0, 0, 0, 0 }, 4 ) );
    vm.code[3] = 4; // Runtime source check also rejects the one-past-end pointer.
    EXPECT_EQ( h.run( vm ), Status::MemoryBounds );
}


TEST( WallClockBudgetStopsDrawLoopAndSurvivesTimerWrap ) {
    PocketOSVm vm;
    Host h;

    h.handle.now_us = 0xfffffff0u;
    h.handle.draw_us = 2000;

    // Two clears consume the 4 ms slice. The third may never run.
    EXPECT_TRUE( load( vm, { 1, 0, 0, 1, 0, 0, 1, 0, 0, 0 } ) );
    vm.time_budget_us = 60000000u; // A caller cannot raise the maximum.
    EXPECT_EQ( h.run( vm ), Status::TimeBudgetExceeded );
    EXPECT_EQ( h.handle.draws, 2u );
    EXPECT_EQ( vm.elapsed_us, 4000u );
    EXPECT_EQ( vm.last_pc, 3u );
    EXPECT_EQ( vm.last_opcode, 1u );
    EXPECT_EQ( vm.instructions_executed, 2u );
    EXPECT_TRUE( vm.clock_available );

    // A failed VM is not runnable until revalidated or reloaded.
    EXPECT_EQ( h.run( vm ), Status::TimeBudgetExceeded );
    EXPECT_EQ( h.handle.draws, 2u );
    EXPECT_TRUE( load( vm, { 1, 0, 0, 0 } ) );
    vm.time_budget_us = 1000;
    EXPECT_EQ( h.run( vm ), Status::TimeBudgetExceeded );
    EXPECT_EQ( vm.elapsed_us, 2000u ); // Native callbacks are not preempted.
    EXPECT_EQ( vm.instructions_executed, 1u );

    // Pure loops are sampled periodically; they still have an instruction cap.
    h.handle.clock_step = 1000;
    EXPECT_TRUE( load( vm, { 12, 0, 0 }, 0 ) );
    EXPECT_EQ( h.run( vm ), Status::TimeBudgetExceeded );
    EXPECT_EQ( vm.instructions_executed, 48u );
    EXPECT_EQ( vm.last_opcode, 12u );
}

TEST( HttpGetsOnlyRemainingMillisecondsWithoutMutatingGuestInput ) {
    PocketOSVm vm;
    Host h;
    constexpr uint16_t op = POCKETOS_CONTRACT_HTTP_GET;
    const uint8_t input[] = { 0xe8, 3, 0, 0, 'h', 't', 't', 'p', ':', '/', '/', 'x' };
    Bytes loop;

    append_contract( loop, op, 0, sizeof( input ), 16, 8, 24 );
    loop.insert( loop.end(), { 12, 0, 0 } );

    EXPECT_TRUE( load( vm, loop ) );
    vm.contract_policy = contract_policy;
    memcpy( vm.memory, input, sizeof( input ) );
    h.handle.http_wait = true;
    EXPECT_EQ( h.run( vm ), Status::TimeBudgetExceeded );
    EXPECT_EQ( h.handle.contract_calls, 1u );
    EXPECT_EQ( le32( h.handle.input_bytes ), 4u );
    EXPECT_EQ( vm.elapsed_us, 4000u );
    EXPECT_EQ( vm.last_pc, 0u );
    EXPECT_EQ( vm.last_opcode, 0x13u );
    EXPECT_EQ( vm.instructions_executed, 1u );
    EXPECT_TRUE( memcmp( vm.memory, input, sizeof( input ) ) == 0 );

    // A sub-millisecond remainder cannot be rounded up into another call.
    Bytes after_draw = { 1, 0, 0 };
    append_contract( after_draw, op, 0, sizeof( input ), 16, 8, 24 );
    after_draw.push_back( 0 );
    EXPECT_TRUE( load( vm, after_draw ) );
    vm.contract_policy = contract_policy;
    memcpy( vm.memory, input, sizeof( input ) );
    h.handle.draw_us = 3501;
    EXPECT_EQ( h.run( vm ), Status::TimeBudgetExceeded );
    EXPECT_EQ( h.handle.contract_calls, 1u );
    EXPECT_EQ( le32( vm.memory + 24 ), status_word( POCKETOS_ABI_BACKEND_FAILURE ) );
    EXPECT_EQ( vm.last_pc, 3u );
    EXPECT_EQ( vm.instructions_executed, 2u );

    // Missing time source never starts a native request; pure code still runs.
    h.system.micros = nullptr;
    h.system.millis = nullptr;
    EXPECT_TRUE( load( vm, contract( op, 0, sizeof( input ), 16, 8, 24 ) ) );
    vm.contract_policy = contract_policy;
    memcpy( vm.memory, input, sizeof( input ) );
    EXPECT_EQ( h.run( vm ), Status::Halted );
    EXPECT_FALSE( vm.clock_available );
    EXPECT_EQ( h.handle.contract_calls, 1u );
    EXPECT_EQ( le32( vm.memory + 24 ), status_word( POCKETOS_ABI_CAPABILITY_MISSING ) );
    EXPECT_TRUE( load( vm, { 1, 0, 0, 0 } ) );
    EXPECT_EQ( h.run( vm ), Status::HostFailure );
    EXPECT_EQ( vm.host_status, POCKETOS_ABI_CAPABILITY_MISSING );
}

TEST( EventGetFullFieldsAndDiagnostics ) {
    PocketOSVm vm;
    Host h;
    Bytes code;

    for ( uint8_t selector = 0; selector < 6; ++selector )
        code.insert( code.end(), { 0x15, uint8_t( 4 * selector ), 0, selector } );

    code.push_back( 0 );
    EXPECT_TRUE( load( vm, code, 24 ) );

    PocketOSAbiEvent event{};
    event.struct_size = sizeof( event );
    event.type = 0x12345678;
    event.x = -32768;
    event.y = 32767;
    event.dx = -3;
    event.dy = 42;
    event.duration_ms = 0xfedcba98;

    const uint32_t expected[] = { 0x12345678, uint32_t( -32768 ), 32767, uint32_t( -3 ), 42, 0xfedcba98 };

    EXPECT_EQ( pocket_os_vm_run( vm, h.abi, PocketOSVmLifecycle::Event, &event ), Status::Halted );

    for ( unsigned i = 0; i < 6; ++i )
        EXPECT_EQ( le32( vm.memory + i * 4 ), expected[i] );

    EXPECT_EQ( vm.instructions_executed, 7u );
    EXPECT_EQ( vm.last_pc, 24u );
    EXPECT_EQ( vm.last_opcode, 0u );
    EXPECT_EQ( h.run( vm ), Status::Halted );

    for ( unsigned i = 0; i < 6; ++i )
        EXPECT_EQ( le32( vm.memory + i * 4 ), 0u );

    EXPECT_FALSE( load( vm, { 0, 0x15, 0, 0, 6, 0 }, 4 ) );
    EXPECT_EQ( vm.status, Status::InvalidInstruction );
    EXPECT_EQ( vm.last_pc, 1u );
    EXPECT_EQ( vm.last_opcode, 0x15u );
    EXPECT_EQ( vm.instructions_executed, 0u );
    EXPECT_FALSE( load( vm, { 0x15, 1, 0, 0, 0 }, 4 ) );
    EXPECT_EQ( vm.status, Status::MemoryBounds );
    EXPECT_TRUE( load( vm, { 9, 0, 0, 0, 0, 0, 0, 0x15, 0, 0, 0, 0 }, 4 ) );
    vm.code[10] = 6;
    EXPECT_EQ( h.run( vm ), Status::InvalidInstruction );
    EXPECT_EQ( vm.last_pc, 7u );
    EXPECT_EQ( vm.last_opcode, 0x15u );
    EXPECT_EQ( vm.instructions_executed, 1u );
}

int main() {
    return run_tests();
}
