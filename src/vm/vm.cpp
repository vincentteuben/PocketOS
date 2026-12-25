//
//  #   # #   #
//  #   # ## ##
//  #   # # # #
//   # #  #   #
//    #   #   #
//
//  PocketOS - vm
//

// Includes
#include "vm/vm.h"
#include "abi/contract_operations.h"
#if defined( POCKET_OS_FREESTANDING ) && POCKET_OS_FREESTANDING
#include "pocketos/freestanding_runtime.h"
#else
#include <string.h>
#endif
#include <float.h>

namespace {

using Status = PocketOSVmStatus;

enum Opcode : uint8_t {
    Halt = 0x00,
    Clear = 0x01,
    Text = 0x02,
    EventX = 0x03,
    RegistryGet = 0x04,
    RegistrySet = 0x05,
    ValueConst = 0x06,
    SystemGet = 0x07,
    Invalidate = 0x08,
    U32Const = 0x09,
    AddU32 = 0x0a,
    SubU32 = 0x0b,
    Jump = 0x0c,
    JumpZero = 0x0d,
    Pixel = 0x0e,
    Line = 0x0f,
    Rect = 0x10,
    Circle = 0x11,
    SystemTime64 = 0x12,
    ContractCall = 0x13,
    U8Get = 0x14,
    EventGet = 0x15
};

static_assert( sizeof( float ) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128,
    "PVM1 requires binary32 floats" );
static_assert( POCKETOS_ABI_STRING_BYTES == 40, "PVM1 value cell layout" );
constexpr uint16_t max_draw_extent = 4096;

uint16_t u16( const uint8_t* p ) {
    return static_cast<uint16_t>( uint16_t( p[0] ) | ( uint16_t( p[1] ) << 8 ) );
}

int32_t i16( const uint8_t* p ) {
    const uint16_t u = u16( p );
    return u < 0x8000u ? int32_t( u ) : int32_t( u ) - 0x10000;
}

uint32_t u32( const uint8_t* p ) {
    return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8 ) | ( uint32_t( p[2] ) << 16 ) |
        ( uint32_t( p[3] ) << 24 );
}

void put32( uint8_t* p, uint32_t value ) {
    for ( unsigned i = 0; i < 4; ++i )
        p[i] = static_cast<uint8_t>( value >> ( i * 8 ) );
}

void put64( uint8_t* p, uint64_t value ) {
    for ( unsigned i = 0; i < 8; ++i )
        p[i] = static_cast<uint8_t>( value >> ( i * 8 ) );
}

bool room( size_t pc, size_t need, size_t size ) {
    return pc <= size && need <= size - pc;
}

bool mem_room( const PocketOSVm& vm, const uint8_t* p, size_t bytes ) {
    return room( u16( p ), bytes, vm.memory_size );
}

// The ranges were checked against VM memory first, so additions are bounded.
bool overlaps( size_t a, size_t a_size, size_t b, size_t b_size ) {
    return a_size && b_size && a < b + b_size && b < a + a_size;
}

void mark_start( PocketOSVm& vm, size_t pc ) {
    vm.instruction_starts[pc / 8] |= static_cast<uint8_t>( 1u << ( pc % 8 ) );
}

bool is_start( const PocketOSVm& vm, size_t pc ) {
    return pc < vm.code_size && ( vm.instruction_starts[pc / 8] & ( 1u << ( pc % 8 ) ) ) != 0;
}

bool no_zero( const uint8_t* data, size_t count ) {
    for ( size_t i = 0; i < count; ++i )
        if ( !data[i] ) return false;
    return true;
}

bool finite_bits( uint32_t bits ) {
    return ( bits & 0x7f800000u ) != 0x7f800000u;
}

bool coord( const uint8_t* p ) {
    const int32_t x = i16( p );
    return x >= -int32_t( max_draw_extent ) && x <= int32_t( max_draw_extent );
}

bool valid_xy( const uint8_t* p ) {
    return coord( p ) && coord( p + 2 );
}

// Decode and bounds-check every instruction before use. Validation uses the
// very same decoder, so load-time and run-time bounds cannot diverge.
struct Instruction {
    Opcode op;
    const uint8_t* args;
    size_t next;
    size_t target;
    bool branch;
};

