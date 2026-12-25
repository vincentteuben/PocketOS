//
//  #   # #   #       #
//  #   # ## ##      ##
//  #   # # # #       #
//   # #  #   #       #
//    #   #   #      ###
//
//  PocketOS - PVM1 compliance
//
//  Frozen V1 interpreter and ABI transport smoke test. No real I/O or heap.
//  Run on the device's own interpreter, not on a substitute implementation.
//

#pragma once

// Includes
#include "vm/vm.h"
#if defined( POCKET_OS_FREESTANDING ) && POCKET_OS_FREESTANDING
#include "pocketos/freestanding_runtime.h"
#else
#include <string.h>
#endif

namespace pocketos_vm_v1 {

using Status = PocketOSVmStatus;
using Report = void ( * )( void* user, const char* group, unsigned id, const char* name, bool pass );

struct Result {
    unsigned opcodes = 0;
    unsigned contracts = 0;
    unsigned guards = 0;
    unsigned failures = 0;
};


namespace detail {

// Independent V1 wire examples: indices are frozen IDs 1..87.
// Do not expand this list when adding later VM versions.
struct Contract {
    const char* name;
    uint16_t size;
    uint16_t capacity;
    const char* input;
};

static constexpr Contract contracts[] = {
    { "Accelerometer.get", 0, 12, "" },
    { "Audio.available", 0, 4, "" },
    { "Audio.write", 4, 4, "\x00\x00\x00\x00" },
    { "Audio.clear", 0, 0, "" },
    { "Audio.set_volume", 1, 0, "\x4b" },
    { "Bootloader.tx", 0, 0, "" },
    { "Bootloader.rx", 0, 0, "" },
    { "Bootloader.capacity", 0, 0, "" },
    { "Bootloader.write", 0, 0, "" },
    { "Bootloader.read", 0, 0, "" },
    { "Bootloader.boot", 0, 0, "" },
    { "Camera.get_resolution_x", 0, 4, "" },
    { "Camera.get_resolution_y", 0, 4, "" },
    { "Camera.capture", 0, 376, "" },
    { "Clock.get_time", 0, 3, "" },
    { "Clock.get_date", 0, 4, "" },
    { "Clock.get", 0, 7, "" },
    { "Clock.set_time", 3, 0, "\x0c\x22\x38" },
    { "Clock.set_date", 4, 0, "\xea\x07\x0c\x19" },
    { "Clock.set", 7, 0, "\xea\x07\x0c\x19\x0c\x22\x38" },
    { "Clock.now", 0, 8, "" },
    { "Console.available", 0, 4, "" },
    { "Console.read", 4, 8, "\x04\x00\x00\x00" },
    { "Console.write", 4, 4, "\x74\x65\x73\x74" },
    { "Display.get_resolution_x", 0, 4, "" },
    { "Display.get_resolution_y", 0, 4, "" },
    { "Display.get_pixel_format", 0, 1, "" },
    { "Display.set_pixel", 12, 0, "\x01\x00\x00\x00\x02\x00\x00\x00\xe0\x07\x00\x00" },
    { "Display.fill_span", 16, 0, "\x01\x00\x00\x00\x02\x00\x00\x00\x03\x00\x00\x00\xe0\x07\x00\x00" },
    { "Display.fill_rect", 20, 0,
        "\x01\x00\x00\x00\x02\x00\x00\x00\x03\x00\x00\x00\x04\x00\x00\x00\xe0\x07\x00\x00" },
    { "Display.clear", 4, 0, "\xe0\x07\x00\x00" },
    { "Display.get_pixel", 8, 4, "\x01\x00\x00\x00\x02\x00\x00\x00" },
    { "Display.pixels", 0, 376, "" },
    { "File.read", 8, 9, "\x01\x00\x00\x00\x04\x00\x00\x00" },
    { "File.write", 7, 5, "\x01\x00\x00\x00\x61\x62\x63" },
    { "File.seek", 8, 1, "\x01\x00\x00\x00\x00\x00\x00\x00" },
    { "File.tell", 4, 5, "\x01\x00\x00\x00" },
    { "File.size", 4, 5, "\x01\x00\x00\x00" },
    { "File.flush", 4, 1, "\x01\x00\x00\x00" },
    { "File.close", 4, 1, "\x01\x00\x00\x00" },
    { "Filesystem.open", 12, 5, "\x00\x65\x78\x61\x6d\x70\x6c\x65\x2e\x62\x69\x6e" },
    { "Filesystem.create", 15, 1, "\x0b\x65\x78\x61\x6d\x70\x6c\x65\x2e\x62\x69\x6e\x61\x62\x63" },
    { "Filesystem.update", 15, 1, "\x0b\x65\x78\x61\x6d\x70\x6c\x65\x2e\x62\x69\x6e\x78\x79\x7a" },
    { "Filesystem.read", 11, 32, "\x65\x78\x61\x6d\x70\x6c\x65\x2e\x62\x69\x6e" },
    { "Filesystem.remove", 11, 1, "\x65\x78\x61\x6d\x70\x6c\x65\x2e\x62\x69\x6e" },
    { "Filesystem.get_size", 11, 5, "\x65\x78\x61\x6d\x70\x6c\x65\x2e\x62\x69\x6e" },
    { "Filesystem.rename", 23, 1,
        "\x0b\x65\x78\x61\x6d\x70\x6c\x65\x2e\x62\x69\x6e\x72\x65\x6e\x61\x6d\x65\x64\x2e\x62\x69\x6e" },
    { "Filesystem.list", 0, 376, "" },
    { "GPIO.set_mode", 5, 0, "\x01\x00\x00\x00\x01" },
    { "GPIO.analog_read", 4, 4, "\x01\x00\x00\x00" },
    { "GPIO.digital_read", 4, 1, "\x01\x00\x00\x00" },
    { "GPIO.digital_write", 5, 0, "\x01\x00\x00\x00\x01" },
    { "Gamepad.get", 0, 16, "" },
    { "Gyroscope.get", 0, 12, "" },
    { "Http.get", 21, 376,
        "\x01\x00\x00\x00\x68\x74\x74\x70\x3a\x2f\x2f\x31\x32\x37\x2e\x30\x2e\x30\x2e\x31\x2f" },
    { "Keyboard.is_down", 2, 1, "\x04\x00" },
    { "Keyboard.read", 0, 3, "" },
    { "LightSensor.get", 0, 4, "" },
    { "Memory.get_total", 0, 8, "" },
    { "Memory.get_free", 0, 8, "" },
    { "Microphone.available", 0, 4, "" },
    { "Microphone.read", 4, 12, "\x04\x00\x00\x00" },
    { "Mouse.get", 0, 9, "" },
    { "Network.is_connected", 0, 1, "" },
    { "Network.get_ip_address", 0, 64, "" },
    { "Network.connect", 9, 0, "\x66\x69\x78\x74\x75\x72\x65\x00\x00" },
    { "Network.disconnect", 0, 0, "" },
    { "Orientation.get", 0, 2, "" },
    { "Power.get_battery_percent", 0, 1, "" },
    { "Power.is_charging", 0, 1, "" },
    { "Power.is_external_power", 0, 1, "" },
    { "Random.get", 0, 4, "" },
    { "Random.seed", 4, 0, "\x34\x12\x00\x00" },
    { "ResourceManager.retrieve", 4, 32, "\x01\x00\x01\x00" },
    { "Socket.open", 1, 4, "\x00" },
    { "Socket.connect", 15, 1, "\x01\x00\x00\x00\x07\x00\x31\x32\x37\x2e\x30\x2e\x30\x2e\x31" },
    { "Socket.write", 8, 5, "\x01\x00\x00\x00\x74\x65\x73\x74" },
    { "Socket.read", 8, 9, "\x01\x00\x00\x00\x04\x00\x00\x00" },
    { "Socket.close", 4, 0, "\x01\x00\x00\x00" },
    { "System.get_version", 0, 64, "" },
    { "System.reset", 0, 0, "" },
    { "System.shutdown", 0, 0, "" },
    { "Timer.millis", 0, 8, "" },
    { "Timer.micros", 0, 8, "" },
    { "Touch.get", 4, 28, "\x02\x00\x00\x00" },
    { "Vibration.start", 5, 0, "\x32\x64\x00\x00\x00" },
    { "Vibration.stop", 0, 0, "" },
};

static_assert( sizeof( contracts ) / sizeof( contracts[0] ) == 87, "Frozen PVM1 operation list" );

inline uint32_t word( const uint8_t* p ) {
    return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8 ) | ( uint32_t( p[2] ) << 16 ) |
        ( uint32_t( p[3] ) << 24 );
}

inline bool zero( const uint8_t* p, size_t count ) {
    for ( size_t i = 0; i < count; ++i )
        if ( p[i] ) return false;

    return true;
}

inline bool bytes_equal( const void* left, const void* right, size_t count ) {
    const auto* a = static_cast<const uint8_t*>( left );
    const auto* b = static_cast<const uint8_t*>( right );

    for ( size_t i = 0; i < count; ++i )
        if ( a[i] != b[i] ) return false;

    return true;
}

inline bool registry_key( const char* s, size_t sn, const char* k, size_t kn ) {
    return sn == 5 && kn == 6 && bytes_equal( s, "AUDIO", sn ) && bytes_equal( k, "volume", kn );
}

inline bool service_policy( void*, bool, const char* s, size_t sn, const char* k, size_t kn ) {
    return registry_key( s, sn, k, kn );
}

inline bool contract_policy( void*, uint16_t ) {
    return true;
}


// The callbacks never touch the actual PocketOS instance or any device.
// Their distinct results and argument checks detect incorrect dispatch.
struct Fixture {
    unsigned expected = 0;
    unsigned calls = 0;
    bool valid = true;
    const Contract* contract = nullptr;
    unsigned operation = 0;
    PocketOSAbiStatus reply = POCKETOS_ABI_OK;

