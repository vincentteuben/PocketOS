//
//  ##### #   # ####  #   # #####
//    #   ##  # #   # #   #   #
//    #   # # # ####  #   #   #
//    #   #  ## #     #   #   #
//  ##### #   # #      ###    #
//
//  PocketOS - input
//

// Includes
#include "apps/app_support.h"
#include "apps/input/runtime.h"

// ----------------------------------------------------------------------------
// INPUT
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_INPUT
namespace {
using namespace pocketos_app;

constexpr uint16_t INPUT_ACCENT = 0xFD20;

static void input_update( PocketOSAppContext& c ) {
    if ( pocketos::display_profile( c.width(), c.height() ) == pocketos::DisplayProfile::XS ) {
        const auto tokens = pocketos::display_tokens( c.width(), c.height() );
        c.clear( c.theme_color( BG0 ) );

        [[maybe_unused]] char line[64];
        auto row = [&]( const char* value, int i ) {
            c.center_text( value, tokens.titlebar + tokens.gap + i * ( tokens.normal_font + tokens.gap ),
                PocketOSTextSize::Normal, c.theme_color( STD1 ) );
        };

        snprintf( line, sizeof( line ), "Buttons %d", c.service_int( "INPUT", "button_count" ) );
        row( line, 0 );
        snprintf( line, sizeof( line ), "Presses %d", c.service_int( "INPUT", "total_presses" ) );
        row( line, 1 );
        row( "ESC / BACKSPACE: HOME", 2 );
        return;
    }

    c.gui_page( "INPUT", "DRIVER / SERVICE" );

    const bool touching = c.service_bool( "INPUT", "touching" );
    const int touch_x = c.service_int( "INPUT", "x" );
    const int touch_y = c.service_int( "INPUT", "y" );
    const int display_w = c.service_int( "VIDEO", "width", c.width() );
    const int display_h = c.service_int( "VIDEO", "height", c.height() );
    const int button_count = c.service_int( "INPUT", "button_count" );
    const int total = c.service_int( "INPUT", "total_presses" );

    c.gui_panel( 18, 82, 220, 244, 24, false );
    c.text( 34, 96, PocketOSTextSize::Small, c.theme_color( STD0 ), "TOUCH SURFACE" );

    const int px = 34 + clamp_unit( display_w > 0 ? touch_x / static_cast<float>( display_w ) : 0.0f ) * 188;
    const int py = 126 + clamp_unit( display_h > 0 ? touch_y / static_cast<float>( display_h ) : 0.0f ) * 180;

    c.fill_circle( px, py, touching ? 18 : 8, touching ? INPUT_ACCENT : c.theme_color( STD0 ) );

    char buttons[12], presses[12], coordinates[24];
    snprintf( buttons, sizeof( buttons ), "%d", button_count );
    snprintf( presses, sizeof( presses ), "%d", total );
    snprintf( coordinates, sizeof( coordinates ), "%d, %d", touch_x, touch_y );
    c.gui_metric( 250, 82, 100, 112, "BUTTONS", buttons, 1 );
    c.gui_metric( 250, 208, 100, 118, "PRESSES", presses, 1 );
    c.gui_list_row( 18, 348, c.width() - 36, "POSITION", coordinates, false );
    c.gui_status_chip( 18, 408, touching ? "TOUCH" : "IDLE", touching );
}

} // namespace


PocketOSApp pocket_os_input_app() {
    return pocketos_app::make_descriptor( "INPUT", "Touch and button monitor", pocket_os_app_icon( "INPUT" ),
        nullptr, input_update, nullptr, nullptr, nullptr, 0, nullptr, 0, INPUT_ACCENT, true );
}
#endif
