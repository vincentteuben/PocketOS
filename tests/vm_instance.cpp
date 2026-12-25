//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - vm instance
//

// Includes
#include "foundation/test.h"
#include "abi/contract_operations.h"
#include "graphics_fixture.h"
#include "pocketos/internal.h"
#include "runtime/application_abi.h"
#include "runtime/vm_instance.h"
#include "pvm_contract_example_data.h"
#include <memory>
#include <type_traits>
#include <vector>
#if defined( POCKETOS_CONTRACT_BACKENDS )
#include "pocketos/contract_backends.h"
#include "pocketos/contracts/Accelerometer.h"
#include "pocketos/contracts/Audio.h"
#include "pocketos/contracts/Camera.h"
#include "pocketos/contracts/Clock.h"
#include "pocketos/contracts/Console.h"
#include "pocketos/contracts/Filesystem.h"
#include "pocketos/contracts/GPIO.h"
#include "pocketos/contracts/Gamepad.h"
#include "pocketos/contracts/Gyroscope.h"
#include "pocketos/contracts/Http.h"
#include "pocketos/contracts/Keyboard.h"
#include "pocketos/contracts/LightSensor.h"
#include "pocketos/contracts/Memory.h"
#include "pocketos/contracts/Microphone.h"
#include "pocketos/contracts/Mouse.h"
#include "pocketos/contracts/Socket.h"
#include "pocketos/contracts/Touch.h"
#include "pocketos/contracts/Vibration.h"
#endif

namespace vm_instance_tests {
namespace {
using State = PocketOSVmInstanceState;
using Bytes = std::vector<uint8_t>;

// Real Core/ABI, a minimal manually-authored RGB565 fixture, no mock service
// success or hardware acceptance claims. Both guard pixels are independent.
struct Fixture {
    uint16_t storage[8] = { 0xA55A, 0, 0, 0, 0, 0, 0, 0x5AA5 };
    unsigned platform_updates = 0;
    std::unique_ptr<PocketOS> os;

    Fixture() {
        PocketOSPlatform platform{};
        platform.user = this;
        platform.video_width = 3;
        platform.video_height = 2;
        platform.video_framebuffer = []( void* user, size_t* count ) {
            *count = 6;
            return static_cast<Fixture*>( user )->storage + 1;
        };
        platform.millis = []( void* ) { return uint32_t( 123 ); };
        os = std::make_unique<PocketOS>( platform );
        EXPECT_TRUE( os->init() );
        os->set_animations_enabled( false );
    }

    void expect_frame( const uint16_t ( &expected )[6] ) const {
        EXPECT_TRUE( graphics_test::matches_rgb565( storage + 1, 6, 3, 2, 3, expected ) );
        EXPECT_EQ( storage[0], 0xA55A );
        EXPECT_EQ( storage[7], 0x5AA5 );
    }
};

void append16( Bytes& bytes, uint16_t n ) {
    bytes.push_back( static_cast<uint8_t>( n ) );
    bytes.push_back( static_cast<uint8_t>( n >> 8 ) );
}

Bytes package(
    const Bytes& code, uint16_t memory = 512, uint16_t update = 0, uint16_t event = 0, uint16_t exit = 0 ) {
    Bytes p{ 'P', 'V', 'M', '1' };
    append16( p, memory );
    append16( p, static_cast<uint16_t>( code.size() ) );
    append16( p, 0 );
    append16( p, update );
    append16( p, event );
    append16( p, exit );
    p.insert( p.end(), code.begin(), code.end() );
    return p;
}

void registry( Bytes& code, uint8_t opcode, const char* service, const char* key ) {
    code.push_back( opcode );
    append16( code, 0 );
    code.push_back( static_cast<uint8_t>( strlen( service ) ) );
    code.push_back( static_cast<uint8_t>( strlen( key ) ) );

    for ( ; *service; ++service )
        code.push_back( static_cast<uint8_t>( *service ) );

    for ( ; *key; ++key )
        code.push_back( static_cast<uint8_t>( *key ) );
}

uint32_t read32( const uint8_t* p ) {
    return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8 ) | ( uint32_t( p[2] ) << 16 ) |
        ( uint32_t( p[3] ) << 24 );
}

constexpr uint16_t red[] = { 0xf800, 0xf800, 0xf800, 0xf800, 0xf800, 0xf800 };
constexpr uint16_t green[] = { 0x07e0, 0x07e0, 0x07e0, 0x07e0, 0x07e0, 0x07e0 };
constexpr uint16_t blue[] = { 0x001f, 0x001f, 0x001f, 0x001f, 0x001f, 0x001f };
constexpr uint16_t white[] = { 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff };

// Native-only, narrow policy override. Calls still route through typed Core
// validation; trusting this callback does not bypass key or value validation.
bool volume_policy( void*, bool, const char* service, size_t sn, const char* key, size_t kn ) {
    return sn == 5 && kn == 6 && memcmp( service, "AUDIO", sn ) == 0 && memcmp( key, "volume", kn ) == 0;
}
}