    static Fixture& from( PocketOSAbiAppHandle* handle ) { return *reinterpret_cast<Fixture*>( handle ); }

    static PocketOSAbiStatus mark( PocketOSAbiAppHandle* h, unsigned opcode, bool args = true ) {
        auto& f = from( h );
        ++f.calls;
        f.valid = f.valid && f.expected == opcode && args;
        return f.valid ? POCKETOS_ABI_OK : POCKETOS_ABI_INVALID_ARGUMENT;
    }

    static PocketOSAbiStatus call( PocketOSAbiAppHandle* h, uint16_t id, const uint8_t* input, size_t size,
        uint8_t* output, size_t capacity, size_t* written ) {
        auto& f = from( h );
        if ( !f.contract ) return mark( h, 0x13, false );

        const auto& c = *f.contract;
        const bool args = id == f.operation && size == c.size && capacity == c.capacity &&
            bytes_equal( input, c.input, size ) && zero( output, capacity );

        if ( mark( h, 0x13, args ) != POCKETOS_ABI_OK ) return POCKETOS_ABI_INVALID_ARGUMENT;

        // Deliberately dirty the unused tail, even on failure.
        memset( output, 0x42, capacity );
        *written = capacity ? 1 : 0;
        return f.reply;
    }

    const PocketOSAbiSystemApi system{ sizeof( system ), POCKETOS_APP_ABI_VERSION,
        []( PocketOSAbiAppHandle* h ) -> uint32_t {
            mark( h, 7 );
            return 0x12345678;
        },
        []( PocketOSAbiAppHandle* h ) -> uint32_t {
            mark( h, 7 );
            return 123;
        },
        []( PocketOSAbiAppHandle* h ) -> uint32_t {
            mark( h, 7 );
            return 456;
        },
        []( PocketOSAbiAppHandle* h ) -> uint16_t {
            mark( h, 7 );
            return 800;
        },
        []( PocketOSAbiAppHandle* h ) -> uint16_t {
            mark( h, 7 );
            return 480;
        },
        []( PocketOSAbiAppHandle* h ) { return mark( h, 8 ); }, nullptr,
        []( PocketOSAbiAppHandle* h, uint64_t* out ) {
            *out = 0x123456789abcdef0ull;
            return mark( h, 0x12 );
        },
        []( PocketOSAbiAppHandle* h, uint64_t* out ) {
            *out = 0xfedcba9876543210ull;
            return mark( h, 0x12 );
        } };

