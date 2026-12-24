//
//  ####   ###  #   # ##### ####
//  #   # #   # #   # #     #   #
//  ####  #   # # # # ####  ####
//  #     #   # ## ## #     #  #
//  #      ###  #   # ##### #   #
//
//  PocketOS - power
//

// Includes
#include "apps/app_support.h"
#include "apps/power/runtime.h"

// ----------------------------------------------------------------------------
// POWER
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_POWER
namespace {
using namespace pocketos_app;

constexpr uint16_t POWER_ACCENT = 0x07E0;

static void power_update( PocketOSAppContext& c ) {
    c.gui_page( "POWER", "BATTERY" );
#if POCKET_OS_WEB_POWER
    if ( !c.service_bool( "POWER", "ready" ) ) {
        c.center_text( "BATTERY DATA UNAVAILABLE", 240, PocketOSTextSize::Small, c.theme_color( STD1 ) );
        return;
    }
    const int pct = c.service_int( "POWER", "percent" );
    const bool is_charging = c.service_bool( "POWER", "charging" );
    char pct_text[12];
    snprintf( pct_text, sizeof( pct_text ), "%d%%", pct );
    c.gui_metric( 18, 82, c.width() - 36, 122, "BATTERY", pct_text, is_charging ? 3 : 2 );
    c.gui_progress( 42, 245, c.width() - 84, pct / 100.0f, 0, true );
    c.gui_metric( 18, 302, 160, 100, "VOLTS", "UNKNOWN", 0 );
    c.gui_metric( 190, 302, 160, 100, "CHARGING", is_charging ? "YES" : "NO", 0 );
    return;
#endif

    const int percent = c.service_int( "POWER", "percent" );
    const int millivolts = c.service_int( "POWER", "mv" );
    const bool charging = c.service_bool( "POWER", "charging" );
    const bool usb = c.service_bool( "POWER", "usb" );

    char percent_text[12];
    char voltage_text[16];

    snprintf( percent_text, sizeof( percent_text ), "%d%%", percent );
    snprintf( voltage_text, sizeof( voltage_text ), "%.2fV", millivolts / 1000.0f );

    c.gui_metric( 18, 82, c.width() - 36, 122, "BATTERY", percent_text, charging ? 3 : 2 );
    c.gui_progress( 42, 245, c.width() - 84, percent / 100.0f, 0, true );
    c.gui_metric( 18, 302, 160, 100, "VOLTS", voltage_text, 0 );
    c.gui_metric( 190, 302, 160, 100, "SOURCE", usb ? "PLUG" : "BATTERY", usb ? 3 : 0 );

    if ( usb ) {
        c.fill_rect( c.width() / 2 - 20, 218, 40, 44, 8, POWER_ACCENT );
        c.line( c.width() / 2 - 10, 204, c.width() / 2 - 10, 220, POWER_ACCENT );
        c.line( c.width() / 2 + 10, 204, c.width() / 2 + 10, 220, POWER_ACCENT );
    }
}

} // namespace


PocketOSApp pocket_os_power_app() {
    return pocketos_app::make_descriptor( "POWER", "Battery status", pocket_os_app_icon( "POWER" ), nullptr,
        power_update, nullptr, nullptr, nullptr, 0, nullptr, 0, POWER_ACCENT, true );
}
#endif
