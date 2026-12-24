//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - contract native cases
//

// Included in vm_instance_tests namespace after the shared Fixture.
TEST( ContractNative_DisplayCopiesAndClipsExactly ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    auto host = pocket_os_application_abi( *f.os, "HELLO" );

    if ( !host.contracts ) {
        EXPECT_TRUE( host.contracts != nullptr );
        return;
    }

    const auto call = host.contracts->call;
    uint8_t bytes[14] = { 0xA5 };

    bytes[13] = 0x5A;

    size_t n = 99;
    auto out = bytes + 1;
    const uint8_t clear[] = { 0x00, 0xF8, 0, 0 };

    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_CLEAR, clear, sizeof( clear ), nullptr, 0, &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( n, 0u );
    f.expect_frame( red );

    // Negative left coordinate; clip rather than wrapping. 3x2 surface.
    const uint8_t span[] = { 0xff, 0xff, 0xff, 0xff, 1, 0, 0, 0, 3, 0, 0, 0, 0xe0, 0x07, 0, 0 };
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_FILL_SPAN, span, sizeof( span ), nullptr, 0, &n ),
        POCKETOS_ABI_OK );

    const uint16_t span_frame[] = { 0xf800, 0xf800, 0xf800, 0x07e0, 0x07e0, 0xf800 };
    f.expect_frame( span_frame );

    const uint8_t pixel[] = { 2, 0, 0, 0, 0, 0, 0, 0, 0x1f, 0, 0, 0 };
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_DISPLAY_SET_PIXEL, pixel, sizeof( pixel ), nullptr, 0, &n ),
        POCKETOS_ABI_OK );

    const uint16_t pixel_frame[] = { 0xf800, 0xf800, 0x001f, 0x07e0, 0x07e0, 0xf800 };
    f.expect_frame( pixel_frame );
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_DISPLAY_GET_PIXEL, pixel, 8, out, 4, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( read32( out ), 0x1fu );
    EXPECT_EQ( n, 4u );
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_DISPLAY_GET_PIXEL, span, 8, out, 4, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( read32( out ), 0u ); // outside surface per contract

    // INT32 extremes must not wrap during clipping.
    const uint8_t rect[] = {
        0xfe, 0xff, 0xff, 0x7f, 0, 0, 0, 0, 0xff, 0xff, 0xff, 0x7f, 2, 0, 0, 0, 0xff, 0xff, 0, 0 };
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_FILL_RECT, rect, sizeof( rect ), nullptr, 0, &n ),
        POCKETOS_ABI_OK );
    f.expect_frame( pixel_frame );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_PIXELS, nullptr, 0, out, 11, &n ),
        POCKETOS_ABI_BUFFER_TOO_SMALL );
    EXPECT_EQ( n, 0u );
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_DISPLAY_PIXELS, nullptr, 0, out, 12, &n ), POCKETOS_ABI_OK );

    constexpr uint8_t expected[] = { 0xf8, 0, 0xf8, 0, 0, 0x1f, 0x07, 0xe0, 0x07, 0xe0, 0xf8, 0 };
    EXPECT_EQ( n, sizeof( expected ) );

    for ( size_t i = 0; i < sizeof( expected ); ++i )
        EXPECT_EQ( out[i], expected[i] );

    EXPECT_EQ( bytes[0], 0xA5 );
    EXPECT_EQ( bytes[13], 0x5A );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_Y, nullptr, 0, out, 4, &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( read32( out ), 2u );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_GET_PIXEL_FORMAT, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 16u );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_SET_PIXEL, pixel, 11, out, 4, &n ),
        POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ( read32( out ), 0u );
    EXPECT_EQ( n, 0u );

    // Reject overlapping spans without touching data; reject wrong identity.
    out[0] = 0x42;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_CLEAR, out, 4, out + 1, 3, &n ),
        POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ( out[0], 0x42u );

    auto copied = *host.handle;
    EXPECT_EQ( call( &copied, POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_X, nullptr, 0, out, 4, &n ),
        POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( n, 0u );
    EXPECT_EQ( read32( out ), 0u );
    EXPECT_TRUE( f.os->app_launch( "LAUNCHER" ) );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_DISPLAY_CLEAR, clear, sizeof( clear ), nullptr, 0, &n ),
        POCKETOS_ABI_PERMISSION_DENIED );
}