    const PocketOSAbiServiceApi services{ sizeof( services ), POCKETOS_APP_ABI_VERSION,
        []( PocketOSAbiAppHandle* h, const char* s, size_t sn, const char* k, size_t kn,
            PocketOSAbiValue* out ) {
            out->type = POCKETOS_ABI_VALUE_INT;
            out->int_value = -75;
            return mark( h, 4, registry_key( s, sn, k, kn ) && out->struct_size == sizeof( *out ) );
        },
        []( PocketOSAbiAppHandle* h, const char* s, size_t sn, const char* k, size_t kn,
            const PocketOSAbiValue* v ) {
            return mark( h, 5,
                registry_key( s, sn, k, kn ) && v->struct_size == sizeof( *v ) &&
                    v->type == POCKETOS_ABI_VALUE_INT && v->int_value == 75 );
        } };

    const PocketOSAbiGraphicsApi graphics{ sizeof( graphics ), POCKETOS_APP_ABI_VERSION,
        []( PocketOSAbiAppHandle* h, uint16_t c ) { return mark( h, 1, c == 0x1234 ); },
        []( PocketOSAbiAppHandle* h, int32_t x, int32_t y, uint16_t c ) {
            return mark( h, 0x0e, x == -2 && y == 3 && c == 0x1234 );
        },
        []( PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t x1, int32_t y1, uint16_t c ) {
            return mark( h, 0x0f, x == -2 && y == 3 && x1 == 4 && y1 == 5 && c == 0x1234 );
        },
        []( PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t w, int32_t ht, uint16_t c, uint32_t fill,
            int32_t r ) {
            return mark(
                h, 0x10, x == -2 && y == 3 && w == 4 && ht == 6 && c == 0x1234 && fill == 1 && r == 2 );
        },
        []( PocketOSAbiAppHandle* h, int32_t x, int32_t y, int32_t r, uint16_t c, uint32_t fill ) {
            return mark( h, 0x11, x == -2 && y == 3 && r == 4 && c == 0x1234 && fill == 1 );
        },
        []( PocketOSAbiAppHandle* h, int32_t x, int32_t y, uint32_t size, uint16_t c, const char* text,
            size_t n ) {
            return mark( h, 2,
                x == -2 && y == 3 && size == 1 && c == 0x1234 && n == 2 && bytes_equal( text, "OK", 2 ) );
        } };

