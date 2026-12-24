//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - storage
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {
bool service_storage_init( ServiceContext& ) {
    return true;
}

void service_storage_update( ServiceContext& c ) {
    c.push( "ready", PocketOSValue::boolean( c.driver_bool( "STORAGE", "ready" ) ) );
    c.push( "mb", PocketOSValue::integer( c.driver_int( "STORAGE", "mb" ) ) );

    const int total = c.driver_int( "STORAGE", "total_mb", -1 );
    const int free = c.driver_int( "STORAGE", "free_mb", -1 );

    c.push( "total_mb", PocketOSValue::integer( total >= 0 ? total : -1 ) );

    // Reject internally inconsistent data instead of displaying a fake gauge.
    c.push( "free_mb", PocketOSValue::integer( free >= 0 && ( total < 0 || free <= total ) ? free : -1 ) );
}
}
