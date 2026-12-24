//
//  ####  ####  ##### #   # ##### ####   ####
//  #   # #   #   #   #   # #     #   # #
//  #   # ####    #   #   # ####  ####   ###
//  #   # #  #    #    # #  #     #  #      #
//  ####  #   # #####   #   ##### #   # ####
//
//  PocketOS - drivers - storage
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {
bool driver_storage_init( DriverContext& c ) {
    c.push( "ready", PocketOSValue::boolean( c.hw().storage_ready ) );
    return true;
}

void driver_storage_update( DriverContext& c ) {
    const auto& hw = c.hw();
    c.push( "ready", PocketOSValue::boolean( hw.storage_ready ) );
    c.push( "mb", PocketOSValue::integer( int( hw.storage_mb ) ) );

    // A disconnected or unsupported medium must not keep stale capacity.
    c.push( "total_mb", PocketOSValue::integer( hw.storage_ready ? hw.storage_total_mb : -1 ) );
    c.push( "free_mb", PocketOSValue::integer( hw.storage_ready ? hw.storage_free_mb : -1 ) );
}
}