    const PocketOSAbiIoApi io{
        sizeof( io ), POCKETOS_APP_ABI_VERSION, nullptr, nullptr, nullptr, nullptr, nullptr };
    const PocketOSAbiContractApi api{ sizeof( api ), POCKETOS_APP_ABI_VERSION, call };
    PocketOSApplicationAbi host{ sizeof( host ), POCKETOS_APP_ABI_VERSION,
        reinterpret_cast<PocketOSAbiAppHandle*>( this ), &system, &services, &graphics, &io, &api };
};


// One bounded interpreter is reused for every small bytecode program.
struct Runner {
    PocketOSVm vm;
    Fixture fixture;

    bool load( const uint8_t* code, size_t size ) {
        uint8_t package[128] = { 'P', 'V', 'M', '1', 0, 2 };
        if ( size > sizeof( package ) - 16 ) return false;

        package[6] = static_cast<uint8_t>( size );
        memcpy( package + 16, code, size );

        fixture.calls = 0;
        fixture.valid = true;

        if ( !pocket_os_vm_load( vm, package, size + 16 ) ) return false;

        // Independent, deterministic watchdog clock. Guest Timer calls above
        // must still be counted exactly once by the contract fixture.
        vm.clock = []( void* ) -> uint32_t { return 0; };
        return pocket_os_vm_instantiate( vm );
    }