Status decode( const PocketOSVm& vm, size_t pc, Instruction& ins ) {
    if ( !room( pc, 1, vm.code_size ) ) return Status::InvalidPackage;
    ins = { static_cast<Opcode>( vm.code[pc++] ), vm.code + pc, 0, 0, false };

    const uint8_t* p = ins.args;
    size_t n = 0;

    switch ( ins.op ) {
    case Halt:
    case Invalidate:
        break;
    case Clear:
        n = 2;
        break;
    case Text:
        if ( !room( pc, 8, vm.code_size ) ) return Status::InvalidPackage;
        if ( p[4] > 2 ) return Status::InvalidInstruction;
        n = 8u + p[7];
        break;
    case EventX:
        if ( !room( pc, 2, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, 2 ) ) return Status::MemoryBounds;
        n = 2;
        break;
    case RegistryGet:
    case RegistrySet:
        if ( !room( pc, 4, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, POCKETOS_VM_VALUE_BYTES ) ) return Status::MemoryBounds;
        if ( !p[2] || p[2] >= 9 || !p[3] || p[3] >= 40 ) return Status::InvalidInstruction;
        n = 4u + p[2] + p[3];
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( !no_zero( p + 4, p[2] + p[3] ) ) return Status::InvalidInstruction;
        break;
    case ValueConst:
        if ( !room( pc, 3, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, POCKETOS_VM_VALUE_BYTES ) ) return Status::MemoryBounds;
        switch ( p[2] ) {
        case POCKETOS_ABI_VALUE_EMPTY:
            n = 3;
            break;
        case POCKETOS_ABI_VALUE_BOOL:
        case POCKETOS_ABI_VALUE_INT:
        case POCKETOS_ABI_VALUE_FLOAT:
            n = 7;
            if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
            if ( ( p[2] == POCKETOS_ABI_VALUE_BOOL && u32( p + 3 ) > 1 ) ||
                ( p[2] == POCKETOS_ABI_VALUE_FLOAT && !finite_bits( u32( p + 3 ) ) ) )
                return Status::InvalidValue;
            break;
        case POCKETOS_ABI_VALUE_STRING:
            if ( !room( pc, 4, vm.code_size ) ) return Status::InvalidPackage;
            if ( p[3] >= POCKETOS_ABI_STRING_BYTES ) return Status::InvalidValue;
            n = 4u + p[3];
            if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
            if ( !no_zero( p + 4, p[3] ) ) return Status::InvalidValue;
            break;
        default:
            return Status::InvalidValue;
        }
        break;
    case SystemGet:
        if ( !room( pc, 3, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, 4 ) ) return Status::MemoryBounds;
        if ( p[2] > 4 ) return Status::InvalidInstruction;
        n = 3;
        break;
    case EventGet:
        if ( !room( pc, 3, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, 4 ) ) return Status::MemoryBounds;
        if ( p[2] > 5 ) return Status::InvalidInstruction;
        n = 3;
        break;
    case SystemTime64:
        if ( !room( pc, 3, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, 8 ) ) return Status::MemoryBounds;
        if ( p[2] > 1 ) return Status::InvalidInstruction;
        n = 3;
        break;
    case ContractCall: {
        n = 12;
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( !pocketos_contract_operation_known( u16( p ) ) ) return Status::InvalidInstruction;

        const size_t in = u16( p + 2 ), in_size = u16( p + 4 );
        const size_t out = u16( p + 6 ), out_cap = u16( p + 8 );
        const size_t result = u16( p + 10 );
        constexpr size_t result_size = POCKETOS_VM_CONTRACT_RESULT_BYTES;

        if ( !room( in, in_size, vm.memory_size ) || !room( out, out_cap, vm.memory_size ) ||
            !room( result, result_size, vm.memory_size ) || overlaps( in, in_size, out, out_cap ) ||
            overlaps( in, in_size, result, result_size ) || overlaps( out, out_cap, result, result_size ) )
            return Status::MemoryBounds;

        break;
    }
    case U32Const:
        if ( !room( pc, 6, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, 4 ) ) return Status::MemoryBounds;
        n = 6;
        break;
    case U8Get:
        n = 4;
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, 4 ) || !mem_room( vm, p + 2, 1 ) ) return Status::MemoryBounds;
        break;
    case AddU32:
    case SubU32:
        if ( !room( pc, 6, vm.code_size ) ) return Status::InvalidPackage;
        if ( !mem_room( vm, p, 4 ) || !mem_room( vm, p + 2, 4 ) || !mem_room( vm, p + 4, 4 ) )
            return Status::MemoryBounds;
        n = 6;
        break;
    case Jump:
    case JumpZero:
        n = ins.op == Jump ? 2 : 4;
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( ins.op == JumpZero && !mem_room( vm, p, 4 ) ) return Status::MemoryBounds;
        ins.branch = true;
        ins.target = u16( p + ( ins.op == Jump ? 0 : 2 ) );
        if ( ins.target >= vm.code_size ) return Status::InvalidPackage;
        break;
    case Pixel:
        n = 6;
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( !valid_xy( p ) ) return Status::InvalidValue;
        break;
    case Line:
        n = 10;
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( !valid_xy( p ) || !valid_xy( p + 4 ) ) return Status::InvalidValue;
        break;
    case Rect:
        n = 13;
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( !valid_xy( p ) || !u16( p + 4 ) || !u16( p + 6 ) || u16( p + 4 ) > max_draw_extent ||
            u16( p + 6 ) > max_draw_extent || p[10] > 1 || u16( p + 11 ) > u16( p + 4 ) / 2 ||
            u16( p + 11 ) > u16( p + 6 ) / 2 )
            return Status::InvalidValue;
        break;
    case Circle:
        n = 9;
        if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
        if ( !valid_xy( p ) || u16( p + 4 ) > max_draw_extent || p[8] > 1 ) return Status::InvalidValue;
        break;
    default:
        return Status::InvalidInstruction;
    }

    if ( !room( pc, n, vm.code_size ) ) return Status::InvalidPackage;
    ins.next = pc + n;

    // Every fallthrough must land inside code; a final unconditional jump is OK.
    if ( ins.next == vm.code_size && ins.op != Halt && ins.op != Jump ) return Status::InvalidPackage;
    return Status::Ready;
}