TEST( ContractNative_ExactClockRandomPowerAndVolume ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    auto host = pocket_os_application_abi( *f.os, "HELLO" );

    if ( !host.contracts ) {
        EXPECT_TRUE( host.contracts != nullptr );
        return;
    }

    const auto call = host.contracts->call;
    uint8_t out[16] = {};
    size_t n = 0;

    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_TIMER_MICROS, nullptr, 0, out, 8, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    f.os->platform_.monotonic_micros = []( void* ) -> uint64_t { return 0x100000005ULL; };
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_TIMER_MICROS, nullptr, 0, out, 8, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( n, 8u );
    EXPECT_EQ( read32( out ), 5u );
    EXPECT_EQ( read32( out + 4 ), 1u );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_TIMER_MILLIS, nullptr, 0, out, 8, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( read32( out ), 4294967u );
    EXPECT_EQ( read32( out + 4 ), 0u );

    const uint8_t seed[4] = { 0, 0, 0, 0 };
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_RANDOM_SEED, seed, 4, nullptr, 0, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_RANDOM_GET, nullptr, 0, out, 3, &n ),
        POCKETOS_ABI_BUFFER_TOO_SMALL );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_RANDOM_GET, nullptr, 0, out, 4, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( read32( out ), 1013904223u );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_RANDOM_SEED, seed, 4, nullptr, 0, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_RANDOM_GET, nullptr, 0, out, 4, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( read32( out ), 1013904223u );

    auto& hw = f.os->state_->hw;
    hw.power_ready = true;
    hw.battery_percent = -1;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_POWER_GET_BATTERY_PERCENT, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    hw.battery_percent = 71;
    hw.charging = true;
    hw.usb_power = true;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_POWER_GET_BATTERY_PERCENT, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 71u );
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_POWER_IS_CHARGING, nullptr, 0, out, 1, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 1u );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_POWER_IS_EXTERNAL_POWER, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 1u );
    hw.imu_ready = true;
    f.os->state_->display_orientation = 270;
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_ORIENTATION_GET, nullptr, 0, out, 2, &n ), POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 14u );
    EXPECT_EQ( out[1], 1u );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_SYSTEM_GET_VERSION, nullptr, 0, out, sizeof( out ), &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( n, sizeof( POCKETOS_VERSION_STRING ) );
    EXPECT_TRUE( memcmp( out, POCKETOS_VERSION_STRING, n ) == 0 );

    uint8_t volume = 100;
    hw.audio_ready = true;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_AUDIO_SET_VOLUME, &volume, 1, nullptr, 0, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    f.os->platform_.audio_volume = []( void*, int ) {};
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_AUDIO_SET_VOLUME, &volume, 1, nullptr, 0, &n ),
        POCKETOS_ABI_OK );

    PocketOSValue v;
    EXPECT_TRUE( f.os->app_service_get( "AUDIO", "volume", v ) );
    EXPECT_EQ( v.i, 100 );
    volume = 101;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_AUDIO_SET_VOLUME, &volume, 1, nullptr, 0, &n ),
        POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_TRUE( f.os->app_service_get( "AUDIO", "volume", v ) );
    EXPECT_EQ( v.i, 100 );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_SYSTEM_RESET, nullptr, 0, nullptr, 0, &n ),
        POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_CLOCK_NOW, nullptr, 0, out, 8, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( call( host.handle, 88, nullptr, 0, nullptr, 0, &n ), POCKETOS_ABI_INVALID_ARGUMENT );
}