    bool execute( unsigned op, const uint8_t* code, size_t size, unsigned calls = 0,
        const PocketOSAbiEvent* event = nullptr ) {
        if ( !load( code, size ) ) return false;

        fixture.expected = op;
        vm.service_policy = service_policy;

        return pocket_os_vm_run( vm, fixture.host,
                   event ? PocketOSVmLifecycle::Event : PocketOSVmLifecycle::Init,
                   event ) == Status::Halted &&
            fixture.valid && fixture.calls == calls;
    }

    template <size_t N>
    bool run( unsigned op, const uint8_t ( &code )[N], unsigned calls = 0,
        const PocketOSAbiEvent* event = nullptr ) {
        return execute( op, code, N, calls, event );
    }

    bool contract_call( unsigned id, const Contract& c, bool grant, PocketOSAbiStatus reply ) {
        // Encode the documented input with ordinary U32_CONST instructions.
        uint8_t code[64] = {};
        if ( ( ( c.size + 3u ) / 4u ) * 7u + 14u > sizeof( code ) ) return false;

        size_t n = 0;

        for ( unsigned i = 0; i < c.size; i += 4 ) {
            code[n++] = 9;
            code[n++] = static_cast<uint8_t>( i );
            code[n++] = 0;

            for ( unsigned j = 0; j < 4; ++j )
                code[n++] = i + j < c.size ? static_cast<uint8_t>( c.input[i + j] ) : 0;
        }

        const uint8_t call[] = { 0x13, static_cast<uint8_t>( id ), 0, 0, 0, static_cast<uint8_t>( c.size ), 0,
            128, 0, static_cast<uint8_t>( c.capacity ), static_cast<uint8_t>( c.capacity >> 8 ), 248, 1, 0 };

        memcpy( code + n, call, sizeof( call ) );
        if ( !load( code, n + sizeof( call ) ) ) return false;

        fixture.expected = 0x13;
        fixture.operation = id;
        fixture.contract = &c;
        fixture.reply = reply;
        vm.contract_policy = grant ? contract_policy : nullptr;

        memset( vm.memory + 128, 0xa5, c.capacity );
        vm.memory[127] = 0x5a;

        // Hard-denied V1 IDs are frozen independently of the VM's policy.
        const bool privileged = ( id >= 6 && id <= 11 ) || id == 81 || id == 82;
        const bool allowed = grant && !privileged;
        const int expected = allowed ? int( reply ) : -3;
        const unsigned written = expected == 0 && c.capacity ? 1 : 0;

        return pocket_os_vm_run( vm, fixture.host, PocketOSVmLifecycle::Init ) == Status::Halted &&
            fixture.valid && fixture.calls == unsigned( allowed ) &&
            word( vm.memory + 504 ) == uint32_t( expected ) && word( vm.memory + 508 ) == written &&
            vm.memory[127] == 0x5a && bytes_equal( vm.memory, c.input, c.size ) &&
            ( !written || vm.memory[128] == 0x42 ) && zero( vm.memory + 128 + written, c.capacity - written );
    }
};

} // namespace detail


