//
//   ####  ###  #   #  ####  ###  #     #####
//  #     #   # ##  # #     #   # #     #
//  #     #   # # # #  ###  #   # #     ####
//  #     #   # #  ##     # #   # #     #
//   ####  ###  #   # ####   ###  ##### #####
//
//  PocketOS - console
//

// Includes
#include "apps/app_support.h"
#include "apps/console/runtime.h"

// ----------------------------------------------------------------------------
// CONSOLE
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_CONSOLE
namespace {
using namespace pocketos_app;

constexpr uint16_t CONSOLE_ACCENT = 0x36D1;
static bool CONSOLE_SHOW_HINT = true;

static void console_help( PocketOSAppContext& c ) {
    c.console_execute( "?" );
    c.invalidate();
}

static void console_clear( PocketOSAppContext& c ) {
    c.console_clear();
    c.console_execute( "version" );
    c.invalidate();
}

static PocketOSQuickAction CONSOLE_Q[] = {
    { "HELP", "Show command help", pocket_os_icon( PocketOSIcon::Serial ), console_help },
    { "CLEAR", "Clear output", pocket_os_icon( PocketOSIcon::Log ), console_clear } };

static PocketOSSetting CONSOLE_SETTINGS[] = { { "show_hint", "Show keyboard hint", PocketOSSettingType::Bool,
    &CONSOLE_SHOW_HINT, 0.0f, 1.0f, 1.0f, "" } };

static void console_update( PocketOSAppContext& c ) {
    c.gui_page( "Console", CONSOLE_SHOW_HINT ? "TYPE IN CONSOLE WINDOW" : "KERNEL" );

    const int output_y = 78;
    const int output_height = 276;

    c.gui_panel( 14, output_y, c.width() - 28, output_height, 18, false );

    const int line_height = c.text_height( PocketOSTextSize::Small ) + 2;
    const int visible = ( output_height - 20 ) / line_height;
    const int count = static_cast<int>( c.console_output_count() );
    const int first = count > visible ? count - visible : 0;
    int y = output_y + 10;

    for ( int index = first; index < count; ++index ) {
        c.text( 24, y, PocketOSTextSize::Small, c.theme_color( STD1 ),
            c.console_output_line( static_cast<size_t>( index ) ) );
        y += line_height;
    }

    c.gui_panel( 14, 370, c.width() - 28, 58, 18, true );
    c.text( 24, 386, PocketOSTextSize::Small, c.theme_color( ACC1 ), ">" );
    c.text( 44, 386, PocketOSTextSize::Small, c.theme_color( STD1 ), c.console_input() );
}

static bool console_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type != PocketOSEventType::Tap || event.y < 70 ) return false;
    c.service_set_bool( "INPUT", "text_focus", true );
    c.alert( "KEYBOARD", "Type, then press Enter", 1800, CONSOLE_ACCENT );
    c.invalidate();
    return true;
}

} // namespace


PocketOSApp pocket_os_console_app() {
    return pocketos_app::make_descriptor( "CONSOLE", "Kernel command interface",
        pocket_os_app_icon( "CONSOLE" ), nullptr, console_update, nullptr, console_event, CONSOLE_Q, 2,
        CONSOLE_SETTINGS, 1, CONSOLE_ACCENT, false );
}
#endif
