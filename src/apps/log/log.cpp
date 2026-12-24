//
//  #      ###   ####
//  #     #   # #
//  #     #   # #  ##
//  #     #   # #   #
//  #####  ###   ####
//
//  PocketOS - log
//

// Includes
#include "apps/list_state.h"
#include "apps/log/runtime.h"

// ----------------------------------------------------------------------------
// LOG
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_LOG
namespace {
using namespace pocketos_app;

constexpr uint16_t LOG_ACCENT = 0xFD20;

static void log_update( PocketOSAppContext& c ) {
    ScopedListState list( c );
    const int count = c.service_int( "LOG", "count" );
    auto view = c.gui_list_begin( list.value, "LOG", "SERVICE", count, 92 );

    if ( count <= 0 ) return;

    c.service_set_int( "LOG", "view_offset", view.first );

    for ( int i = view.first; i <= view.last; ++i ) {
        char key[20];
        snprintf( key, sizeof( key ), "view%d", i - view.first );

        const char* message = c.service_string( "LOG", key, "" );
        snprintf( key, sizeof( key ), "view%d_meta", i - view.first );
        c.gui_list_item( view, i, message, c.service_string( "LOG", key, "" ), nullptr, false );
    }

    c.gui_list_end( view, list.value );
}

static bool log_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    ScopedListState list( c );
    return c.gui_list_event( list.value, event, c.service_int( "LOG", "count" ) );
}

} // namespace


PocketOSApp pocket_os_log_app() {
    return pocketos_app::make_descriptor( "LOG", "Logging monitor", pocket_os_app_icon( "LOG" ), nullptr,
        log_update, nullptr, log_event, nullptr, 0, nullptr, 0, LOG_ACCENT, false );
}
#endif