// No device capabilities are required. PASS means interpreter/transport
// smoke compliance, not qualification of physical peripherals or drivers.
inline Result run( Report report = nullptr, void* user = nullptr ) {
    detail::Runner r;
    Result result;

    auto check = [&]( const char* group, unsigned id, const char* name, bool pass, unsigned& count ) {
        if ( pass )
            ++count;
        else
            ++result.failures;
        if ( report ) report( user, group, id, name, pass );
    };

    auto op = [&]( unsigned id, const char* name, bool pass ) {
        check( "OP", id, name, pass, result.opcodes );
    };

    using detail::word;
    using detail::zero;
    const uint8_t halt[] = { 0, 9, 0, 0, 1, 0, 0, 0, 0 };

    op( 0, "HALT", r.run( 0, halt ) && word( r.vm.memory ) == 0 );

    static constexpr uint8_t clear[] = { 1, 0x34, 0x12, 0 };
    op( 1, "CLEAR", r.run( 1, clear, 1 ) );

    static constexpr uint8_t text[] = { 2, 0xfe, 0xff, 3, 0, 1, 0x34, 0x12, 2, 'O', 'K', 0 };
    op( 2, "TEXT", r.run( 2, text, 1 ) );

    PocketOSAbiEvent event{};
    event.struct_size = sizeof( event );
    event.x = -2;

    const uint8_t event_x[] = { 3, 0, 0, 0 };
    op( 3, "EVENT_X",
        r.run( 3, event_x, 0, &event ) && word( r.vm.memory ) == 0xfffe && r.run( 3, event_x ) &&
            word( r.vm.memory ) == 0 );

    const uint8_t get[] = { 4, 0, 0, 5, 6, 'A', 'U', 'D', 'I', 'O', 'v', 'o', 'l', 'u', 'm', 'e', 0 };
    op( 4, "REG_GET",
        r.run( 4, get, 1 ) && word( r.vm.memory ) == 2 && word( r.vm.memory + 4 ) == uint32_t( -75 ) &&
            zero( r.vm.memory + 8, 36 ) );

    static constexpr uint8_t set[] = {
        6, 0, 0, 2, 75, 0, 0, 0, 5, 0, 0, 5, 6, 'A', 'U', 'D', 'I', 'O', 'v', 'o', 'l', 'u', 'm', 'e', 0 };
    op( 5, "REG_SET", r.run( 5, set, 1 ) );

    static constexpr uint8_t value_int[] = { 6, 0, 0, 2, 75, 0, 0, 0, 0 };
    static constexpr uint8_t value_string[] = { 6, 0, 0, 4, 2, 'O', 'K', 0 };
    static constexpr uint8_t value_empty[] = { 6, 0, 0, 0, 0 };
    static constexpr uint8_t value_bool[] = { 6, 0, 0, 1, 1, 0, 0, 0, 0 };
    static constexpr uint8_t value_float[] = { 6, 0, 0, 3, 0, 0, 0x20, 0x40, 0 };

    op( 6, "VALUE_CONST",
        r.run( 6, value_int ) && word( r.vm.memory ) == 2 && word( r.vm.memory + 4 ) == 75 &&
            zero( r.vm.memory + 8, 36 ) && r.run( 6, value_string ) && word( r.vm.memory ) == 4 &&
            word( r.vm.memory + 4 ) == 0x4b4f && zero( r.vm.memory + 8, 36 ) && r.run( 6, value_empty ) &&
            zero( r.vm.memory, 44 ) && r.run( 6, value_bool ) && word( r.vm.memory ) == 1 &&
            word( r.vm.memory + 4 ) == 1 && zero( r.vm.memory + 8, 36 ) && r.run( 6, value_float ) &&
            word( r.vm.memory ) == 3 && word( r.vm.memory + 4 ) == 0x40200000 &&
            zero( r.vm.memory + 8, 36 ) );

    const uint32_t sys[] = { 0x12345678, 123, 456, 800, 480 };
    bool sys_ok = true;

    for ( uint8_t i = 0; i < 5; ++i ) {
        const uint8_t code[] = { 7, 0, 0, i, 0 };
        const bool pass = r.run( 7, code, 1 ) && word( r.vm.memory ) == sys[i];
        sys_ok = sys_ok && pass;
    }

    op( 7, "SYS_GET", sys_ok );

    static constexpr uint8_t invalidate[] = { 8, 0 };
    op( 8, "INVALIDATE", r.run( 8, invalidate, 1 ) );

    static constexpr uint8_t u32_const[] = { 9, 0, 0, 0x78, 0x56, 0x34, 0x12, 0 };
    op( 9, "U32_CONST", r.run( 9, u32_const ) && word( r.vm.memory ) == 0x12345678 );

    static constexpr uint8_t add[] = {
        9, 0, 0, 0xff, 0xff, 0xff, 0xff, 9, 4, 0, 2, 0, 0, 0, 10, 8, 0, 0, 0, 4, 0, 0 };
    op( 10, "ADD_U32", r.run( 10, add ) && word( r.vm.memory + 8 ) == 1 );

    static constexpr uint8_t sub[] = { 9, 4, 0, 1, 0, 0, 0, 11, 8, 0, 0, 0, 4, 0, 0 };
    op( 11, "SUB_U32", r.run( 11, sub ) && word( r.vm.memory + 8 ) == 0xffffffffu );

    static constexpr uint8_t jump[] = { 12, 10, 0, 9, 0, 0, 1, 0, 0, 0, 0 };
    op( 12, "JUMP", r.run( 12, jump ) && word( r.vm.memory ) == 0 );

    const uint8_t jz[] = { 13, 0, 0, 12, 0, 9, 4, 0, 1, 0, 0, 0, 0 };
    static constexpr uint8_t jz_nonzero[] = { 9, 0, 0, 1, 0, 0, 0, 13, 0, 0, 19, 0, 9, 4, 0, 1, 0, 0, 0, 0 };

    op( 13, "JZ",
        r.run( 13, jz ) && word( r.vm.memory + 4 ) == 0 && r.run( 13, jz_nonzero ) &&
            word( r.vm.memory + 4 ) == 1 );

    static constexpr uint8_t pixel[] = { 14, 0xfe, 0xff, 3, 0, 0x34, 0x12, 0 };
    op( 14, "PIXEL", r.run( 14, pixel, 1 ) );

    static constexpr uint8_t line[] = { 15, 0xfe, 0xff, 3, 0, 4, 0, 5, 0, 0x34, 0x12, 0 };
    op( 15, "LINE", r.run( 15, line, 1 ) );

    static constexpr uint8_t rect[] = { 16, 0xfe, 0xff, 3, 0, 4, 0, 6, 0, 0x34, 0x12, 1, 2, 0, 0 };
    op( 16, "RECT", r.run( 16, rect, 1 ) );

    static constexpr uint8_t circle[] = { 17, 0xfe, 0xff, 3, 0, 4, 0, 0x34, 0x12, 1, 0 };
    op( 17, "CIRCLE", r.run( 17, circle, 1 ) );

    static constexpr uint8_t time_millis[] = { 18, 0, 0, 0, 0 };
    static constexpr uint8_t time_micros[] = { 18, 0, 0, 1, 0 };

    op( 18, "SYS_TIME64",
        r.run( 18, time_millis, 1 ) && word( r.vm.memory ) == 0x9abcdef0 &&
            word( r.vm.memory + 4 ) == 0x12345678 && r.run( 18, time_micros, 1 ) &&
            word( r.vm.memory ) == 0x76543210 && word( r.vm.memory + 4 ) == 0xfedcba98 );

    // Each operation must pass with a policy grant, default denial and an
    // unavailable provider, including the eight permanently denied IDs.
    for ( unsigned id = 1; id <= 87; ++id ) {
        const auto& c = detail::contracts[id - 1];
        const bool success = r.contract_call( id, c, true, POCKETOS_ABI_OK );
        const bool denied = r.contract_call( id, c, false, POCKETOS_ABI_OK );
        const bool unavailable = r.contract_call( id, c, true, POCKETOS_ABI_CAPABILITY_MISSING );

        check( "ID", id, c.name, success && denied && unavailable, result.contracts );
    }

    op( 19, "CONTRACT_CALL", result.contracts == 87 );

    static constexpr uint8_t u8_get[] = { 9, 0, 0, 0x11, 0xfe, 0x33, 0x44, 20, 0, 0, 1, 0, 0 };
    op( 20, "U8_GET", r.run( 20, u8_get ) && word( r.vm.memory ) == 0xfe );

    event.type = 4;
    event.y = -7;
    event.dx = -3;
    event.dy = 9;
    event.duration_ms = 123456;

    const uint32_t event_fields[] = { 4, uint32_t( -2 ), uint32_t( -7 ), uint32_t( -3 ), 9, 123456 };
    bool event_ok = true;

    for ( uint8_t selector = 0; selector < 6; ++selector ) {
        const uint8_t get_event[] = { 0x15, 0, 0, selector, 0 };
        const bool pass = r.run( 0x15, get_event, 0, &event ) &&
            word( r.vm.memory ) == event_fields[selector] && r.run( 0x15, get_event ) &&
            word( r.vm.memory ) == 0;

        event_ok = event_ok && pass;
    }

    op( 21, "EVENT_GET", event_ok );

    auto guard = [&]( unsigned id, const char* name, bool pass ) {
        check( "GUARD", id, name, pass, result.guards );
    };

    const uint8_t invalid[] = { 0x13, 0, 0, 0, 0, 0, 0, 128, 0, 0, 0, 248, 1, 0 };

    guard( 1, "Unknown Contract ID", !r.load( invalid, sizeof( invalid ) ) );

    const uint8_t bounds[] = { 9, 0xff, 1, 1, 0, 0, 0, 0 };
    guard( 2, "Out-of-bounds memory", !r.load( bounds, sizeof( bounds ) ) );

    const uint8_t branch[] = { 12, 1, 0, 0 };
    guard( 3, "Jump into operand", !r.load( branch, sizeof( branch ) ) );

    const uint8_t loop[] = { 12, 0, 0 };
    bool budget = r.load( loop, sizeof( loop ) );

    if ( budget ) {
        r.vm.budget = 8;
        budget =
            pocket_os_vm_run( r.vm, r.fixture.host, PocketOSVmLifecycle::Init ) == Status::BudgetExceeded;
    }

    guard( 4, "Instruction budget", budget );

    bool deny = r.load( get, sizeof( get ) );

    if ( deny )
        deny = pocket_os_vm_run( r.vm, r.fixture.host, PocketOSVmLifecycle::Init ) == Status::HostFailure &&
            r.vm.host_status == POCKETOS_ABI_PERMISSION_DENIED && r.fixture.calls == 0;

    guard( 5, "Default Registry denial", deny );

    bool timed = r.load( loop, sizeof( loop ) );
    uint32_t ticks = 0;

    if ( timed ) {
        r.vm.clock_user = &ticks;
        r.vm.clock = []( void* user ) -> uint32_t {
            auto& now = *static_cast<uint32_t*>( user );
            now += 1000;
            return now;
        };
        timed = pocket_os_vm_run( r.vm, r.fixture.host, PocketOSVmLifecycle::Init ) ==
                Status::TimeBudgetExceeded &&
            r.vm.instructions_executed == 48 && r.vm.last_pc == 0 && r.vm.last_opcode == 12 &&
            r.vm.elapsed_us == 4000;
    }

    guard( 6, "Wall-clock budget and diagnostics", timed );
    return result;
}

} // namespace pocketos_vm_v1
