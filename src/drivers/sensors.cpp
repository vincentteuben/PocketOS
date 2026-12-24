//
//  ####  ####  ##### #   # ##### ####   ####
//  #   # #   #   #   #   # #     #   # #
//  #   # ####    #   #   # ####  ####   ###
//  #   # #  #    #    # #  #     #  #      #
//  ####  #   # #####   #   ##### #   # ####
//
//  PocketOS - drivers - sensors
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {

bool driver_sensors_init( DriverContext& c ) {
    c.push( "imu_ready", PocketOSValue::boolean( c.hw().imu_ready ) );
    c.push( "rtc_ready", PocketOSValue::boolean( c.hw().rtc_ready ) );
    c.push( "power_ready", PocketOSValue::boolean( c.hw().power_ready ) );
    return true;
}

void driver_sensors_update( DriverContext& c ) {
    c.push( "imu_ready", PocketOSValue::boolean( c.hw().imu_ready ) );
    c.push( "rtc_ready", PocketOSValue::boolean( c.hw().rtc_ready ) );
    c.push( "power_ready", PocketOSValue::boolean( c.hw().power_ready ) );
    c.push( "ax", PocketOSValue::real( c.hw().accel_x ) );
    c.push( "ay", PocketOSValue::real( c.hw().accel_y ) );
    c.push( "az", PocketOSValue::real( c.hw().accel_z ) );
    c.push( "gx", PocketOSValue::real( c.hw().gyro_x ) );
    c.push( "gy", PocketOSValue::real( c.hw().gyro_y ) );
    c.push( "gz", PocketOSValue::real( c.hw().gyro_z ) );
    c.push( "hour", PocketOSValue::integer( c.hw().rtc_hour ) );
    c.push( "minute", PocketOSValue::integer( c.hw().rtc_minute ) );
    c.push( "second", PocketOSValue::integer( c.hw().rtc_second ) );
    c.push( "percent", PocketOSValue::integer( c.hw().battery_percent ) );
    c.push( "mv", PocketOSValue::integer( c.hw().battery_mv ) );
    c.push( "charging", PocketOSValue::boolean( c.hw().charging ) );
}

}
