//
//  ####   ###   #   # ##### ####   ###   ###  #####  ####
//  #     #   #  ##  #   #   #   # #   # #       #   #
//  #     #   #  # # #   #   ####  ##### #       #    ###
//  #     #   #  #  ##   #   #  #  #   # #       #       #
//  ####   ###   #   #   #   #   # #   #  ###    #   ####
//
//  PocketOS - native contract regression tests
//

// Included by vm_instance.cpp after the real Core fixture.
#if defined( POCKETOS_CONTRACT_BACKENDS )
namespace {
struct TestBackends final : Accelerometer,
                            Audio,
                            Camera,
                            Clock,
                            Console,
                            Filesystem,
                            GPIO,
                            Gamepad,
                            Gyroscope,
                            Http,
                            Keyboard,
                            LightSensor,
                            Memory,
                            Microphone,
                            Mouse,
                            Socket,
                            Touch,
                            Vibration {
    unsigned closes = 0, opens = 0, connects = 0, sends = 0, receives = 0, writes = 0;
    Clock::DateTime utc{ { 2026, 12, 25 }, { 12, 34, 56 } };

    bool get( float& x, float& y, float& z ) const override {
        x = 1;
        y = -2;
        z = 3;
        return true;
    }

    bool get( float& lux ) const override {
        lux = 12.5f;
        return true;
    }

    uint32_t available() const override { return 64; }

    uint32_t write( const int16_t*, uint32_t frames ) override {
        ++writes;
        return frames;
    }

    void clear() override {}

    void set_volume( uint8_t ) override {}

    uint32_t get_resolution_x() const override { return 2; }

    uint32_t get_resolution_y() const override { return 1; }

    bool capture( uint8_t* pixels, uint32_t cap ) override {
        if ( cap != 6 ) return false;

        for ( unsigned i = 0; i < 6; ++i )
            pixels[i] = uint8_t( i );

        return true;
    }

    bool get_time( Clock::Time& t ) const override {
        t = utc.time;
        return true;
    }

    bool get_date( Clock::Date& d ) const override {
        d = utc.date;
        return true;
    }

    bool get( Clock::DateTime& t ) const override {
        t = utc;
        return true;
    }

    bool set_time( const Clock::Time& t ) override {
        utc.time = t;
        return true;
    }

    bool set_date( const Clock::Date& d ) override {
        utc.date = d;
        return true;
    }

    bool set( const Clock::DateTime& t ) override {
        utc = t;
        return true;
    }

    int64_t now() const override { return 4294967297LL; }

    uint32_t read( void* data, uint32_t cap ) override {
        auto* p = static_cast<uint8_t*>( data );

        for ( uint32_t i = 0; i < cap; ++i )
            p[i] = uint8_t( i + 1 );

        return cap;
    }

    uint32_t write( const void*, uint32_t n ) override { return n; }

    File::Result create( const char*, const void*, uint32_t ) override { return File::Result::NotSupported; }

    File::Result read( const char*, void*, uint32_t, uint32_t& ) override {
        return File::Result::NotSupported;
    }

    File::Result update( const char*, const void*, uint32_t ) override { return File::Result::NotSupported; }

    File::Result get_size( const char*, uint32_t& ) const override { return File::Result::NotSupported; }

    File::Result remove( const char* path ) override {
        EXPECT_TRUE( strcmp( path, "appdata/HELLO/example.bin" ) == 0 );
        return File::Result::Ok;
    }

    File::Result rename( const char* from, const char* to ) override {
        EXPECT_TRUE( strcmp( from, "appdata/HELLO/example.bin" ) == 0 );
        EXPECT_TRUE( strcmp( to, "appdata/HELLO/renamed.bin" ) == 0 );
        return File::Result::Ok;
    }

    File::Result list( const char* path, ListCallback cb, void* context ) const override {
        EXPECT_TRUE( strcmp( path, "appdata/HELLO" ) == 0 );
        cb( "example.bin", false, context );
        return File::Result::Ok;
    }

    bool set_mode( uint32_t pin, GPIO::Mode mode ) override { return pin == 1 && mode == GPIO::Mode::Output; }

    bool digital_read( uint32_t pin, bool& value ) const override {
        value = true;
        return pin == 1;
    }

    bool digital_write( uint32_t pin, bool value ) override { return pin == 1 && value; }

    bool analog_read( uint32_t pin, uint32_t& value ) const override {
        value = 3300;
        return pin == 1;
    }

    bool get( Gamepad::State& s ) const override {
        s = { Gamepad::A, 1, -2, 3, -4, 128, 65535 };
        return true;
    }

    bool get(
        const char*, void* data, uint32_t cap, uint32_t& n, uint16_t& status, uint32_t timeout ) override {
        EXPECT_EQ( timeout, 1u );
        if ( cap < 3 ) return false;

        auto* p = static_cast<uint8_t*>( data );
        p[0] = 1;
        p[1] = 0;
        p[2] = 2;
        n = 3;
        status = 404;
        return true;
    }

    bool is_down( uint16_t key ) const override { return key == 4; }

    bool read( Keyboard::Event& event ) override {
        event = { 4, true };
        return true;
    }

    uint64_t get_total() const override { return 0x100000008ULL; }

    uint64_t get_free() const override { return 0x100000001ULL; }

    uint32_t read( int16_t* samples, uint32_t cap ) override {
        for ( uint32_t i = 0; i < cap; ++i )
            samples[i] = -2;
        return cap;
    }

    bool get( Mouse::State& s ) const override {
        s = { -8, 20, Mouse::Right };
        return true;
    }

    using Filesystem::open;

    Socket::Handle open( Socket::Protocol p ) override {
        EXPECT_EQ( p, Socket::Protocol::TCP );
        ++opens;
        return 0x1234;
    }

    Socket::Result connect( Socket::Handle h, const char* ip, uint16_t port ) override {
        EXPECT_EQ( h, 0x1234u );
        EXPECT_TRUE( strcmp( ip, "127.0.0.1" ) == 0 );
        EXPECT_EQ( port, 7u );
        ++connects;
        return Socket::Result::Ok;
    }

    Socket::Result write( Socket::Handle h, const void*, uint32_t n, uint32_t& transferred ) override {
        EXPECT_EQ( h, 0x1234u );
        ++sends;
        transferred = n;
        return Socket::Result::Ok;
    }

    Socket::Result read( Socket::Handle h, void* data, uint32_t n, uint32_t& transferred ) override {
        EXPECT_EQ( h, 0x1234u );
        ++receives;
        transferred = n;

        for ( uint32_t i = 0; i < n; ++i )
            static_cast<uint8_t*>( data )[i] = uint8_t( i );

        return Socket::Result::Ok;
    }

    void close( Socket::Handle h ) override {
        EXPECT_EQ( h, 0x1234u );
        ++closes;
    }

    uint32_t get( Touch::Contact* contacts, uint32_t cap ) const override {
        if ( !cap ) return 0;
        contacts[0] = { 99, 3, 7 };
        return 1;
    }

    bool start( uint8_t strength, uint32_t duration ) override { return strength == 50 && duration == 100; }

    void stop() override {}

    PocketOSContractBackends providers() {
        PocketOSContractBackends p{};
        p.accelerometer = this;
        p.audio = this;
        p.camera = this;
        p.clock = this;
        p.console = this;
        p.filesystem = this;
        p.gpio = this;
        p.gamepad = this;
        p.gyroscope = this;
        p.http = this;
        p.keyboard = this;
        p.light = this;
        p.memory = this;
        p.microphone = this;
        p.mouse = this;
        p.socket = this;
        p.touch = this;
        p.vibration = this;
        return p;
    }
};

bool extended_id( uint16_t op ) {
    return op <= 4 || ( op >= 12 && op <= 24 ) || ( op == 45 || op == 47 || op == 48 ) ||
        ( op >= 49 && op <= 63 ) || ( op >= 75 && op <= 79 ) || op >= 85;
}

bool allow_all_contracts( void*, uint16_t ) {
    return true;
}
}


