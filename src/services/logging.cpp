//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - logging
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {
namespace {
constexpr const char* levels[] = { "TRC", "DBG", "INF", "WRN", "ERR" };
}


bool service_logging_init( ServiceContext& c ) {
    c.push( "count", PocketOSValue::integer( 0 ) );
    c.push( "view_offset", PocketOSValue::integer( 0 ) );
    return true;
}

void service_logging_update( ServiceContext& c ) {
    auto* s = S( c.os() );
    const int count = static_cast<int>( s->log_count );

    c.push( "count", PocketOSValue::integer( count ) );

    const int original = s->service_registry.get_int( "/LOG/view_offset", 0 );
    const int offset = clamp_int( original, 0, count > 0 ? count - 1 : 0 );

    if ( offset != original ) c.push( "view_offset", PocketOSValue::integer( offset ) );

    for ( int row = 0; row < 7; ++row ) {
        char key[20], meta[24] = {};
        const auto* record = log_at_age( *s, static_cast<unsigned>( offset + row ) );

        snprintf( key, sizeof( key ), "view%d", row );
        c.push( key, PocketOSValue::string( record ? record->message : "" ) );

        if ( record )
            snprintf( meta, sizeof( meta ), "%s  %.8s",
                levels[clamp_int( static_cast<int>( record->level ), 0, 4 )], record->source );

        snprintf( key, sizeof( key ), "view%d_meta", row );
        c.push( key, PocketOSValue::string( meta ) );
    }

#if POCKET_OS_DRIVER_SERIAL
    if ( !s->log_serial || !s->log_serial_pending ) return;
    const int sent = s->driver_registry.get_int( "/SERIAL/tx_seq", 0 );
    if ( sent != s->driver_registry.get_int( "/SERIAL/tx_done", 0 ) ) return;
    // At most the retained ring is replayed after a disabled or slow consumer.
    // The serial mailbox sequence is independent of the wrapping record ID.
    const auto* record = log_at_age( *s, --s->log_serial_pending );
    if ( record && static_cast<int>( record->level ) >= s->log_min_level ) {
        char line[88];
        snprintf( line, sizeof( line ), "%s %-8s %s",
            levels[clamp_int( static_cast<int>( record->level ), 0, 4 )], record->source, record->message );
        c.driver_push( "SERIAL", "tx", PocketOSValue::string( line ) );
        c.driver_push(
            "SERIAL", "tx_seq", PocketOSValue::integer( sent == INT32_MAX ? INT32_MIN : sent + 1 ) );
    }
#endif
}
} // namespace pocketos
