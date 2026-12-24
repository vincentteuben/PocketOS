//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - audio
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {

bool service_audio_init( ServiceContext& c ) {
    auto* state = S( c.os() );
    c.push( "command", PocketOSValue::integer( 0 ) );
    c.push( "muted", PocketOSValue::boolean( state->audio_muted ) );
    c.push( "volume", PocketOSValue::integer( state->audio_volume ) );
    return true;
}

void service_audio_update( ServiceContext& c ) {
    auto* state = S( c.os() );
    const bool was_muted = state->audio_muted;

    state->audio_muted = state->service_registry.get_bool( "/AUDIO/muted", state->audio_muted );

    const int volume =
        clamp_int( state->service_registry.get_int( "/AUDIO/volume", state->audio_volume ), 0, 100 );

    if ( volume != state->audio_volume || was_muted != state->audio_muted ) {
        state->audio_volume = volume;
        if ( c.platform().audio_volume ) {
#if defined( POCKETOS_NATIVE_TOUCH_UI ) || defined( POCKETOS_AUDIO_MUTE_VOLUME )
            c.platform().audio_volume( c.platform().user, state->audio_muted ? 0 : volume );
#else
            c.platform().audio_volume( c.platform().user, volume );
#endif
        }
    }

    const int command = state->service_registry.get_int( "/AUDIO/command", 0 );

    if ( command ) {
        const int hz = state->service_registry.get_int( "/AUDIO/hz", state->ui_beep_hz );
        const int duration = state->service_registry.get_int( "/AUDIO/ms", 24 );

        if ( !state->audio_muted && c.platform().audio_tone ) {
            c.platform().audio_tone( c.platform().user, hz, duration );
        }

        c.push( "command", PocketOSValue::integer( 0 ) );
    }

    c.push( "ready", PocketOSValue::boolean( c.driver_bool( "AUDIO", "ready" ) ) );
    c.push( "mic_level", PocketOSValue::real( c.driver_float( "AUDIO", "mic_level" ) ) );
    c.push( "muted", PocketOSValue::boolean( state->audio_muted ) );
    c.push( "volume", PocketOSValue::integer( state->audio_volume ) );
}

} // namespace pocketos