TEST( VmInstance_ExactExtendedBackendExamples ) {
    TestBackends backend;
    auto providers = backend.providers();
    Fixture f;

    f.os->platform_.contract_backends = &providers;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    auto& app = f.os->state_->apps[f.os->state_->current_app];
    const auto old = app.permissions;

    app.permissions = PocketOSPermissionNetwork | PocketOSPermissionPeripherals |
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite;

    unsigned tested = 0;

    for ( const auto& example : ::pvm_contract_example_data::examples ) {
        if ( !extended_id( example.operation ) || ( example.operation >= 76 && example.operation <= 79 ) )
            continue;

        PocketOSVmInstance vm;
        EXPECT_TRUE( vm.load(
            *f.os, "HELLO", example.package, example.package_size, nullptr, nullptr, allow_all_contracts ) );
        EXPECT_TRUE( vm.start() );

        const auto status = read32( vm.vm().memory + 504 );

        if ( status != 0 )
            printf( "extended operation %u %s: %d\n", unsigned( example.operation ), example.name,
                int32_t( status ) );

        EXPECT_EQ( status, 0u );

        if ( example.operation == POCKETOS_CONTRACT_MEMORY_GET_TOTAL ) {
            EXPECT_EQ( read32( vm.vm().memory + 128 ), 8u );
            EXPECT_EQ( read32( vm.vm().memory + 132 ), 1u );
        }

        if ( example.operation == POCKETOS_CONTRACT_HTTP_GET ) {
            EXPECT_EQ( vm.vm().memory[134], 1 );
            EXPECT_EQ( vm.vm().memory[135], 0 );
            EXPECT_EQ( vm.vm().memory[136], 2 );
        }

        EXPECT_TRUE( vm.stop() );
        ++tested;
    }

    EXPECT_EQ( tested, 39u );
    EXPECT_EQ( backend.opens, 1u );
    EXPECT_EQ( backend.closes, 1u );

    // Execute all five socket instructions in one VM using the scoped token.
    Bytes code;

    for ( const auto& example : ::pvm_contract_example_data::examples ) {
        if ( example.operation < 75 || example.operation > 79 ) continue;
        code.insert( code.end(), example.package + 16, example.package + example.package_size - 1 );
    }

    code.push_back( 0 );

    const auto halt = static_cast<uint16_t>( code.size() - 1 );
    auto bytes = package( code, 512, halt, halt, halt );
    PocketOSVmInstance vm;

    EXPECT_TRUE(
        vm.load( *f.os, "HELLO", bytes.data(), bytes.size(), nullptr, nullptr, allow_all_contracts ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_EQ( read32( vm.vm().memory + 504 ), 0u );
    EXPECT_TRUE( vm.stop() );
    EXPECT_EQ( backend.opens, 2u );
    EXPECT_EQ( backend.connects, 1u );
    EXPECT_EQ( backend.sends, 1u );
    EXPECT_EQ( backend.receives, 1u );
    EXPECT_EQ( backend.closes, 2u );

    // No unsafe cross-app access; malformed input cannot call a provider.
    const auto abi = pocket_os_application_abi( *f.os, "HELLO" );
    uint8_t input[5] = { 1, 0, 0, 0, 9 }, output[16];
    size_t n = 0;

    EXPECT_EQ( abi.contracts->call(
                   abi.handle, POCKETOS_CONTRACT_GPIO_SET_MODE, input, 5, output, sizeof output, &n ),
        POCKETOS_ABI_INVALID_ARGUMENT );

    const uint8_t traversal[] = { '.', '.', '/', 'x' };
    EXPECT_EQ( abi.contracts->call( abi.handle, POCKETOS_CONTRACT_FILESYSTEM_REMOVE, traversal,
                   sizeof traversal, output, sizeof output, &n ),
        POCKETOS_ABI_INVALID_ARGUMENT );
    EXPECT_EQ(
        abi.contracts->call( abi.handle, POCKETOS_CONTRACT_FILESYSTEM_LIST, nullptr, 0, output, 3, &n ),
        POCKETOS_ABI_BUFFER_TOO_SMALL );
    EXPECT_EQ(
        abi.contracts->call( abi.handle, POCKETOS_CONTRACT_SOCKET_OPEN, input, 1, output, sizeof output, &n ),
        POCKETOS_ABI_CAPABILITY_MISSING );
    app.permissions = 0;
    EXPECT_EQ( abi.contracts->call(
                   abi.handle, POCKETOS_CONTRACT_AUDIO_AVAILABLE, nullptr, 0, output, sizeof output, &n ),
        POCKETOS_ABI_PERMISSION_DENIED );

    for ( auto byte : output )
        EXPECT_EQ( byte, 0 );

    app.permissions = old;
    f.os->platform_.contract_backends = nullptr;

    unsigned unavailable = 0;

    for ( const auto& example : ::pvm_contract_example_data::examples ) {
        if ( !extended_id( example.operation ) ) continue;

        PocketOSVmInstance no_provider;
        EXPECT_TRUE( no_provider.load(
            *f.os, "HELLO", example.package, example.package_size, nullptr, nullptr, allow_all_contracts ) );
        EXPECT_TRUE( no_provider.start() );
        EXPECT_EQ( read32( no_provider.vm().memory + 504 ), uint32_t( POCKETOS_ABI_CAPABILITY_MISSING ) );
        EXPECT_EQ( read32( no_provider.vm().memory + 508 ), 0u );
        EXPECT_TRUE( no_provider.stop() );
        ++unavailable;
    }

    EXPECT_EQ( unavailable, 43u );
}

TEST( VmInstance_SwitchAbandonsSocketAndAllowsAnotherApp ) {
    TestBackends backend;
    auto providers = backend.providers();
    Fixture f;

    f.os->platform_.contract_backends = &providers;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    auto& app = f.os->state_->apps[f.os->state_->current_app];
    const auto old = app.permissions;

    app.permissions = PocketOSPermissionNetwork;

    const auto& example = ::pvm_contract_example_data::examples[74];
    EXPECT_EQ( example.operation, POCKETOS_CONTRACT_SOCKET_OPEN );

    PocketOSVmInstance vm, other;
    EXPECT_TRUE( vm.load(
        *f.os, "HELLO", example.package, example.package_size, nullptr, nullptr, allow_all_contracts ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_EQ( backend.opens, 1u );
    EXPECT_EQ( backend.closes, 0u );
    EXPECT_TRUE( f.os->app_launch( "LAUNCHER" ) );
    EXPECT_EQ( vm.state(), State::Exited );
    EXPECT_EQ( backend.closes, 1u );

    const auto noop = package( { 0 } );
    EXPECT_TRUE( other.load( *f.os, "LAUNCHER", noop.data(), noop.size() ) );
    EXPECT_TRUE( other.start() );
    EXPECT_TRUE( other.stop() );
    EXPECT_EQ( backend.closes, 1u );
    app.permissions = old;
}

#endif
