//
//  ##### ##### #   # #####
//    #     #   ## ## #
//    #     #   # # # ####
//    #     #   #   # #
//    #   ##### #   # #####
//
//  PocketOS - time
//

// Includes
#include "apps/app_support.h"
// ----------------------------------------------------------------------------
// TIME
// ----------------------------------------------------------------------------
#include "pocketos/app.h"
#include "apps/time/runtime.h"
#if POCKET_OS_APP_TIME
#include "apps/time/display.h"
constexpr uint16_t TIME_ACCENT = 0x07FF;

static void time_update( PocketOSAppContext& c ) {
    if ( c.hidden() ) return; // The digits are rasterized here, not in Graphics.

    const bool dark = c.service_bool( "THEME", "dark", false );
    c.clear( dark ? 0x0000 : 0xffff );

    const char* t = c.service_bool( "DATETIME", "ready", false )
        ? c.service_string( "DATETIME", "hhmm", "--:--" )
        : "--:--";
    pocketos_time::render( c.width(), c.height(), t, [&]( int x, int y, int w, unsigned coverage ) {
        c.fill_rect( x, y, w, 1, 0, pocketos_time::color( dark, coverage ) );
    } );
}

PocketOSApp pocket_os_time_app() {
    return pocketos_app::make_descriptor( "TIME", "Fullscreen time", pocket_os_app_icon( "TIME" ), nullptr,
        time_update, nullptr, nullptr, nullptr, 0, nullptr, 0, TIME_ACCENT, true, true );
}
#endif
