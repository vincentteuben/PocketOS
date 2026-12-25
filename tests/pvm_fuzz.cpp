//
//  ##### #   # ##### #####
//  #     #   #    #     #
//  ####  #   #   #     #
//  #     #   #  #     #
//  #      ###  ##### #####
//
//  PocketOS - PVM1 fuzz and differential checks
//

// Includes
#include "vm/vm.h"
#include "abi/contract_operations.h"
#include <chrono>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct PocketOSAbiAppHandle {
    uint32_t clock = 0;
    uint32_t calls = 0;
    uint32_t mode = 0;
};


namespace {

constexpr uint32_t default_seed = 0x451acc01u;
uint32_t seed = default_seed;
uint32_t run_seed = default_seed;
uint64_t cases = 0;

uint32_t random32() {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

void check( bool ok, const char* message ) {
    if ( !ok ) {
        fprintf( stderr, "PVM1 fuzz: %s (seed=%08x, rng state=%08x, completed=%llu)\n", message,
            unsigned( run_seed ), unsigned( seed ), static_cast<unsigned long long>( cases ) );
        abort();
    }
}

struct Package {
    uint8_t bytes[POCKETOS_VM_CODE_BYTES] = { 'P', 'V', 'M', '1', 0, 2 };
    size_t size = POCKETOS_VM_HEADER_BYTES;

    void byte( uint8_t value ) {
        check( size < sizeof( bytes ), "test assembler overflow" );
        bytes[size++] = value;
    }

    void word( uint16_t value ) {
        byte( uint8_t( value ) );
        byte( uint8_t( value >> 8 ) );
    }

    void dword( uint32_t value ) {
        word( uint16_t( value ) );
        word( uint16_t( value >> 16 ) );
    }

    void finish() {
        const size_t code = size - POCKETOS_VM_HEADER_BYTES;
        bytes[6] = uint8_t( code );
        bytes[7] = uint8_t( code >> 8 );
    }
};

uint32_t read32( const uint8_t* data ) {
    return uint32_t( data[0] ) | ( uint32_t( data[1] ) << 8 ) | ( uint32_t( data[2] ) << 16 ) |
        ( uint32_t( data[3] ) << 24 );
}

uint32_t micros( PocketOSAbiAppHandle* h ) {
    return h->clock++;
}

bool allow( void*, uint16_t ) {
    return true;
}

// The provider respects capacity, but may claim more bytes or fail after writing.
PocketOSAbiStatus hostile( PocketOSAbiAppHandle* h, uint16_t operation, const uint8_t*, size_t, uint8_t* out,
    size_t capacity, size_t* written ) {
    check( !pocketos_contract_operation_privileged( operation ), "privileged call reached provider" );
    ++h->calls;
    memset( out, 0x5a, capacity );
    *written = h->mode == 0 ? capacity / 2 : capacity + 1;
    return h->mode == 2 ? POCKETOS_ABI_BACKEND_FAILURE : POCKETOS_ABI_OK;
}

struct Fixture {
    PocketOSAbiAppHandle handle{};
    PocketOSAbiSystemApi system{};
    PocketOSAbiServiceApi services{};
    PocketOSAbiGraphicsApi graphics{};
    PocketOSAbiIoApi io{};
    PocketOSAbiContractApi contracts{};
    PocketOSApplicationAbi abi{};

    Fixture() {
        system.struct_size = sizeof( system );
        system.version = POCKETOS_APP_ABI_VERSION;
        system.micros = micros;
        services.struct_size = sizeof( services );
        services.version = POCKETOS_APP_ABI_VERSION;
        graphics.struct_size = sizeof( graphics );
        graphics.version = POCKETOS_APP_ABI_VERSION;
        io.struct_size = sizeof( io );
        io.version = POCKETOS_APP_ABI_VERSION;
        contracts.struct_size = sizeof( contracts );
        contracts.version = POCKETOS_APP_ABI_VERSION;
        contracts.call = hostile;
        abi = { sizeof( abi ), POCKETOS_APP_ABI_VERSION, &handle, &system, &services, &graphics, &io,
            &contracts };
    }
};

// Independently compute arithmetic in eight cells, including alias and wraparound.
void arithmetic( Fixture& f ) {
    Package p;
    uint32_t expected[8] = {};

    for ( unsigned i = 0; i < 32; ++i ) {
        const unsigned dest = random32() % 8;
        const unsigned a = random32() % 8;
        const unsigned b = random32() % 8;
        const unsigned op = random32() % 3;

        p.byte( uint8_t( 9 + op ) );
        p.word( uint16_t( dest * 4 ) );

        if ( op == 0 ) {
            expected[dest] = random32();
            p.dword( expected[dest] );
        } else {
            p.word( uint16_t( a * 4 ) );
            p.word( uint16_t( b * 4 ) );
            expected[dest] = op == 1 ? expected[a] + expected[b] : expected[a] - expected[b];
        }
    }

    p.byte( 0 );
    p.finish();

    PocketOSVm vm;
    check( pocket_os_vm_load( vm, p.bytes, p.size ), "valid package rejected" );
    check( pocket_os_vm_instantiate( vm ), "instantiate failed" );
    check( pocket_os_vm_run( vm, f.abi, PocketOSVmLifecycle::Update ) == PocketOSVmStatus::Halted,
        "valid arithmetic did not halt" );

    for ( unsigned i = 0; i < 8; ++i )
        check( read32( vm.memory + i * 4 ) == expected[i], "arithmetic mismatch" );

    // A package can be damaged after validation. Runtime must still validate.
    const size_t corrupt = random32() % ( p.size - POCKETOS_VM_HEADER_BYTES );
    vm.code[corrupt] = uint8_t( random32() );
    pocket_os_vm_run( vm, f.abi, PocketOSVmLifecycle::Update );
}

// Exercise malformed bytecode both before and after the package loader.
void malformed( Fixture& f ) {
    Package p;
    p.size += random32() % 300 + 1;

    for ( size_t i = POCKETOS_VM_HEADER_BYTES; i < p.size; ++i )
        p.bytes[i] = uint8_t( random32() );

    p.finish();
    if ( random32() & 1 ) p.bytes[random32() % p.size] ^= uint8_t( random32() );

    PocketOSVm vm;

    if ( pocket_os_vm_load( vm, p.bytes, p.size ) && pocket_os_vm_instantiate( vm ) )
        pocket_os_vm_run( vm, f.abi, PocketOSVmLifecycle::Event );
}

// Check default deny and bounded result spans against deliberately bad replies.
void contract( Fixture& f ) {
    Package p;

    // Avoid HTTP here; its timeout fields and timing are covered by targeted tests.
    uint16_t operation = uint16_t( random32() % POCKETOS_CONTRACT_OPERATION_COUNT + 1 );

    if ( operation == POCKETOS_CONTRACT_HTTP_GET ) operation = POCKETOS_CONTRACT_TIMER_MICROS;

    const uint16_t capacity = uint16_t( random32() % 256 );
    const bool authorized = ( random32() & 1 ) != 0;

    p.byte( 0x13 );
    p.word( operation );
    p.word( 0 );
    p.word( 16 );
    p.word( 32 );
    p.word( capacity );
    p.word( 504 );
    p.byte( 0 );
    p.finish();

    PocketOSVm vm;
    check( pocket_os_vm_load( vm, p.bytes, p.size ), "contract package rejected" );
    check( pocket_os_vm_instantiate( vm ), "contract instantiate failed" );
    if ( authorized ) vm.contract_policy = allow;

    f.handle.calls = 0;
    f.handle.mode = random32() % 3;
    check( pocket_os_vm_run( vm, f.abi, PocketOSVmLifecycle::Update ) == PocketOSVmStatus::Halted,
        "contract did not halt" );

    const bool called = authorized && !pocketos_contract_operation_privileged( operation );
    check( f.handle.calls == unsigned( called ), "contract policy mismatch" );

    const uint32_t written = called && f.handle.mode == 0 ? capacity / 2 : 0;
    check( read32( vm.memory + 508 ) == written, "provider length mismatch" );

    for ( size_t i = 0; i < capacity; ++i )
        check( vm.memory[32 + i] == ( i < written ? 0x5a : 0 ), "invalid output byte exposed" );

    check( vm.memory[31] == 0 && vm.memory[32 + capacity] == 0, "output guard changed" );
}

// Keep each test run reproducible and reject accidental zero-state PRNG runs.
bool argument( const char* text, uint32_t& result ) {
    char* end = nullptr;
    errno = 0;

    const unsigned long value = strtoul( text, &end, 0 );

    if ( errno || *text < '0' || *text > '9' || *end || value > UINT32_MAX ) return false;
    result = static_cast<uint32_t>( value );
    return true;
}

} // namespace


int main( int argc, char** argv ) {
    uint32_t seconds = 0;
    uint32_t initial_seed = default_seed;

    if ( argc > 3 || ( argc > 1 && !argument( argv[1], seconds ) ) ||
        ( argc > 2 && !argument( argv[2], initial_seed ) ) || !initial_seed || seconds > 3600 ) {
        fprintf( stderr, "Usage: pvm_fuzz [seconds: 0..3600] [non-zero seed]\n" );
        return 2;
    }

    seed = run_seed = initial_seed;

    const auto start = std::chrono::steady_clock::now();
    Fixture f;

    do {
        arithmetic( f );
        ++cases;
        malformed( f );
        ++cases;
        contract( f );
        ++cases;
    } while ( cases < 12288 ||
        ( seconds && std::chrono::steady_clock::now() - start < std::chrono::seconds( seconds ) ) );

    printf( "PVM1 fuzz: %llu cases PASS (seed=0x%08x; arithmetic, malformed packages, hostile bridge)\n",
        static_cast<unsigned long long>( cases ), unsigned( initial_seed ) );
    return 0;
}