template <class T> PocketOSAbiStatus table_status( const T* table ) {
    if ( !table || table->struct_size < sizeof( T ) ) return POCKETOS_ABI_INVALID_ARGUMENT;
    if ( table->version < POCKETOS_APP_ABI_MIN_VERSION || table->version > POCKETOS_APP_ABI_VERSION )
        return POCKETOS_ABI_UNSUPPORTED_VERSION;

    return POCKETOS_ABI_OK;
}

PocketOSAbiStatus table_status( const PocketOSAbiSystemApi* table ) {
    if ( !table || table->struct_size < POCKETOS_ABI_SYSTEM_V1_SIZE ) return POCKETOS_ABI_INVALID_ARGUMENT;
    if ( table->version < POCKETOS_APP_ABI_MIN_VERSION || table->version > POCKETOS_APP_ABI_VERSION )
        return POCKETOS_ABI_UNSUPPORTED_VERSION;

    return POCKETOS_ABI_OK;
}

// An unsigned subtraction remains correct across a 32-bit timer wrap. Never
// use a guest-provided timer value or permit bytecode to adjust this limit.
struct RunClock {
    PocketOSVm& vm;
    PocketOSApplicationAbi& host;
    uint32_t limit;
    uint32_t start = 0;

    RunClock( PocketOSVm& instance, PocketOSApplicationAbi& abi )
        : vm( instance ), host( abi ), limit( instance.time_budget_us < POCKETOS_VM_DEFAULT_TIME_BUDGET_US
                                               ? instance.time_budget_us
                                               : POCKETOS_VM_DEFAULT_TIME_BUDGET_US ) {
        vm.clock_available = vm.clock ||
            ( table_status( host.system ) == POCKETOS_ABI_OK &&
                ( host.system->micros || host.system->millis ) );
        if ( vm.clock_available ) start = read();
    }

