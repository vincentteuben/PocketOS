//
//  ####   ###  #   #  ###  ##### #####  ####  ###
//  #   # #   # ## ## #   #   #     #   #     #   #
//  #   # #   # # # # #   #   #     #   #     #####
//  #   # #   # #   # #   #   #     #   #     #   #
//  ####   ###  #   #  ###    #   #####  #### #   #
//
//  PocketOS - domotica
//

// Includes
#include "apps/app_state.h"
#include "apps/domotica/scene_state.h"
#include "apps/domotica/runtime.h"

#if POCKET_OS_APP_DOMOTICA

namespace {
using namespace pocketos_app;

constexpr uint16_t DOMOTICA_ACCENT = 0xFD20;
static const char* const DOMOTICA_LABELS[] = { "Uit", "Alles Aan", "Gezellig", "Pauper" };
static const char* const DOMOTICA_URLS[] = { POCKETOS_DOMOTICA_OFF_URL, POCKETOS_DOMOTICA_FULL_URL,
    POCKETOS_DOMOTICA_COZY_URL, POCKETOS_DOMOTICA_PAUPER_URL };

static int domotica_request( PocketOSAppContext& c, int i ) {
    char response[96];
    return c.http_get( DOMOTICA_URLS[i], response, sizeof( response ) );
}

static void domotica_report( PocketOSAppContext& c, const SceneResult& result ) {
    if ( !result.completed ) return;

    char message[48];
    snprintf( message, sizeof( message ), "%s: HTTP %d", DOMOTICA_LABELS[result.index], result.status );
    c.alert( "DOMOTICA", message, 2500,
        SceneState::success( result.status ) ? DOMOTICA_ACCENT : c.rgb565( 220, 60, 55 ) );
    c.invalidate();
}

static void domotica_update( PocketOSAppContext& c ) {
    ScopedAppState<SceneState> state( c );
    c.gui_page( "DOMOTICA", "LIGHTS" );
#if POCKET_OS_WEB_NETWORK
    if ( state ) domotica_report( c, state.value.poll( [&]( int i ) { return domotica_request( c, i ); } ) );
#endif
    for ( int i = 0; i < SceneState::count; ++i ) {
        const int x = 18 + ( i % 2 ) * ( ( c.width() - 54 ) / 2 + 18 );
        const int y = 92 + ( i / 2 ) * 126;

        c.gui_button(
            x, y, ( c.width() - 54 ) / 2, 92, DOMOTICA_LABELS[i], false, state.value.selected == i );
    }

    c.center_text( "HTTP GET", 366, PocketOSTextSize::Small, c.theme_color( STD0 ) );
}

static bool domotica_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap || e.y < 82 || e.y >= 344 ) return false;

    const int index = ( ( e.y - 82 ) / 126 ) * 2 + ( e.x >= c.width() / 2 ? 1 : 0 );
    if ( !SceneState::valid( index ) ) return false;

    if ( !DOMOTICA_URLS[index][0] ) {
        c.alert( "DOMOTICA", "Endpoint not configured", 2500, c.rgb565( 220, 60, 55 ) );
        c.invalidate();
        return true;
    }

    ScopedAppState<SceneState> state( c );
    if ( !state ) return false;
#if POCKET_OS_WEB_NETWORK
    constexpr bool asynchronous = true;
#else
    constexpr bool asynchronous = false;
#endif
    domotica_report(
        c, state.value.start( index, asynchronous, [&]( int i ) { return domotica_request( c, i ); } ) );
    return true;
}

} // namespace


PocketOSApp pocket_os_domotica_app() {
    return pocketos_app::make_descriptor( "DOMOTICA", "Four-scene home lighting",
        pocket_os_app_icon( "DOMOTICA" ), nullptr, domotica_update, nullptr, domotica_event, nullptr, 0,
        nullptr, 0, DOMOTICA_ACCENT, false, false, PocketOSPermissionNetwork );
}
#endif
