//
//   ####  ###  #   #  ####  ###  #     #####
//  #     #   # ##  # #     #   # #     #
//  #     #   # # # #  ###  #   # #     ####
//  #     #   # #  ##     # #   # #     #
//   ####  ###  #   # ####   ###  ##### #####
//
//  PocketOS - linux console - operator commands
//

#pragma once

// Includes
#include "pocketos/internal.h"
#include "pocketos/registry_schema.h"
#include "abi/contract_operations.h"
#include "runtime/vm_instance.h"
#include "platform.h"

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <sstream>
#include <tuple>
#include <vector>

namespace linux_console {

inline bool number( const std::string& text, int& value ) {
    char* end = nullptr;
    errno = 0;

    const auto parsed = std::strtol( text.c_str(), &end, 10 );
    if ( errno || end == text.c_str() || *end || parsed < INT32_MIN || parsed > INT32_MAX ) return false;
    value = int( parsed );
    return true;
}

inline bool hex_bytes( const std::string& text, std::vector<uint8_t>& bytes, size_t limit ) {
    if ( text.size() % 2 || text.size() / 2 > limit ) return false;

    auto nibble = []( char c ) {
        if ( c >= '0' && c <= '9' ) return c - '0';
        if ( c >= 'a' && c <= 'f' ) return c - 'a' + 10;
        if ( c >= 'A' && c <= 'F' ) return c - 'A' + 10;
        return -1;
    };

    for ( size_t i = 0; i < text.size(); i += 2 ) {
        const int hi = nibble( text[i] ), lo = nibble( text[i + 1] );
        if ( hi < 0 || lo < 0 ) return false;
        bytes.push_back( uint8_t( hi * 16 + lo ) );
    }

    return true;
}

inline void hex_dump( const uint8_t* bytes, size_t size ) {
    for ( size_t i = 0; i < size; ++i )
        std::printf( "%s%02x", i ? " " : "", unsigned( bytes[i] ) );
    std::puts( "" );
}

inline const char* vm_status( PocketOSVmStatus status ) {
    const char* names[] = { "Empty", "Ready", "Running", "Halted", "InvalidPackage", "InvalidInstruction",
        "MemoryBounds", "BudgetExceeded", "HostFailure", "InvalidValue", "TimeBudgetExceeded" };
    const auto index = unsigned( status );

    return index < sizeof( names ) / sizeof( names[0] ) ? names[index] : "Unknown";
}

inline const char* instance_status( PocketOSVmInstanceState status ) {
    const char* names[] = { "Empty", "Loaded", "Active", "Exited", "Faulted" };
    return names[unsigned( status )];
}

// Explicit grants belong to the trusted operator, never to the loaded package.
struct Policy {
    std::array<bool, POCKETOS_CONTRACT_OPERATION_COUNT + 1> contracts{};
    std::set<std::tuple<bool, std::string, std::string>> services;

    static bool contract( void* user, uint16_t operation ) {
        const auto& policy = *static_cast<Policy*>( user );
        return pocketos_contract_operation_known( operation ) && policy.contracts[operation];
    }

    static bool service(
        void* user, bool write, const char* service, size_t sn, const char* key, size_t kn ) {
        const auto& policy = *static_cast<Policy*>( user );
        return policy.services.count( { write, std::string( service, sn ), std::string( key, kn ) } ) != 0;
    }
};


class Shell {
public:

    Shell( PocketOS& os, Platform& platform ) : os_( os ), platform_( platform ) {}

    bool quit = false;

    // Ordinary commands still go through the portable Core interpreter. The
    // extra operator commands own only this target's VM and native input.
    bool execute( const std::string& line ) {
        std::istringstream input( line );
        std::string first, second;

        if ( !( input >> first ) || first[0] == '#' ) return true;

        if ( first == "help" ) {
            if ( !( input >> second ) ) {
                pocket_os_console_execute( os_, "help" );
                help();
                return true;
            }

            if ( second == "vm" && end( input ) ) {
                help();
                return true;
            }
        }

        if ( first == "exit" || first == "quit" ) {
            if ( !end( input ) ) return error( "exit takes no arguments" );
            quit = true;
            return true;
        }

        if ( first == "registry" && input >> second && second == "list" ) {
            std::string prefix;

            if ( !end( input ) && ( !( input >> std::quoted( prefix ) ) || !end( input ) ) )
                return error( "registry list [prefix]" );

            list_registry( prefix );
            return true;
        }

        if ( first == "vm" ) return vm_command( input );
        if ( line.size() >= POCKETOS_CONSOLE_LINE_BYTES ) return error( "Core command exceeds 95 bytes" );
        return pocket_os_console_execute( os_, line.c_str() );
    }

private:

    static bool error( const char* message ) {
        std::printf( "ERROR: %s\n", message );
        return false;
    }

    static bool end( std::istringstream& input ) {
        input >> std::ws;
        return input.eof();
    }

    static void help() {
        std::puts( "Linux console commands:\n"
                   "  registry list [prefix]          List all four live Registry layers\n"
                   "  exit                            Exit PocketOS\n"
                   "  vm status                       VM state, runtime status and ABI result\n"
                   "  vm load <path.pvm>              Validate a local PVM1 package\n"
                   "  vm start | tick | stop          Run Init, Update or Exit\n"
                   "  vm event <type> <x> <y> [dx dy duration_ms]  Run Event with a synthetic event\n"
                   "  vm mem [offset count]           Inspect VM memory as hex\n"
                   "  vm allow <id|all|none>          Edit explicit Contract-call grants\n"
                   "  vm grant <read|write> <service> <key>  Grant an exact Registry key\n"
                   "  vm revoke                       Clear all grants\n"
                   "  vm call <id> [hex]              Run one Contract call through PVM1\n"
                   "  vm input <hex> | vm output      Dedicated guest Console stream" );
    }

    void list_registry( const std::string& prefix ) {
        const char* groups[] = { "CORE", "DRIVERS", "SERVICES", "APPS" };

        for ( size_t i = 0; i < pocketos::registry_count( os_ ); ++i ) {
            PocketOSRegistryRow row{};

            if ( !pocketos::registry_read( os_, i, row ) ||
                std::strncmp( row.path, prefix.c_str(), prefix.size() ) )
                continue;

            std::printf( "%s %s [%s] = ", groups[unsigned( row.layer )], row.path,
                pocketos_registry::type_name( row.value.type ) );

            switch ( row.value.type ) {
            case PocketOSValueType::Bool:
                std::puts( row.value.b ? "true" : "false" );
                break;
            case PocketOSValueType::Int:
                std::printf( "%d\n", int( row.value.i ) );
                break;
            case PocketOSValueType::Float:
                std::printf( "%.6g\n", double( row.value.f ) );
                break;
            case PocketOSValueType::String:
                std::puts( row.value.s );
                break;
            default:
                std::puts( "-" );
                break;
            }
        }
    }

    bool active() const { return vm_->state() == PocketOSVmInstanceState::Active; }

    bool load( PocketOSVmInstance& vm, const uint8_t* bytes, size_t size ) {
        return vm.load( os_, "VMHOST", bytes, size, Policy::service, &policy_, Policy::contract, &policy_ );
    }

    static void show_status( const PocketOSVmInstance& vm ) {
        std::printf( "VM %s: %s, ABI %d, memory %zu bytes\n", instance_status( vm.state() ),
            vm_status( vm.vm().status ), int( vm.vm().host_status ), vm.vm().memory_size );

        const auto& state = vm.vm();

        if ( state.last_pc != POCKETOS_VM_NO_LOCATION )
            std::printf( "  pc=%u opcode=0x%02x instructions=%u", unsigned( state.last_pc ),
                unsigned( state.last_opcode ), unsigned( state.instructions_executed ) );
        else
            std::printf( "  pc=- opcode=- instructions=%u", unsigned( state.instructions_executed ) );

        if ( state.clock_available )
            std::printf( " elapsed=%u us\n", unsigned( state.elapsed_us ) );
        else
            std::puts( " elapsed=unavailable" );
    }

    bool load_file( const std::string& path ) {
        if ( active() ) return error( "stop the active VM first" );

        // A failed load must not leave the previous package executable.
        vm_ = std::make_unique<PocketOSVmInstance>();

        std::error_code ec;
        if ( !std::filesystem::is_regular_file( path, ec ) ) return error( "package must be a regular file" );

        std::ifstream file( path, std::ios::binary );
        std::array<uint8_t, POCKETOS_VM_CODE_BYTES + 1> bytes{};

        file.read( reinterpret_cast<char*>( bytes.data() ), bytes.size() );

        const auto count = file.gcount();

        if ( file.bad() || !file.eof() || count <= 0 || size_t( count ) > POCKETOS_VM_CODE_BYTES )
            return error( "cannot read package or package exceeds 768 bytes" );

        const bool ok = load( *vm_, bytes.data(), size_t( count ) );
        show_status( *vm_ );
        return ok;
    }