TEST( VmInstance_OwnedCodeAndRealGraphicsLifecycle ) {
    static_assert(
        !std::is_copy_constructible<PocketOSVmInstance>::value, "ABI adapter has a stable address" );
    static_assert(
        !std::is_move_constructible<PocketOSVmInstance>::value, "ABI adapter has a stable address" );

    Fixture f;
    PocketOSVmInstance vm;

    {
        auto p = package( { 1, 0x00, 0xf8, 0, 1, 0xe0, 0x07, 0, 3, 0, 0, 1, 0x1f, 0x00, 0, 1, 0xff, 0xff, 0 },
            4, 4, 8, 15 );
        EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );

        // Caller can immediately mutate and destroy the download buffer.
        for ( auto& b : p )
            b = 0xff;
    }

    EXPECT_EQ( vm.state(), State::Loaded );
    EXPECT_TRUE( pocket_os_runtime_valid( vm.instance() ) );
    EXPECT_EQ( vm.instance().backend, PocketOSAppBackend::PvmPackage );
    EXPECT_TRUE( vm.instance().definition == vm.vm().code );
    EXPECT_FALSE( vm.start() ); // a different native app still owns the screen
    EXPECT_FALSE( vm.update() );
    EXPECT_FALSE( vm.stop() );
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    auto host = vm.abi();
    auto& instance = vm.instance();

    EXPECT_TRUE( instance.init( instance, host ) );
    f.expect_frame( red );
    EXPECT_FALSE( vm.start() );
    EXPECT_FALSE( vm.load( *f.os, "HELLO", nullptr, 0 ) ); // active package cannot be replaced
    EXPECT_TRUE( instance.tick( instance, host ) );
    f.expect_frame( green );

    PocketOSAbiEvent event{};
    EXPECT_FALSE( instance.event( instance, host, event ) ); // truncated ABI event
    f.expect_frame( green );
    event.struct_size = sizeof( event );
    event.x = -2;
    EXPECT_TRUE( instance.event( instance, host, event ) );
    EXPECT_EQ( vm.vm().memory[0], 0xfeu );
    EXPECT_EQ( vm.vm().memory[1], 0xffu );
    f.expect_frame( blue );
    instance.exit( instance, host );
    EXPECT_EQ( vm.state(), State::Exited );
    f.expect_frame( white );
    EXPECT_FALSE( vm.stop() );
    EXPECT_FALSE( vm.update() );
    EXPECT_FALSE( vm.event( event ) );
    EXPECT_FALSE( vm.start() );
    f.expect_frame( white );
}

TEST( VmInstance_IdentityAndDescriptorCannotBeSubstituted ) {
    Fixture f;
    Fixture other;
    PocketOSVmInstance vm;
    auto p = package( { 1, 0, 0xf8, 0 } );

    EXPECT_FALSE( vm.load( *f.os, nullptr, p.data(), p.size() ) );
    EXPECT_FALSE( vm.load( *f.os, "DOESNOTEXIST", p.data(), p.size() ) );
    EXPECT_EQ( vm.vm().host_status, POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_FALSE( pocket_os_runtime_valid( vm.instance() ) );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    auto host = vm.abi();
    auto& i = vm.instance();
    auto wrong = pocket_os_application_abi( *f.os, "LAUNCHER" );
    auto different_os = pocket_os_application_abi( *other.os, "HELLO" );
    auto copied = i;

    EXPECT_FALSE( i.init( i, wrong ) );
    EXPECT_FALSE( i.init( i, different_os ) );
    EXPECT_FALSE( copied.init( copied, host ) );

    auto fake = host;
    auto graphics = *host.graphics;

    fake.graphics = &graphics;
    EXPECT_FALSE( i.init( i, fake ) );
    EXPECT_EQ( vm.state(), State::Loaded );
    EXPECT_TRUE( i.init( i, host ) );
    f.expect_frame( red );
    EXPECT_TRUE( f.os->app_launch( "LAUNCHER" ) );
    EXPECT_FALSE( vm.update() );

    // Core abandons a VM left behind by its native owner. The old instance
    // cannot run Exit or resume even when its app regains the frame.
    EXPECT_EQ( vm.state(), State::Exited );
    EXPECT_FALSE( vm.stop() );
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );
    EXPECT_FALSE( vm.stop() );
    EXPECT_FALSE( vm.update() );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( vm.stop() );
    EXPECT_FALSE( vm.load( *f.os, "HELLO", nullptr, 0 ) );
    EXPECT_EQ( vm.state(), State::Faulted );
    EXPECT_FALSE( pocket_os_runtime_valid( vm.instance() ) );
    EXPECT_FALSE( vm.start() );
}

