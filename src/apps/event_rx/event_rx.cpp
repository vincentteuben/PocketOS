//
//  ##### #   # ##### #   # ##### ####  #   #
//  #     #   # #     ##  #   #   #   #  # #
//  ####  #   # ####  # # #   #   ####    #
//  #      # #  #     #  ##   #   #  #   # #
//  #####   #   ##### #   #   #   #   # #   #
//
//  PocketOS - event rx
//

// Includes
#include "apps/ipc_state.h"
#include "apps/event_rx/runtime.h"

#if POCKET_OS_APP_EVENTRX
namespace {
using namespace pocketos_app;

constexpr uint16_t EVENTRX_ACCENT = 0x07E0;

static void eventrx_update( PocketOSAppContext& c ) {
    ScopedEventRxState state( c );
    PocketOSIPCMessage message;

    while ( c.read_message( state.value.sequence, message ) ) {
        state.value.sequence = message.sequence;
        snprintf( state.value.message, sizeof( state.value.message ), "%s", message.payload );
    }

    c.gui_page( "EVENT RX", "IPC CONSUMER" );
    c.gui_panel( 24, 112, c.width() - 48, 190, 28, true );
    c.center_text( state.value.message, 188, PocketOSTextSize::Small, EVENTRX_ACCENT );

    char sequence[32];
    snprintf( sequence, sizeof( sequence ), "sequence %u", (unsigned)state.value.sequence );
    c.center_text( sequence, 330, PocketOSTextSize::Small, c.theme_color( STD0 ) );
}

} // namespace


PocketOSApp pocket_os_event_rx_app() {
    return pocketos_app::make_descriptor( "EVENTRX", "HelloEvent IPC consumer",
        pocket_os_app_icon( "EVENTRX" ), nullptr, eventrx_update, nullptr, nullptr, nullptr, 0, nullptr, 0,
        EVENTRX_ACCENT, false, false, PocketOSPermissionSharedMemory );
}
#endif
