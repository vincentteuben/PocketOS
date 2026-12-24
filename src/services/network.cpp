//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - network
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {

bool service_network_init( ServiceContext& c ) {
    c.push( "scan_request", PocketOSValue::boolean( false ) );
    c.push( "ready", PocketOSValue::boolean( false ) );

    // Only a native connection provider can publish actual association/IP.
    // Browser online and driver readiness must not be interpreted as connected.
    c.push( "connection_known", PocketOSValue::boolean( false ) );
    c.push( "connected", PocketOSValue::boolean( false ) );
    c.push( "ip_address", PocketOSValue::string( "" ) );
    return true;
}

void service_network_update( ServiceContext& c ) {
    auto* s = S( c.os() );
#if POCKET_OS_WEB_NETWORK
    c.push( "browser_online", PocketOSValue::integer( c.hw().network_ready ? 1 : 0 ) );
#endif

    // Forward a one-shot scan request to the platform-facing driver.
    if ( s->service_registry.get_bool( "/NETWORK/scan_request", false ) ) {
        c.driver_push( "NETWORK", "scan_request", PocketOSValue::boolean( true ) );
        c.push( "scan_request", PocketOSValue::boolean( false ) );
    }

    // Publish the current driver snapshot; no transport work belongs here.
    c.push( "ready", PocketOSValue::boolean( c.driver_bool( "NETWORK", "ready" ) ) );
    c.push( "scanning", PocketOSValue::boolean( c.driver_bool( "NETWORK", "scanning" ) ) );
    c.push( "count", PocketOSValue::integer( c.driver_int( "NETWORK", "count" ) ) );
    c.push( "rssi", PocketOSValue::integer( c.driver_int( "NETWORK", "rssi" ) ) );
    c.push( "ssid", PocketOSValue::string( c.driver_string( "NETWORK", "ssid", "-" ) ) );
}

}