TEST( VmInstance_RealCoreRegistryDefaultAndExplicitPolicy ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    PocketOSVmInstance vm;
    Bytes code;

    registry( code, 4, "AUDIO", "volume" );
    code.push_back( 0 );

    auto p = package( code );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_EQ( read32( vm.vm().memory ), POCKETOS_ABI_VALUE_INT );
    EXPECT_EQ( read32( vm.vm().memory + 4 ), 70u );
    EXPECT_TRUE( vm.stop() );

    code.clear();
    registry( code, 4, "SYSINFO", "current_app" );
    code.push_back( 0 );
    p = package( code );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_FALSE( vm.start() );
    EXPECT_EQ( vm.state(), State::Faulted );
    EXPECT_EQ( vm.vm().host_status, POCKETOS_ABI_PERMISSION_DENIED );
    EXPECT_FALSE( vm.update() ); // sticky fault: no more lifecycle bytecode
    EXPECT_FALSE( vm.stop() );

    code = { 6, 0, 0, POCKETOS_ABI_VALUE_INT, 75, 0, 0, 0 };
    registry( code, 5, "AUDIO", "volume" );
    code.push_back( 0 );
    p = package( code );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_FALSE( vm.start() );
    EXPECT_EQ( vm.vm().host_status, POCKETOS_ABI_PERMISSION_DENIED );

    PocketOSValue volume{};
    EXPECT_TRUE( f.os->app_service_get( "AUDIO", "volume", volume ) );
    EXPECT_EQ( volume.i, 70 );

    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size(), volume_policy ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( vm.stop() );
    EXPECT_TRUE( f.os->app_service_get( "AUDIO", "volume", volume ) );
    EXPECT_EQ( volume.i, 75 );
    code[4] = 101;
    p = package( code );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size(), volume_policy ) );
    EXPECT_FALSE( vm.start() );
    EXPECT_EQ( vm.vm().host_status, POCKETOS_ABI_BACKEND_FAILURE );
    EXPECT_TRUE( f.os->app_service_get( "AUDIO", "volume", volume ) );
    EXPECT_EQ( volume.i, 75 );
}

TEST( VmInstance_DefaultTelemetryDeniesPrivateAndLookalikeKeys ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    PocketOSVmInstance vm;
    constexpr const char* denied[][2] = { { "SYSREG", "row0_value" }, { "IDENTITY", "address" },
        { "NETWORK", "ssid" }, { "LOG", "view_offset" }, { "INPUT", "text_focus" }, { "AUDIO", "command" },
        { "SYSINFO", "current_app" }, { "AUDIO", "volum" }, { "AUDIO", "volume/x" }, { "AUDIOX", "volume" },
        { "AUDIO/", "volume" }, { "audio", "volume" } };

    for ( const auto& item : denied ) {
        Bytes code;
        registry( code, 4, item[0], item[1] );
        code.push_back( 0 );

        const auto p = package( code );
        EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
        EXPECT_FALSE( vm.start() );
        EXPECT_EQ( vm.vm().host_status, POCKETOS_ABI_PERMISSION_DENIED );
        EXPECT_EQ( read32( vm.vm().memory ), 0u );
        EXPECT_TRUE( f.os->state_->contract_file_scope == nullptr );
    }
}

