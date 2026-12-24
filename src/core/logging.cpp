//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - logging
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {
void core_log( PocketOS& os, LogLevel level, const char* source, const char* fmt, ... ) {
    auto* s = S( &os );
    auto& record = s->logs[s->log_head];

    s->log_head = ( s->log_head + 1 ) % PocketOS::State::LOG_CAPACITY;
    if ( s->log_count < PocketOS::State::LOG_CAPACITY ) ++s->log_count;
    if ( s->log_serial_pending < PocketOS::State::LOG_CAPACITY ) ++s->log_serial_pending;
    record.seq = ++s->log_write_seq; // sequence may wrap; ring position is independent
    record.ms = os.clock_millis();
    record.level = level;
    str_copy( record.source, sizeof( record.source ), source ? source : "CORE" );

    va_list ap;
    va_start( ap, fmt );
    vsnprintf( record.message, sizeof( record.message ), fmt, ap );
    va_end( ap );
}
} // namespace pocketos


void PocketOS::log_info( const char* source, const char* message ) {
    pocketos::core_log( *this, pocketos::LogLevel::Info, source, "%s", message ? message : "" );
}