    uint32_t read() const {
        if ( vm.clock ) return vm.clock( vm.clock_user );
        if ( host.system->micros ) return host.system->micros( host.handle );
        return host.system->millis( host.handle ) * 1000u;
    }

    bool expired() {
        if ( vm.clock_available ) vm.elapsed_us = read() - start;
        return vm.elapsed_us >= limit;
    }
};

// Diagnostics refer to the faulting instruction, not the next instruction.
void location( PocketOSVm& vm, size_t pc ) {
    vm.last_pc = pc < POCKETOS_VM_BODY_BYTES ? static_cast<uint16_t>( pc ) : POCKETOS_VM_NO_LOCATION;
    vm.last_opcode = pc < vm.code_size && pc < POCKETOS_VM_BODY_BYTES ? vm.code[pc] : POCKETOS_VM_NO_LOCATION;
}

void reset_diagnostics( PocketOSVm& vm ) {
    vm.last_pc = vm.last_opcode = POCKETOS_VM_NO_LOCATION;
    vm.instructions_executed = 0;
    vm.elapsed_us = 0;
    vm.clock_available = false;
}

bool uses_host( Opcode op ) {
    switch ( op ) {
    case Halt:
    case EventX:
    case EventGet:
    case ValueConst:
    case U32Const:
    case U8Get:
    case AddU32:
    case SubU32:
    case Jump:
    case JumpZero:
        return false;
    default:
        return true;
    }
}

Status host_failure( PocketOSVm& vm, PocketOSAbiStatus status ) {
    vm.host_status = status;
    return vm.status = Status::HostFailure;
}

bool encode_value( uint8_t* dst, const PocketOSAbiValue& value ) {
    if ( value.struct_size < sizeof( value ) || value.type > POCKETOS_ABI_VALUE_STRING ) return false;

    uint32_t bits = 0;
    size_t len = 0;

    switch ( value.type ) {
    case POCKETOS_ABI_VALUE_BOOL:
        if ( value.int_value != 0 && value.int_value != 1 ) return false;
        bits = static_cast<uint32_t>( value.int_value );
        break;
    case POCKETOS_ABI_VALUE_INT:
        bits = static_cast<uint32_t>( value.int_value );
        break;
    case POCKETOS_ABI_VALUE_FLOAT:
        memcpy( &bits, &value.float_value, sizeof( bits ) );
        if ( !finite_bits( bits ) ) return false;
        break;
    case POCKETOS_ABI_VALUE_STRING:
        while ( len < POCKETOS_ABI_STRING_BYTES && value.string_value[len] )
            ++len;
        if ( len == POCKETOS_ABI_STRING_BYTES ) return false;
        break;
    default:
        break;
    }

    memset( dst, 0, POCKETOS_VM_VALUE_BYTES );
    put32( dst, value.type );

    if ( value.type == POCKETOS_ABI_VALUE_STRING )
        memcpy( dst + 4, value.string_value, len );
    else
        put32( dst + 4, bits );

    return true;
}

bool decode_value( const uint8_t* src, PocketOSAbiValue& value ) {
    value = {};
    value.struct_size = sizeof( value );
    value.type = u32( src );

    const uint32_t bits = u32( src + 4 );

    switch ( value.type ) {
    case POCKETOS_ABI_VALUE_BOOL:
        if ( bits > 1 ) return false;
        value.int_value = static_cast<int32_t>( bits );
        return true;
    case POCKETOS_ABI_VALUE_INT:
        // Interpret bits explicitly, avoiding an out-of-range unsigned-to-signed cast.
        value.int_value = bits <= 0x7fffffffu ? static_cast<int32_t>( bits )
                                              : -1 - static_cast<int32_t>( 0xffffffffu - bits );
        return true;
    case POCKETOS_ABI_VALUE_FLOAT:
        if ( !finite_bits( bits ) ) return false;
        memcpy( &value.float_value, &bits, sizeof( bits ) );
        return true;
    case POCKETOS_ABI_VALUE_STRING: {
        size_t len = 0;

        while ( len < POCKETOS_ABI_STRING_BYTES && src[4 + len] )
            ++len;

        if ( len == POCKETOS_ABI_STRING_BYTES ) return false;
        memcpy( value.string_value, src + 4, len );
        return true;
    }

    // EMPTY is a valid read/constant, not a writable service value.
    default:
        return false;
    }
}

} // namespace


