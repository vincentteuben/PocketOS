//
//  ##### #   # ##### #   # ##### ##### #   #
//  #     #   # #     ##  #   #     #    # #
//  ####  #   # ####  # # #   #     #     #
//  #      # #  #     #  ##   #     #    # #
//  #####   #   ##### #   #   #     #   #   #
//
//  PocketOS - event tx
//

// Includes
#include "apps/ipc_state.h"
#include "apps/event_tx/runtime.h"

#if POCKET_OS_APP_EVENTTX
namespace {
using namespace pocketos_app;

constexpr uint16_t EVENTTX_ACCENT = 0xFFE0;

static void eventtx_update( PocketOSAppContext& c ) {
    ScopedEventTxState state( c );
    c.gui_page( "EVENT TX", "IPC PRODUCER" );
    c.draw_icon_chip( pocket_os_icon( PocketOSIcon::Hello ), c.width() / 2, 150, 56, EVENTTX_ACCENT,
        c.theme_color( BG0 ), 54 );
    c.gui_button( 50, 250, c.width() - 100, 70, "SEND HELLO", false, true );

    char count[32];
    snprintf( count, sizeof( count ), "%u sent", (unsigned)state.value.count );
    c.center_text( count, 348, PocketOSTextSize::Small, c.theme_color( STD0 ) );
}

static bool eventtx_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap || e.y < 230 || e.y > 340 ) return false;

    ScopedEventTxState state( c );
    const uint32_t next = state.value.count + 1u;
    char payload[40];

    snprintf( payload, sizeof( payload ), "HelloEvent #%u", (unsigned)next );

    const bool sent = state && c.publish( "EVENTRX", "hello", payload );
    if ( sent ) state.value.count = next;
    c.alert( "IPC", sent ? "HelloEvent sent" : "Permission denied", 1800, EVENTTX_ACCENT );
    c.invalidate();
    return true;
}

} // namespace


PocketOSApp pocket_os_event_tx_app() {
    return pocketos_app::make_descriptor( "EVENTTX", "HelloEvent IPC producer",
        pocket_os_app_icon( "EVENTTX" ), nullptr, eventtx_update, nullptr, eventtx_event, nullptr, 0, nullptr,
        0, EVENTTX_ACCENT, false, false, PocketOSPermissionSharedMemory );
}
#endif