TEST( ContractNative_ExactNetworkPermissionsAndUnavailableGpio ) {
    namespace hw = pocketos_peripheral;

    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    auto host = pocket_os_application_abi( *f.os, "HELLO" );

    if ( !host.contracts ) {
        EXPECT_TRUE( host.contracts != nullptr );
        return;
    }

    const auto call = host.contracts->call;
    uint8_t out[16] = {};
    size_t n = 0;
    unsigned calls = 0;
    auto& s = *f.os->state_;

    s.peripherals.user = &calls;
    s.peripherals.invoke = []( void* user, const hw::Request& r ) -> hw::Result {
        ++*static_cast<unsigned*>( user );

        if ( r.op == hw::Op::Snapshot ) {
            hw::Snapshot snap{};
            snap.available = snap.ready = hw::Wifi;
            snap.wifi_online = 1;
            memcpy( snap.ip, "192.0.2.1", 10 );
            return hw::output( r, snap );
        }

        if ( r.op == hw::Op::WifiJoin ) {
            const auto c = hw::unpack<hw::WifiCredentials>( r.input );
            return { strcmp( c.ssid, "AP" ) == 0 && strcmp( c.password, "pw" ) == 0 ? hw::Status::Ok
                                                                                    : hw::Status::Invalid,
                0 };
        }

        if ( r.op == hw::Op::WifiLeave ) return { hw::Status::Ok, 0 };
        return { hw::Status::Unsupported, 0 };
    };

    const auto original_permissions = s.apps[s.current_app].permissions;
    s.apps[s.current_app].permissions = 0;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_NETWORK_IS_CONNECTED, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_GPIO_DIGITAL_READ, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( calls, 0u );
    s.apps[s.current_app].permissions = PocketOSPermissionNetwork | PocketOSPermissionPeripherals;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_NETWORK_IS_CONNECTED, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( out[0], 1u );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_NETWORK_GET_IP_ADDRESS, nullptr, 0, out, 3, &n ),
        POCKETOS_ABI_BUFFER_TOO_SMALL );
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_NETWORK_GET_IP_ADDRESS, nullptr, 0, out, sizeof( out ), &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( n, 10u );
    EXPECT_TRUE( memcmp( out, "192.0.2.1", 10 ) == 0 );

    const uint8_t credentials[] = { 'A', 'P', 0, 'p', 'w', 0 };
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_NETWORK_CONNECT, credentials, sizeof( credentials ),
                   nullptr, 0, &n ),
        POCKETOS_ABI_OK );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_NETWORK_CONNECT, credentials, sizeof( credentials ) - 1,
                   nullptr, 0, &n ),
        POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_NETWORK_DISCONNECT, nullptr, 0, nullptr, 0, &n ),
        POCKETOS_ABI_OK );

    const unsigned before = calls;
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_GPIO_DIGITAL_READ, nullptr, 0, out, 1, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( call( host.handle, POCKETOS_CONTRACT_GPIO_DIGITAL_WRITE, nullptr, 0, nullptr, 0, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    EXPECT_EQ( calls, before );
    EXPECT_EQ( out[0], 0u );
    EXPECT_EQ( n, 0u );
    s.peripherals.invoke = []( void*, const hw::Request& r ) -> hw::Result {
        hw::Snapshot s{};
        s.available = s.ready = hw::Wifi;
        s.wifi_online = 1;
        memcpy( s.ip, "999.0.2.1", 10 );
        return hw::output( r, s );
    };
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_NETWORK_GET_IP_ADDRESS, nullptr, 0, out, sizeof( out ), &n ),
        POCKETOS_ABI_BACKEND_FAILURE );
    EXPECT_EQ( n, 0u );
    EXPECT_EQ( out[0], 0u );
    s.peripherals.invoke = []( void*, const hw::Request& r ) -> hw::Result {
        hw::Snapshot s{};
        s.available = s.ready = hw::Wifi;
        s.wifi_online = 1;
        memset( s.ip, '9', sizeof( s.ip ) );
        return hw::output( r, s );
    };
    EXPECT_EQ(
        call( host.handle, POCKETOS_CONTRACT_NETWORK_GET_IP_ADDRESS, nullptr, 0, out, sizeof( out ), &n ),
        POCKETOS_ABI_BACKEND_FAILURE );
    EXPECT_EQ( n, 0u );
    EXPECT_EQ( out[0], 0u );
    s.apps[s.current_app].permissions = original_permissions;
}