TEST( VmInstance_ContractPolicyAndRealAbiTableIdentity ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    PocketOSVmInstance vm;

    // Query display width with an empty input, 4-byte result payload, and
    // recoverable 8-byte status cell. Existing policy does not grant access.
    Bytes code{ 0x13 };
    const uint16_t operation = POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_X;

    for ( uint16_t word :
        { operation, uint16_t( 0 ), uint16_t( 0 ), uint16_t( 0 ), uint16_t( 4 ), uint16_t( 4 ) } )
        append16( code, word );

    code.push_back( 0 );

    const auto p = package( code, 12 );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size(), volume_policy ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_EQ( read32( vm.vm().memory ), 0u );
    EXPECT_EQ( read32( vm.vm().memory + 4 ), static_cast<uint32_t>( POCKETOS_ABI_PERMISSION_DENIED ) );
    EXPECT_EQ( read32( vm.vm().memory + 8 ), 0u );
    EXPECT_TRUE( vm.stop() );

    const auto width_policy = []( void* user, uint16_t op ) {
        return op == *static_cast<const uint16_t*>( user );
    };
    uint16_t allowed = operation;

    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size(), nullptr, nullptr, width_policy, &allowed ) );

    auto host = vm.abi();
    EXPECT_TRUE( pocketos_application_abi_contracts( &host ) != nullptr );
    if ( !host.contracts ) return; // Avoid dereference if native bridge is absent.

    auto fake = host;
    auto copied_contracts = *host.contracts;

    fake.contracts = &copied_contracts;

    auto& instance = vm.instance();
    EXPECT_FALSE( instance.init( instance, fake ) );
    fake = host;
    fake.struct_size = POCKETOS_APP_ABI_V1_SIZE;
    EXPECT_FALSE( instance.init( instance, fake ) );
    EXPECT_TRUE( instance.init( instance, host ) );
    EXPECT_EQ( read32( vm.vm().memory ), 3u );
    EXPECT_EQ( read32( vm.vm().memory + 4 ), static_cast<uint32_t>( POCKETOS_ABI_OK ) );
    EXPECT_EQ( read32( vm.vm().memory + 8 ), 4u );

    // Re-evaluate the trusted operation policy each call, and clear old data.
    allowed = POCKETOS_CONTRACT_DISPLAY_GET_RESOLUTION_Y;
    EXPECT_TRUE( instance.tick( instance, host ) );
    EXPECT_EQ( read32( vm.vm().memory ), 0u );
    EXPECT_EQ( read32( vm.vm().memory + 4 ), static_cast<uint32_t>( POCKETOS_ABI_PERMISSION_DENIED ) );
    EXPECT_EQ( read32( vm.vm().memory + 8 ), 0u );
    EXPECT_TRUE( vm.stop() );
}

TEST( VmInstance_BudgetFaultDoesNotRunExit ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    PocketOSVmInstance vm;
    auto p = package( { 1, 0, 0xf8, 0, 0x0c, 4, 0, 1, 0xff, 0xff, 0 }, 4, 4, 4, 7 );

    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_TRUE( vm.start() );
    f.expect_frame( red );
    EXPECT_FALSE( vm.update() );
    EXPECT_EQ( vm.state(), State::Faulted );
    EXPECT_EQ( vm.vm().status, PocketOSVmStatus::BudgetExceeded );
    EXPECT_FALSE( vm.stop() );
    f.expect_frame( red );
}


TEST( VmInstance_NoTimerAndPreferredMonotonicClock ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    const auto p = package( { 0 } );
    PocketOSVmInstance vm;

    f.os->platform_.millis = nullptr;
    EXPECT_FALSE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_EQ( vm.vm().host_status, POCKETOS_ABI_CAPABILITY_MISSING );

    // Only the monotonic provider is present. The ABI's compatibility
    // micros() returns zero; this VM must use the actual native clock.
    f.os->platform_.monotonic_micros = []( void* ) -> uint64_t {
        static uint64_t t = 0x100000000ULL;
        return ++t;
    };
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( vm.vm().clock_available );
    EXPECT_TRUE( vm.vm().elapsed_us > 0u );
    EXPECT_TRUE( vm.stop() );
}

TEST( VmInstance_RejectsReentrantAppSwitchFromPolicy ) {
    Fixture f;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    Bytes code;
    registry( code, 4, "AUDIO", "volume" );
    code.push_back( 0 );

    const auto p = package( code );

    const auto policy = []( void* user, bool, const char*, size_t, const char*, size_t ) {
        auto& os = *static_cast<PocketOS*>( user );
        EXPECT_FALSE( os.app_launch( "LAUNCHER" ) );
        return true;
    };

    PocketOSVmInstance vm;

    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size(), policy, f.os.get() ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( vm.stop() );
    EXPECT_TRUE( f.os->app_launch( "LAUNCHER" ) );
}

