//
//  #   # ##### #     #      ###
//  #   # #     #     #     #   #
//  ##### ####  #     #     #   #
//  #   # #     #     #     #   #
//  #   # ##### ##### #####  ###
//
//  PocketOS - hello world
//

// Includes
#include "apps/app_support.h"
#include "apps/hello_world/runtime.h"

// Hello World provides its own implementation and catalogue descriptor.

#if POCKET_OS_APP_HELLO

namespace {
using namespace pocketos_app;


#include "settings.h"

constexpr uint16_t HELLO_ACCENT = 0xFBA0;
static float HELLO_BUTTON_PRESS = 0.0f;

// Reset the button animation whenever the app starts.
static void hello_init( PocketOSAppContext& ) {
    HELLO_BUTTON_PRESS = 0.0f;
}

// Render a compact greeting or the full interactive panel.
static void hello_update( PocketOSAppContext& c ) {
    if ( pocketos::display_profile( c.width(), c.height() ) == pocketos::DisplayProfile::XS ) {
        const auto tokens = pocketos::display_tokens( c.width(), c.height() );
        c.clear( c.theme_color( BG0 ) );

        [[maybe_unused]] char line[64];
        auto row = [&]( const char* value, int i ) {
            c.center_text( value, tokens.titlebar + tokens.gap + i * ( tokens.normal_font + tokens.gap ),
                PocketOSTextSize::Normal, c.theme_color( STD1 ) );
        };

        row( "Hello World!", 0 );
        row( "PocketOS", 1 );
        row( "ONE OS. ONE STYLE.", 2 );
        return;
    }

    constexpr int panel_y = 116;
    constexpr int panel_height = 238;

    c.clear( c.theme_color( PocketOSThemeColor::Background ) );
    c.draw_image( pocket_os_crown_image(), ( c.width() - 64 ) / 2, 32 );
    c.gui_panel( 24, panel_y, c.width() - 48, panel_height, 28, true );
    c.center_text(
        "Hello World!", panel_y + 44, PocketOSTextSize::Normal, c.theme_color( PocketOSThemeColor::Text ) );
    c.gui_button( 62, panel_y + 126, c.width() - 124, 64, "Press Me", HELLO_BUTTON_PRESS > 0.2f, false );
}

// Accept only taps inside the button and acknowledge them through PocketOS.
static bool hello_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type != PocketOSEventType::Tap || event.x < 62 || event.x >= c.width() - 62 || event.y < 242 ||
        event.y >= 306 ) {
        return false;
    }

    HELLO_BUTTON_PRESS = 1.0f;
    c.animate( HELLO_BUTTON_PRESS, 0.0f, 220 );
    c.alert( "HELLO", "Hello World!", 5000, HELLO_ACCENT );
    c.beep( 940, 24 );
    return true;
}


} // namespace


// Register this app with the catalogue.
PocketOSApp pocket_os_hello_world_app() {
    return POCKET_OS_HELLO_WORLD_CATALOGUE_ENTRY;
}
#endif
