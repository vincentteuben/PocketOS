//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - pvm contract examples
//

// Includes
#include "foundation/test.h"
#include "abi/contract_operations.h"
#include "vm/vm.h"

#include <initializer_list>
#include "pvm_contract_example_data.h"

using pvm_contract_example_data::Example;
using pvm_contract_example_data::examples;

struct PocketOSAbiAppHandle {
    const Example* example;
    unsigned calls;
};


namespace {
uint32_t le32( const uint8_t* p ) {
    return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8 ) | ( uint32_t( p[2] ) << 16 ) |
        ( uint32_t( p[3] ) << 24 );
}

bool allow_selected( void* user, uint16_t operation ) {
    return static_cast<const Example*>( user )->operation == operation;
}

// Purposefully no hardware provider. This test proves the bytecode example
// reaches its expected operation with the documented args and can process a
// provider's unavailable result, not that any particular peripheral exists.
PocketOSAbiStatus unavailable( PocketOSAbiAppHandle* h, uint16_t operation, const uint8_t* input,
    size_t input_size, uint8_t* output, size_t output_capacity, size_t* output_size ) {
    ++h->calls;

    const auto& expected = *h->example;
    EXPECT_EQ( operation, expected.operation );
    EXPECT_EQ( input_size, expected.input_size );
    EXPECT_EQ( output_capacity, expected.output_capacity );

    if ( input_size == expected.input_size && input_size )
        EXPECT_TRUE( memcmp( input, expected.input, input_size ) == 0 );

    // Even a failing host may partially populate its output; VM must not
    // present those bytes as genuine successful data.
    if ( output_capacity ) memset( output, 0xa5, output_capacity );
    *output_size = 0;
    return POCKETOS_ABI_CAPABILITY_MISSING;
}

void execute( const Example& example, bool policy_grant ) {
    PocketOSAbiAppHandle handle{ &example, 0 };
    PocketOSAbiSystemApi system{};

    system.struct_size = sizeof( system );
    system.version = POCKETOS_APP_ABI_VERSION;
    system.micros = []( PocketOSAbiAppHandle* ) -> uint32_t { return 0; };

    PocketOSAbiServiceApi services{};
    PocketOSAbiGraphicsApi graphics{};
    PocketOSAbiIoApi io{};
    PocketOSAbiContractApi contracts{ sizeof( contracts ), POCKETOS_APP_ABI_VERSION, unavailable };
    PocketOSApplicationAbi host{
        sizeof( host ), POCKETOS_APP_ABI_VERSION, &handle, &system, &services, &graphics, &io, &contracts };
    PocketOSVm vm;

    EXPECT_TRUE( pocket_os_vm_load( vm, example.package, example.package_size ) );
    EXPECT_TRUE( pocket_os_vm_instantiate( vm ) );

    if ( policy_grant ) {
        vm.contract_policy = allow_selected;
        vm.contract_policy_user = const_cast<Example*>( &example );
    }

    const auto allowed = policy_grant && !example.privileged;
    const auto before = FAILED;

    EXPECT_EQ( pocket_os_vm_run( vm, host, PocketOSVmLifecycle::Init ), PocketOSVmStatus::Halted );
    EXPECT_EQ( le32( vm.memory + 504 ),
        uint32_t( allowed ? POCKETOS_ABI_CAPABILITY_MISSING : POCKETOS_ABI_PERMISSION_DENIED ) );
    EXPECT_EQ( le32( vm.memory + 508 ), 0u );
    EXPECT_EQ( handle.calls, allowed ? 1u : 0u );

    for ( size_t offset = 0; offset < example.output_capacity; ++offset )
        EXPECT_EQ( vm.memory[128 + offset], 0u );

    // Nothing repeats the initial operation in subsequent lifecycle entries.
    for ( auto lifecycle :
        { PocketOSVmLifecycle::Update, PocketOSVmLifecycle::Event, PocketOSVmLifecycle::Exit } )
        EXPECT_EQ( pocket_os_vm_run( vm, host, lifecycle ), PocketOSVmStatus::Halted );

    EXPECT_EQ( handle.calls, allowed ? 1u : 0u );

    if ( FAILED != before )
        printf( "  example failed: %u %s (grant=%d)\n", unsigned( example.operation ), example.name,
            policy_grant );
}
}


TEST( AllFrozenOperationExamplesRunWithTrustedPolicyAndDefaultDenial ) {
    static_assert( sizeof( examples ) / sizeof( examples[0] ) == POCKETOS_CONTRACT_OPERATION_COUNT,
        "one runnable example required for each frozen operation" );

    unsigned next = 1;

    for ( const auto& example : examples ) {
        EXPECT_EQ( example.operation, next++ );
        execute( example, true );
        execute( example, false );
    }
}

int main() {
    return run_tests();
}