bool pocket_os_vm_load( PocketOSVm& vm, const void* data, size_t size ) {
    vm = PocketOSVm{};

    if ( !data || size < POCKETOS_VM_HEADER_BYTES || size > POCKETOS_VM_CODE_BYTES ) {
        vm.status = Status::InvalidPackage;
        return false;
    }

    const auto* p = static_cast<const uint8_t*>( data );

    if ( p[0] != 'P' || p[1] != 'V' || p[2] != 'M' || p[3] != '1' ) {
        vm.status = Status::InvalidPackage;
        return false;
    }

    vm.memory_size = u16( p + 4 );
    vm.code_size = u16( p + 6 );

    if ( vm.memory_size > POCKETOS_VM_MEMORY_BYTES || vm.code_size != size - POCKETOS_VM_HEADER_BYTES ) {
        vm.status = Status::MemoryBounds;
        return false;
    }

    for ( unsigned i = 0; i < 4; ++i )
        vm.entry[i] = u16( p + 8 + i * 2 );

    memcpy( vm.code, p + POCKETOS_VM_HEADER_BYTES, vm.code_size );
    return pocket_os_vm_validate( vm );
}

bool pocket_os_vm_validate( PocketOSVm& vm ) {
    reset_diagnostics( vm );

    if ( vm.memory_size > POCKETOS_VM_MEMORY_BYTES || vm.code_size > POCKETOS_VM_BODY_BYTES ) {
        vm.status = Status::MemoryBounds;
        return false;
    }

    if ( !vm.code_size ) {
        vm.status = Status::InvalidPackage;
        return false;
    }

    memset( vm.instruction_starts, 0, sizeof( vm.instruction_starts ) );

    // Decode the entire code segment, not just paths that happen to execute.
    // No instruction may start inside another instruction's literal bytes.
    for ( size_t pc = 0; pc < vm.code_size; ) {
        Instruction ins{};
        vm.status = decode( vm, pc, ins );

        if ( vm.status != Status::Ready ) {
            location( vm, pc );
            return false;
        }

        mark_start( vm, pc );
        pc = ins.next;
    }

    for ( size_t entry : vm.entry )
        if ( !is_start( vm, entry ) ) {
            location( vm, entry );
            vm.status = Status::InvalidPackage;
            return false;
        }

    for ( size_t pc = 0; pc < vm.code_size; ) {
        Instruction ins{};
        vm.status = decode( vm, pc, ins );

        if ( vm.status != Status::Ready ) {
            location( vm, pc );
            return false;
        }

        if ( ins.branch && !is_start( vm, ins.target ) ) {
            location( vm, pc );
            vm.status = Status::InvalidPackage;
            return false;
        }

        pc = ins.next;
    }

    vm.host_status = POCKETOS_ABI_OK;
    vm.status = Status::Ready;
    return true;
}

bool pocket_os_vm_instantiate( PocketOSVm& vm ) {
    if ( vm.status != Status::Ready || vm.memory_size > POCKETOS_VM_MEMORY_BYTES ) return false;
    memset( vm.memory, 0, sizeof( vm.memory ) );
    return true;
}

