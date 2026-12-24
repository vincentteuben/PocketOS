//
//  ####  ####  ##### #   # ##### ####   ####
//  #   # #   #   #   #   # #     #   # #
//  #   # ####    #   #   # ####  ####   ###
//  #   # #  #    #    # #  #     #  #      #
//  ####  #   # #####   #   ##### #   # ####
//
//  PocketOS - drivers - input
//

// Includes
#include "pocketos/internal.h"
namespace pocketos {
bool driver_input_init( DriverContext& c ) {
    c.push( "touch_ready", PocketOSValue::boolean( c.hw().touch_ready ) );
    c.push( "buttons_ready", PocketOSValue::boolean( c.hw().buttons_ready ) );
    c.push( "button_count", PocketOSValue::integer( c.platform().button_count ) );
    return true;
}

void driver_input_update( DriverContext& c ) {
    uint32_t total = c.hw().button_left_count + c.hw().button_right_count;

    for ( uint8_t index = 0; index < c.platform().button_count && index < 32; ++index ) {
        total += c.hw().button_press_count[index];
    }

    c.push( "touch_ready", PocketOSValue::boolean( c.hw().touch_ready ) );
    c.push( "buttons_ready", PocketOSValue::boolean( c.hw().buttons_ready ) );
    c.push( "touching", PocketOSValue::boolean( c.hw().touching ) );
    c.push( "x", PocketOSValue::integer( c.hw().touch_x ) );
    c.push( "y", PocketOSValue::integer( c.hw().touch_y ) );
    c.push( "left_count", PocketOSValue::integer( static_cast<int>( c.hw().button_left_count ) ) );
    c.push( "right_count", PocketOSValue::integer( static_cast<int>( c.hw().button_right_count ) ) );
    c.push( "button_count", PocketOSValue::integer( c.platform().button_count ) );
    c.push( "total_presses", PocketOSValue::integer( static_cast<int>( total ) ) );
    c.push( "move_x", PocketOSValue::real( c.hw().move_x ) );
    c.push( "move_y", PocketOSValue::real( c.hw().move_y ) );
    c.push( "look_x", PocketOSValue::real( c.hw().look_x ) );
    c.push( "look_y", PocketOSValue::real( c.hw().look_y ) );
    c.push( "look_dx", PocketOSValue::integer( c.hw().look_delta_x ) );
    c.push( "look_dy", PocketOSValue::integer( c.hw().look_delta_y ) );
    c.push( "look_sequence", PocketOSValue::integer( static_cast<int>( c.hw().look_sequence ) ) );
    c.push( "jump_count", PocketOSValue::integer( static_cast<int>( c.hw().jump_count ) ) );
    c.push( "primary_count", PocketOSValue::integer( static_cast<int>( c.hw().primary_count ) ) );
    c.push( "secondary_count", PocketOSValue::integer( static_cast<int>( c.hw().secondary_count ) ) );
    c.push( "reset_count", PocketOSValue::integer( static_cast<int>( c.hw().reset_count ) ) );
    c.push( "select_count", PocketOSValue::integer( static_cast<int>( c.hw().select_count ) ) );
    c.push( "selected_slot", PocketOSValue::integer( c.hw().selected_slot ) );
    c.hw().look_delta_x = 0;
    c.hw().look_delta_y = 0;
}
}
