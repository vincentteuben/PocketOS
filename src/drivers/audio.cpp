//
//  ####  ####  ##### #   # ##### ####   ####
//  #   # #   #   #   #   # #     #   # #
//  #   # ####    #   #   # ####  ####   ###
//  #   # #  #    #    # #  #     #  #      #
//  ####  #   # #####   #   ##### #   # ####
//
//  PocketOS - drivers - audio
//

// Includes
#include "pocketos/internal.h"
namespace pocketos {
bool driver_audio_init( DriverContext& c ) {
    c.push( "ready", PocketOSValue::boolean( c.hw().audio_ready ) );
    c.push( "muted", PocketOSValue::boolean( S( c.os() )->audio_muted ) );
    c.push( "volume", PocketOSValue::integer( S( c.os() )->audio_volume ) );
    return true;
}

void driver_audio_update( DriverContext& c ) {
    c.push( "ready", PocketOSValue::boolean( c.hw().audio_ready ) );
    c.push( "mic_level", PocketOSValue::real( c.hw().microphone_level ) );
    c.push( "muted", PocketOSValue::boolean( S( c.os() )->audio_muted ) );
    c.push( "volume", PocketOSValue::integer( S( c.os() )->audio_muted ? 0 : S( c.os() )->audio_volume ) );
}
}