    bool grant( const std::string& access, const std::string& service, const std::string& key ) {
        if ( access != "read" && access != "write" ) return error( "grant read or write" );
        if ( service.empty() || service.size() > 8 || key.empty() || key.size() > 39 || service == "SYSREG" ||
            service.find( '/' ) != std::string::npos || key.find( '/' ) != std::string::npos )
            return error( "grant requires a service key (no private Registry projection)" );

        if ( access == "write" ) {
            const auto* control = pocketos_registry::find( service.c_str(), key.c_str() );
            if ( !control || !control->enabled )
                return error( "key is not a writable control on this target" );
        } else {
            PocketOSValue value{};
            if ( !os_.app_service_get( service.c_str(), key.c_str(), value ) )
                return error( "service key not found" );
        }

        if ( policy_.services.size() >= 64 ) return error( "grant table full; use vm revoke" );
        policy_.services.emplace( access == "write", service, key );
        std::puts( "OK." );
        return true;
    }

    bool allow( const std::string& selection ) {
        if ( selection == "none" )
            policy_.contracts.fill( false );
        else if ( selection == "all" ) {
            for ( size_t i = 1; i < policy_.contracts.size(); ++i )
                policy_.contracts[i] = !pocketos_contract_operation_privileged( uint16_t( i ) );
        } else {
            int id;

            if ( !number( selection, id ) || id < 1 || size_t( id ) >= policy_.contracts.size() )
                return error( "invalid Contract operation ID" );
            if ( pocketos_contract_operation_privileged( uint16_t( id ) ) )
                return error( "privileged Contract operation cannot be granted" );

            policy_.contracts[size_t( id )] = true;
        }

        std::puts( "OK." );
        return true;
    }

    // Build an ordinary PVM1 package from a bounded wire payload. The same VM,
    // policy, contract table and result record are used as for a loaded package.
    bool call( int id, const std::vector<uint8_t>& data ) {
        if ( active() ) return error( "stop the active VM first" );
        if ( id < 1 || id > POCKETOS_CONTRACT_OPERATION_COUNT ) return error( "invalid Contract ID" );

        std::vector<uint8_t> package( POCKETOS_VM_HEADER_BYTES, 0 );
        std::memcpy( package.data(), "PVM1", 4 );

        auto append16 = [&]( size_t value ) {
            package.push_back( uint8_t( value ) );
            package.push_back( uint8_t( value >> 8 ) );
        };

        // Initialize the input via U32_CONST instructions. Output is separate.
        for ( size_t i = 0; i < data.size(); i += 4 ) {
            package.push_back( 0x09 );
            append16( i );

            for ( size_t j = 0; j < 4; ++j )
                package.push_back( i + j < data.size() ? data[i + j] : 0 );
        }

        constexpr size_t output = 128, record = 504, cap = record - output;
        package.push_back( 0x13 );

        for ( size_t value : { size_t( id ), size_t( 0 ), data.size(), output, cap, record } )
            append16( value );

        package.push_back( 0 );

        const size_t idle = package.size() - POCKETOS_VM_HEADER_BYTES;
        package.push_back( 0 );

        auto header = [&]( size_t at, size_t value ) {
            package[at] = uint8_t( value );
            package[at + 1] = uint8_t( value >> 8 );
        };

        header( 4, POCKETOS_VM_MEMORY_BYTES );
        header( 6, package.size() - POCKETOS_VM_HEADER_BYTES );
        header( 10, idle );
        header( 12, idle );
        header( 14, idle );

        PocketOSVmInstance single;

        if ( !load( single, package.data(), package.size() ) || !single.start() ) {
            show_status( single );
            return false;
        }

        const auto* mem = single.vm().memory;
        auto get32 = [&]( size_t at ) {
            return uint32_t( mem[at] ) | uint32_t( mem[at + 1] ) << 8 | uint32_t( mem[at + 2] ) << 16 |
                uint32_t( mem[at + 3] ) << 24;
        };

        const auto raw = get32( record );
        const int64_t status = raw <= INT32_MAX ? raw : int64_t( raw ) - 4294967296LL;
        const auto bytes = get32( record + 4 );

        std::printf(
            "Contract %d: ABI %lld, %u bytes\n", id, static_cast<long long>( status ), unsigned( bytes ) );
        if ( bytes <= cap ) hex_dump( mem + output, bytes );

        // Recoverable ABI errors are valid VM results, not a VM execution fault.
        return single.stop() && bytes <= cap;
    }

