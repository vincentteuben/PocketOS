//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - pvm contract native status
//

// Included inside vm_instance_tests namespace below the real Core fixture.
// Test actual native dispatch for every operation classified as unavailable
// or privileged by the generated contract-call catalog. No mocked hardware
// availability, permissive native action, or sample GPIO write is involved.
TEST( VmInstance_AllUnavailableAndPrivilegedContractIdsHaveExplicitStatus ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    PocketOSVmInstance vm;
    const auto selected_policy = []( void* user, uint16_t op ) {
        return op == static_cast<const ::pvm_contract_example_data::Example*>( user )->operation;
    };
    unsigned calls = 0;

    for ( const auto& example : ::pvm_contract_example_data::examples ) {
        if ( example.native_bridge ) continue;
        ++calls;

        const int before = FAILED;
        const auto expected =
            example.privileged ? POCKETOS_ABI_PERMISSION_DENIED : POCKETOS_ABI_CAPABILITY_MISSING;

        EXPECT_TRUE( vm.load( *f.os, "HELLO", example.package, example.package_size, nullptr, nullptr,
            selected_policy, const_cast<::pvm_contract_example_data::Example*>( &example ) ) );
        EXPECT_TRUE( vm.start() );
        EXPECT_EQ( read32( vm.vm().memory + 504 ), uint32_t( expected ) );
        EXPECT_EQ( read32( vm.vm().memory + 508 ), 0u );
        EXPECT_TRUE( vm.stop() );

        // Also verify the actual native ABI independently hard-blocks
        // privileged requests, even if a trusted native client calls it.
        const auto host = vm.abi();
        uint8_t output[8];

        memset( output, 0xa5, sizeof( output ) );

        size_t actual = sizeof( output );
        EXPECT_TRUE( host.contracts && host.contracts->call );

        if ( host.contracts && host.contracts->call ) {
            EXPECT_EQ( host.contracts->call(
                           host.handle, example.operation, nullptr, 0, output, sizeof( output ), &actual ),
                expected );
            EXPECT_EQ( actual, 0u );

            for ( auto byte : output )
                EXPECT_EQ( byte, 0u );
        }

        if ( FAILED != before )
            printf( "  native status example failed: %u %s\n", unsigned( example.operation ), example.name );
    }

    EXPECT_TRUE( calls > 0 );
}
