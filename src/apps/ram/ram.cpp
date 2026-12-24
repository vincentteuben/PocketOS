//
//  ####   ###  #   #
//  #   # #   # ## ##
//  ####  ##### # # #
//  #  #  #   # #   #
//  #   # #   # #   #
//
//  PocketOS - ram
//

// Includes
#include "apps/app_support.h"
#include "apps/ram/runtime.h"

#if POCKET_OS_APP_RAM
namespace {
using namespace pocketos_app;

constexpr uint16_t RAM_ACCENT = 0x55BF;

static void ram_update( PocketOSAppContext& c ) {
    if ( pocketos::display_profile( c.width(), c.height() ) == pocketos::DisplayProfile::XS ) {
        const auto tokens = pocketos::display_tokens( c.width(), c.height() );
        c.clear( c.theme_color( BG0 ) );

        [[maybe_unused]] char line[64];
        auto row = [&]( const char* value, int i ) {
            c.center_text( value, tokens.titlebar + tokens.gap + i * ( tokens.normal_font + tokens.gap ),
                PocketOSTextSize::Normal, c.theme_color( STD1 ) );
        };

        snprintf( line, sizeof( line ), "State %d bytes", c.service_int( "SYSINFO", "state_bytes" ) );
        row( line, 0 );
        snprintf( line, sizeof( line ), "Capacity %d bytes", c.service_int( "SYSINFO", "state_capacity" ) );
        row( line, 1 );
        snprintf(
            line, sizeof( line ), "Framebuffer %d bytes", c.service_int( "SYSINFO", "framebuffer_bytes" ) );
        row( line, 2 );
        return;
    }

    c.gui_page( "RAM", "MEMORY" );

    const int used =
        c.service_int( "SYSINFO", "state_bytes" ) + c.service_int( "SYSINFO", "framebuffer_bytes" );
    const int capacity =
        c.service_int( "SYSINFO", "state_capacity", 1 ) + c.service_int( "SYSINFO", "framebuffer_bytes" );
    const float fraction = clamp_unit( used / static_cast<float>( capacity ) );
    char percentage[12];

    snprintf( percentage, sizeof( percentage ), "%d%%", static_cast<int>( fraction * 100.0f ) );

    const int x = c.width() / 2 - 92;
    const int y = 105;

    c.center_text( "RAM MEMORY", 68, PocketOSTextSize::Small, c.theme_color( STD1 ) );
    c.fill_rect( x, y, 184, 236, 22, c.theme_color( STD0 ) );

    for ( int pin = 0; pin < 7; ++pin ) {
        c.fill_rect( x - 10, y + 18 + pin * 30, 12, 10, 2, c.theme_color( STD1 ) );
        c.fill_rect( x + 182, y + 18 + pin * 30, 12, 10, 2, c.theme_color( STD1 ) );
    }

    c.fill_rect( x + 18, y + 18, 148, 200, 14, c.theme_color( BG0 ) );

    const int fill = static_cast<int>( 200 * fraction );
    c.fill_rect( x + 18, y + 218 - fill, 148, fill, 12, RAM_ACCENT );
    c.center_text( percentage, y + 100, PocketOSTextSize::Normal, c.rgb565( 255, 255, 255 ) );
}

} // namespace


PocketOSApp pocket_os_ram_app() {
    return pocketos_app::make_descriptor( "RAM", "Live memory chip", pocket_os_app_icon( "RAM" ), nullptr,
        ram_update, nullptr, nullptr, nullptr, 0, nullptr, 0, RAM_ACCENT, false );
}
#endif