    bool vm_command( std::istringstream& input ) {
        std::string command, a, b, c;

        if ( !( input >> command ) ) {
            help();
            return true;
        }

        if ( command == "status" && end( input ) ) {
            show_status( *vm_ );
            return true;
        }

        if ( command == "load" && input >> std::quoted( a ) && end( input ) ) return load_file( a );
        if ( command == "allow" && input >> a && end( input ) ) return allow( a );
        if ( command == "grant" && input >> a >> b >> c && end( input ) ) return grant( a, b, c );

        if ( command == "revoke" && end( input ) ) {
            policy_ = {};
            std::puts( "OK." );
            return true;
        }

        if ( command == "output" && end( input ) ) {
            platform_.guest.drain();
            return true;
        }

        if ( command == "input" && input >> a && end( input ) ) {
            std::vector<uint8_t> bytes;

            if ( !hex_bytes( a, bytes, 512 ) || !platform_.guest.feed( bytes.data(), bytes.size() ) )
                return error( "invalid hex or guest input queue full" );

            std::puts( "OK." );
            return true;
        }

        if ( command == "call" && input >> a ) {
            int id;
            std::vector<uint8_t> bytes;

            if ( !number( a, id ) ) return error( "invalid Contract ID" );
            if ( !end( input ) && ( !( input >> b ) || !end( input ) || !hex_bytes( b, bytes, 128 ) ) )
                return error( "expected at most 128 input bytes in hex" );

            return call( id, bytes );
        }

        if ( command == "mem" ) {
            int offset = 0, count = int( vm_->vm().memory_size );

            if ( !end( input ) &&
                ( !( input >> a >> b ) || !end( input ) || !number( a, offset ) || !number( b, count ) ) )
                return error( "vm mem [offset count]" );

            const auto size = vm_->vm().memory_size;

            if ( offset < 0 || count < 0 || size_t( offset ) > size ||
                size_t( count ) > size - size_t( offset ) )
                return error( "VM memory bounds" );

            hex_dump( vm_->vm().memory + offset, size_t( count ) );
            return true;
        }

        bool ok = false;

        if ( command == "start" && end( input ) )
            ok = vm_->start();
        else if ( command == "tick" && end( input ) )
            ok = vm_->update();
        else if ( command == "stop" && end( input ) )
            ok = vm_->stop();
        else if ( command == "event" && input >> a >> b >> c ) {
            int type, x, y, dx = 0, dy = 0, duration = 0;

            if ( !number( a, type ) || !number( b, x ) || !number( c, y ) || type < 0 || x < INT16_MIN ||
                x > INT16_MAX || y < INT16_MIN || y > INT16_MAX )
                return error( "invalid event values" );

            if ( !end( input ) ) {
                if ( !( input >> a >> b >> c ) || !end( input ) || !number( a, dx ) || !number( b, dy ) ||
                    !number( c, duration ) || dx < INT16_MIN || dx > INT16_MAX || dy < INT16_MIN ||
                    dy > INT16_MAX || duration < 0 )
                    return error( "invalid event delta or duration" );
            }

            PocketOSAbiEvent event{ sizeof( PocketOSAbiEvent ), uint32_t( type ), int16_t( x ), int16_t( y ),
                int16_t( dx ), int16_t( dy ), uint32_t( duration ) };
            ok = vm_->event( event );
        } else
            return error( "unknown or malformed VM command; help vm" );

        show_status( *vm_ );
        return ok;
    }

    PocketOS& os_;
    Platform& platform_;
    Policy policy_{};
    std::unique_ptr<PocketOSVmInstance> vm_ = std::make_unique<PocketOSVmInstance>();
};

} // namespace linux_console