TEST( VmInstance_RejectsReentrantCoreAndInputDuringPolicy ) {
    PocketOSApp apps[2]{};
    strcpy( apps[0].id, "LAUNCHER" );
    strcpy( apps[1].id, "HELLO" );

    static unsigned event_calls;
    event_calls = 0;
    apps[1].event = []( PocketOSAppContext&, const PocketOSEvent& ) {
        ++event_calls;
        return true;
    };

    Fixture f;
    f.os->state_->apps = apps;
    f.os->state_->app_count = 2;
    f.os->state_->current_app = 0;
    f.os->state_->boot_active = false;
    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );
    f.os->platform_.update = []( void* user, PocketOSPlatformState* ) {
        auto& fixture = *static_cast<Fixture*>( user );
        if ( ++fixture.platform_updates == 1 ) fixture.os->loop();
    };

    const PocketOSEvent key{ PocketOSEventType::KeyActivate };
    EXPECT_EQ( f.os->state_->silk.dispatch( *f.os, key ), pocketos::SilkDispatchResult::Handled );
    EXPECT_EQ( event_calls, 1u );

    Bytes code{ 1, 0x00, 0xf8 };
    registry( code, 4, "AUDIO", "volume" );
    code.push_back( 0 );

    const auto p = package( code );
    const auto policy = []( void* user, bool, const char*, size_t, const char*, size_t ) {
        auto& fixture = *static_cast<Fixture*>( user );
        auto& os = *fixture.os;

        os.loop();
        EXPECT_EQ( fixture.platform_updates, 0u );
        EXPECT_EQ( os.state_->silk.dispatch( os, { PocketOSEventType::KeyActivate } ),
            pocketos::SilkDispatchResult::Ignored );
        EXPECT_EQ( event_calls, 1u );
        fixture.expect_frame( red );
        return true;
    };
    PocketOSVmInstance vm;

    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size(), policy, &f ) );
    EXPECT_TRUE( vm.start() );
    EXPECT_TRUE( vm.stop() );
    f.expect_frame( red );
    EXPECT_EQ( f.os->state_->silk.dispatch( *f.os, key ), pocketos::SilkDispatchResult::Handled );
    EXPECT_EQ( event_calls, 2u );
    f.os->loop();
    EXPECT_EQ( f.platform_updates, 1u );
}

TEST( VmInstance_NativeTransitionRejectsNestedAppSwitch ) {
    PocketOSApp apps[3]{};
    strcpy( apps[0].id, "HELLO" );
    strcpy( apps[1].id, "LAUNCHER" );
    strcpy( apps[2].id, "THIRD" );

    static unsigned exit_calls;
    static unsigned init_calls;

    exit_calls = init_calls = 0;
    apps[0].exit = []( PocketOSAppContext& c ) {
        if ( ++exit_calls == 1 ) EXPECT_FALSE( c.launch_app( "THIRD" ) );
    };
    apps[1].init = []( PocketOSAppContext& c ) {
        ++init_calls;
        EXPECT_FALSE( c.launch_app( "THIRD" ) );
    };

    Fixture f;
    f.os->state_->apps = apps;
    f.os->state_->app_count = 3;
    f.os->state_->current_app = 0;
    EXPECT_TRUE( f.os->app_launch( "LAUNCHER" ) );
    EXPECT_EQ( exit_calls, 1u );
    EXPECT_EQ( init_calls, 1u );
    EXPECT_EQ( f.os->state_->current_app, 1 );
    EXPECT_TRUE( f.os->app_launch( "THIRD" ) );
    EXPECT_EQ( f.os->state_->current_app, 2 );
}

TEST( VmInstance_CoreShutdownAbandonsForegroundWithoutGuestExit ) {
    PocketOSVmInstance vm;
    Fixture f;

    EXPECT_TRUE( f.os->app_launch( "HELLO" ) );

    const auto p = package( { 1, 0x00, 0xf8, 0, 1, 0xff, 0xff, 0 }, 4, 0, 0, 4 );
    EXPECT_TRUE( vm.load( *f.os, "HELLO", p.data(), p.size() ) );
    EXPECT_TRUE( vm.start() );
    f.expect_frame( red );
    f.os.reset();
    EXPECT_EQ( vm.state(), State::Exited );
    EXPECT_FALSE( vm.update() );
    EXPECT_FALSE( vm.stop() );
    f.expect_frame( red );
}

#include "contract_native_cases.h"

#include "pvm_contract_native_status.h"
#include "contract_backend_cases.h"

} // namespace vm_instance_tests

#include "contract_storage_cases.h"

#ifndef POCKETOS_VM_INSTANCE_EMBEDDED_TESTS
int main() {
    return run_tests();
}
#endif
