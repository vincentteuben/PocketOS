//
//  ####  ####  ##### #   # ##### ####   ####
//  #   # #   #   #   #   # #     #   # #
//  #   # ####    #   #   # ####  ####   ###
//  #   # #  #    #    # #  #     #  #      #
//  ####  #   # #####   #   ##### #   # ####
//
//  PocketOS - drivers - serial
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {
bool driver_serial_init( DriverContext& c ) {
    c.push( "ready", PocketOSValue::boolean( c.hw().serial_ready ) );
    c.push( "tx_seq", PocketOSValue::integer( 0 ) );
    c.push( "tx_done", PocketOSValue::integer( 0 ) );
    return true;
}

void driver_serial_update( DriverContext& c ) {
    const int sequence = c.own_int( "tx_seq", 0 );
    if ( sequence == c.own_int( "tx_done", 0 ) ) return;
    if ( c.platform().serial_write ) c.platform().serial_write( c.platform().user, c.own_string( "tx", "" ) );
    c.push( "tx_done", PocketOSValue::integer( sequence ) );
}
} // namespace pocketos