PocketOSVmStatus pocket_os_vm_run(
    PocketOSVm& vm, PocketOSApplicationAbi& host, PocketOSVmLifecycle life, const PocketOSAbiEvent* event ) {
    if ( vm.status != Status::Ready && vm.status != Status::Halted ) return vm.status;
    reset_diagnostics( vm );

    if ( vm.memory_size > POCKETOS_VM_MEMORY_BYTES || vm.code_size > POCKETOS_VM_BODY_BYTES )
        return vm.status = Status::MemoryBounds;

    const unsigned index = static_cast<unsigned>( life );
    if ( index >= 4 ) return vm.status = Status::InvalidPackage;

    if ( !is_start( vm, vm.entry[index] ) ) {
        location( vm, vm.entry[index] );
        return vm.status = Status::InvalidPackage;
    }

    if ( event && event->struct_size < sizeof( *event ) )
        return host_failure( vm, POCKETOS_ABI_INVALID_ARGUMENT );

    const auto abi_status = pocketos_application_abi_validate( &host );
    if ( abi_status != POCKETOS_ABI_OK ) return host_failure( vm, abi_status );

    size_t pc = vm.entry[index];
    vm.host_status = POCKETOS_ABI_OK;
    vm.status = Status::Running;

    const uint32_t limit = vm.budget < POCKETOS_VM_DEFAULT_BUDGET ? vm.budget : POCKETOS_VM_DEFAULT_BUDGET;
    RunClock clock( vm, host );

    if ( clock.expired() ) return vm.status = Status::TimeBudgetExceeded;

        // Check table version/size and the individual callback before dispatch.
        // A table with an optional null slot is still usable for other instructions.
#define REQUIRE_CALLBACK( group, method ) do { \
    const auto s = table_status(host.group); \
    if (s != POCKETOS_ABI_OK) return host_failure(vm, s); \
    if (!host.group->method || !vm.clock_available) return host_failure(vm, POCKETOS_ABI_CAPABILITY_MISSING); \
    if (clock.expired()) return vm.status = Status::TimeBudgetExceeded; \
} while (false)
#define CALL_HOST( group, method, ... ) do { \
    REQUIRE_CALLBACK(group, method); \
    const auto s = host.group->method(host.handle, __VA_ARGS__); \
    if (s != POCKETOS_ABI_OK) { \
        if (clock.expired()) return vm.status = Status::TimeBudgetExceeded; \
        return host_failure(vm, s); \
    } \
} while (false)

    for ( uint32_t used = 0; used < limit; ++used ) {
        location( vm, pc );
        if ( !is_start( vm, pc ) ) return vm.status = Status::InvalidPackage;

        Instruction ins{};
        const auto decoded = decode( vm, pc, ins );

        if ( decoded != Status::Ready ) return vm.status = decoded;
        if ( ins.branch && !is_start( vm, ins.target ) ) return vm.status = Status::InvalidPackage;

        const uint8_t* p = ins.args;
        pc = ins.next;
        ++vm.instructions_executed;

        switch ( ins.op ) {
        case Halt:
            if ( clock.expired() ) return vm.status = Status::TimeBudgetExceeded;
            return vm.status = Status::Halted;
        case Clear:
            CALL_HOST( graphics, clear, u16( p ) );
            break;
        case Text:
            CALL_HOST( graphics, text, i16( p ), i16( p + 2 ), p[4], u16( p + 5 ),
                reinterpret_cast<const char*>( p + 8 ), p[7] );
            break;
        case EventX: {
            uint8_t* dst = vm.memory + u16( p );
            const uint16_t x = event ? static_cast<uint16_t>( event->x ) : 0;

            dst[0] = static_cast<uint8_t>( x );
            dst[1] = static_cast<uint8_t>( x >> 8 );
            break;
        }
        case EventGet: {
            uint32_t value = 0;

            if ( event ) {
                switch ( p[2] ) {
                case 0:
                    value = event->type;
                    break;
                case 1:
                    value = uint32_t( int32_t( event->x ) );
                    break;
                case 2:
                    value = uint32_t( int32_t( event->y ) );
                    break;
                case 3:
                    value = uint32_t( int32_t( event->dx ) );
                    break;
                case 4:
                    value = uint32_t( int32_t( event->dy ) );
                    break;
                case 5:
                    value = event->duration_ms;
                    break;
                }
            }

            put32( vm.memory + u16( p ), value );
            break;
        }
        case RegistryGet:
        case RegistrySet: {
            const auto* service = reinterpret_cast<const char*>( p + 4 );
            const auto* key = service + p[2];
            const bool write = ins.op == RegistrySet;

            if ( !vm.service_policy ||
                !vm.service_policy( vm.service_policy_user, write, service, p[2], key, p[3] ) )
                return host_failure( vm, POCKETOS_ABI_PERMISSION_DENIED );

            uint8_t* cell = vm.memory + u16( p );
            PocketOSAbiValue value{};

            value.struct_size = sizeof( value );

            if ( write ) {
                if ( !decode_value( cell, value ) ) return vm.status = Status::InvalidValue;
                CALL_HOST( services, set, service, p[2], key, p[3], &value );
            } else {
                CALL_HOST( services, get, service, p[2], key, p[3], &value );
                if ( !encode_value( cell, value ) ) return vm.status = Status::InvalidValue;
            }

            break;
        }
        case ValueConst: {
            uint8_t* cell = vm.memory + u16( p );
            memset( cell, 0, POCKETOS_VM_VALUE_BYTES );
            put32( cell, p[2] );

            if ( p[2] == POCKETOS_ABI_VALUE_STRING )
                memcpy( cell + 4, p + 4, p[3] );
            else if ( p[2] != POCKETOS_ABI_VALUE_EMPTY )
                memcpy( cell + 4, p + 3, 4 );

            break;
        }
        case SystemGet: {
            uint32_t value = 0;

            switch ( p[2] ) {
            case 0:
                REQUIRE_CALLBACK( system, capabilities );
                value = host.system->capabilities( host.handle );
                break;
            case 1:
                REQUIRE_CALLBACK( system, millis );
                value = host.system->millis( host.handle );
                break;
            case 2:
                REQUIRE_CALLBACK( system, micros );
                value = host.system->micros( host.handle );
                break;
            case 3:
                REQUIRE_CALLBACK( system, width );
                value = host.system->width( host.handle );
                break;
            case 4:
                REQUIRE_CALLBACK( system, height );
                value = host.system->height( host.handle );
                break;
            }

            put32( vm.memory + u16( p ), value );
            break;
        }
        case SystemTime64: {
            const auto ts = table_status( host.system );
            if ( ts != POCKETOS_ABI_OK ) return host_failure( vm, ts );
            if ( !vm.clock_available ) return host_failure( vm, POCKETOS_ABI_CAPABILITY_MISSING );
            if ( clock.expired() ) return vm.status = Status::TimeBudgetExceeded;

            uint64_t value = 0;
            PocketOSAbiStatus result;

            if ( p[2] == 0 ) {
                if ( host.system->struct_size <
                        offsetof( PocketOSAbiSystemApi, millis64 ) + sizeof( host.system->millis64 ) ||
                    !host.system->millis64 )
                    return host_failure( vm, POCKETOS_ABI_CAPABILITY_MISSING );
                result = host.system->millis64( host.handle, &value );
            } else {
                if ( host.system->struct_size <
                        offsetof( PocketOSAbiSystemApi, micros64 ) + sizeof( host.system->micros64 ) ||
                    !host.system->micros64 )
                    return host_failure( vm, POCKETOS_ABI_CAPABILITY_MISSING );
                result = host.system->micros64( host.handle, &value );
            }

            if ( result != POCKETOS_ABI_OK ) {
                if ( clock.expired() ) return vm.status = Status::TimeBudgetExceeded;
                return host_failure( vm, result );
            }

            put64( vm.memory + u16( p ), value );
            break;
        }
        case ContractCall: {
            const uint16_t operation = u16( p );
            const uint8_t* input = vm.memory + u16( p + 2 );
            const size_t input_size = u16( p + 4 );
            uint8_t* output = vm.memory + u16( p + 6 );
            const size_t capacity = u16( p + 8 );
            uint8_t* result = vm.memory + u16( p + 10 );

            memset( output, 0, capacity );

            size_t written = 0;
            PocketOSAbiStatus status = POCKETOS_ABI_PERMISSION_DENIED;

            if ( !pocketos_contract_operation_privileged( operation ) && vm.contract_policy &&
                vm.contract_policy( vm.contract_policy_user, operation ) ) {
                const auto* table = pocketos_application_abi_contracts( &host );
                if ( !table )
                    status = POCKETOS_ABI_CAPABILITY_MISSING;
                else {
                    status = table_status( table );
                    if ( status == POCKETOS_ABI_OK ) {
                        if ( !table->call || !vm.clock_available ) {
                            status = POCKETOS_ABI_CAPABILITY_MISSING;
                        } else if ( clock.expired() ) {
                            put32( result, uint32_t( POCKETOS_ABI_BACKEND_FAILURE ) );
                            put32( result + 4, 0 );
                            return vm.status = Status::TimeBudgetExceeded;
                        } else if ( operation == POCKETOS_CONTRACT_HTTP_GET &&
                            ( input_size < 6 || input_size > 260 || !u32( input ) || u32( input ) > 1000 ) ) {
                            status = POCKETOS_ABI_INVALID_ARGUMENT;
                        } else if ( operation == POCKETOS_CONTRACT_HTTP_GET ) {
                            // Http.get accepts whole milliseconds. Never pass a
                            // larger timeout than the remaining execution slice.
                            // Keep the guest's original bytes unchanged.
                            if ( clock.limit - vm.elapsed_us < 1000 ) {
                                put32( result, uint32_t( POCKETOS_ABI_BACKEND_FAILURE ) );
                                put32( result + 4, 0 );
                                return vm.status = Status::TimeBudgetExceeded;
                            }

                            const uint32_t remaining_ms = ( clock.limit - vm.elapsed_us ) / 1000;
                            uint8_t bounded[260];

                            memcpy( bounded, input, input_size );
                            if ( u32( input ) > remaining_ms ) put32( bounded, remaining_ms );
                            status = table->call(
                                host.handle, operation, bounded, input_size, output, capacity, &written );
                        } else {
                            status = table->call(
                                host.handle, operation, input, input_size, output, capacity, &written );
                        }
                    }
                }
            }

            // The native callback may fail after partially writing bytes,
            // or incorrectly claim a larger result than the supplied span.
            // Never expose partial/stale output on an ABI failure.
            if ( written > capacity ) status = POCKETOS_ABI_BACKEND_FAILURE;
            if ( status != POCKETOS_ABI_OK ) written = 0;
            memset( output + written, 0, capacity - written );
            put32( result, static_cast<uint32_t>( status ) );
            put32( result + 4, static_cast<uint32_t>( written ) );
            break;
        }
        case Invalidate: {
            REQUIRE_CALLBACK( system, invalidate );

            const auto s = host.system->invalidate( host.handle );

            if ( s != POCKETOS_ABI_OK ) {
                if ( clock.expired() ) return vm.status = Status::TimeBudgetExceeded;
                return host_failure( vm, s );
            }

            break;
        }
        case U32Const:
            put32( vm.memory + u16( p ), u32( p + 2 ) );
            break;
        case U8Get: {
            // Read before writing so the source may alias the destination.
            const uint32_t value = vm.memory[u16( p + 2 )];
            put32( vm.memory + u16( p ), value );
            break;
        }
        case AddU32:
        case SubU32: {
            const uint32_t a = u32( vm.memory + u16( p + 2 ) ), b = u32( vm.memory + u16( p + 4 ) );
            put32( vm.memory + u16( p ), ins.op == AddU32 ? a + b : a - b );
            break;
        }
        case Jump:
            pc = ins.target;
            break;
        case JumpZero:
            if ( !u32( vm.memory + u16( p ) ) ) pc = ins.target;
            break;
        case Pixel:
            CALL_HOST( graphics, pixel, i16( p ), i16( p + 2 ), u16( p + 4 ) );
            break;
        case Line:
            CALL_HOST( graphics, line, i16( p ), i16( p + 2 ), i16( p + 4 ), i16( p + 6 ), u16( p + 8 ) );
            break;
        case Rect:
            CALL_HOST( graphics, rect, i16( p ), i16( p + 2 ), u16( p + 4 ), u16( p + 6 ), u16( p + 8 ),
                p[10], u16( p + 11 ) );
            break;
        case Circle:
            CALL_HOST( graphics, circle, i16( p ), i16( p + 2 ), u16( p + 4 ), u16( p + 6 ), p[8] );
            break;
        }

        // Pure operations remain instruction-bounded. Sample every 16 of them
        // as well, but always check after a native dispatch before any next op.
        if ( ( uses_host( ins.op ) || ( vm.instructions_executed & 15u ) == 0 ) && clock.expired() )
            return vm.status = Status::TimeBudgetExceeded;
    }
#undef CALL_HOST
#undef REQUIRE_CALLBACK
    if ( clock.expired() ) return vm.status = Status::TimeBudgetExceeded;
    return vm.status = Status::BudgetExceeded;
}
