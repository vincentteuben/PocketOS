//
//   ###  ####  ####  #   #  #### ####
//  #   # #   # #   # ## ## #     #   #
//  ##### ####  ####  # # # #  ## ####
//  #   # #     #     #   # #   # #  #
//  #   # #     #     #   #  #### #   #
//
//  PocketOS - app manager
//

// Includes
#include "apps/list_state.h"
#include "apps/app_manager/runtime.h"

// ----------------------------------------------------------------------------
// APP MANAGER
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_APPMGR
namespace {
using namespace pocketos_app;

constexpr uint16_t APPMGR_ACCENT = 0xFFE0;

static void apps_update( PocketOSAppContext& c ) {
    ScopedListState list( c );
    const int count = c.service_int( "APPMGR", "count" );
    auto view = c.gui_list_begin( list.value, "APPS", "INSTALLED", count, 76 );

    if ( count <= 0 ) return;

    for ( int i = view.first; i <= view.last; ++i ) {
        char key[24];
        snprintf( key, sizeof( key ), "item%d_id", i );

        const char* id = c.service_string( "APPMGR", key, "?" );
        snprintf( key, sizeof( key ), "item%d_desc", i );

        const char* description = c.service_string( "APPMGR", key, "" );
        c.gui_list_item( view, i, id, description, nullptr, false );
    }

    c.gui_list_end( view, list.value );
}

static bool apps_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    ScopedListState list( c );
    return c.gui_list_event( list.value, event, c.service_int( "APPMGR", "count" ) );
}

} // namespace


PocketOSApp pocket_os_app_manager_app() {
    return pocketos_app::make_descriptor( "APPMGR", "Application manager", pocket_os_app_icon( "APPMGR" ),
        nullptr, apps_update, nullptr, apps_event, nullptr, 0, nullptr, 0, APPMGR_ACCENT, false );
}
#endif
