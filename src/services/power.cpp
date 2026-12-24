//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - power
//

// Includes
#include "pocketos/internal.h"
namespace pocketos {
bool service_power_init( ServiceContext& ) {
    return true;
}

void service_power_update( ServiceContext& c ) {
#if POCKET_OS_WEB_POWER
    c.push( "ready", PocketOSValue::boolean( c.hw().power_ready ) );
    if ( !c.hw().power_ready ) return;
    c.push( "percent", PocketOSValue::integer( c.hw().battery_percent ) );
    c.push( "charging", PocketOSValue::boolean( c.hw().charging ) );
    c.push( "source", PocketOSValue::string( "UNKNOWN" ) );
    c.push( "managed", PocketOSValue::boolean( S( c.os() )->core_mode == PocketOSCoreMode::SleepyCore ) );
    c.push( "mv", PocketOSValue::integer( -1 ) );
    return;
#endif
    c.push( "ready", PocketOSValue::boolean( c.hw().power_ready ) );

    const bool usb = c.hw().usb_power;
    c.push( "percent", PocketOSValue::integer( c.driver_int( "SENSORS", "percent" ) ) );
    c.push( "mv", PocketOSValue::integer( c.driver_int( "SENSORS", "mv" ) ) );
    c.push( "charging", PocketOSValue::boolean( c.driver_bool( "SENSORS", "charging" ) ) );
    c.push( "usb", PocketOSValue::boolean( usb ) );
    c.push( "source", PocketOSValue::string( usb ? "USB" : "BATTERY" ) );
    c.push( "managed", PocketOSValue::boolean( S( c.os() )->core_mode == PocketOSCoreMode::SleepyCore ) );
}
}
