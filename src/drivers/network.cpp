//
//  ####  ####  ##### #   # ##### ####   ####
//  #   # #   #   #   #   # #     #   # #
//  #   # ####    #   #   # ####  ####   ###
//  #   # #  #    #    # #  #     #  #      #
//  ####  #   # #####   #   ##### #   # ####
//
//  PocketOS - drivers - network
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {

bool driver_network_init( DriverContext& c ) {
    c.push( "ready", PocketOSValue::boolean( c.hw().network_ready ) );
    c.push( "scan_request", PocketOSValue::boolean( false ) );
    return true;
}

void driver_network_update( DriverContext& c ) {
    // A scan is optional and target-owned. Consume the request even if absent.
    if ( c.own_bool( "scan_request", false ) ) {
        if ( c.platform().network_scan ) c.platform().network_scan( c.platform().user );
        c.push( "scan_request", PocketOSValue::boolean( false ) );
    }

    c.push( "scanning", PocketOSValue::boolean( c.hw().wifi_scanning ) );
    c.push( "count", PocketOSValue::integer( c.hw().wifi_count ) );
    c.push( "rssi", PocketOSValue::integer( c.hw().wifi_rssi ) );
    c.push( "ssid", PocketOSValue::string( c.hw().wifi_ssid ) );
}

}
