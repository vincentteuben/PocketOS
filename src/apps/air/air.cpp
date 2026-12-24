//
//   ###  ##### ####
//  #   #   #   #   #
//  #####   #   ####
//  #   #   #   #  #
//  #   # ##### #   #
//
//  PocketOS - air
//

// Includes
#include "apps/app_state.h"
#include "apps/air/runtime.h"

// ----------------------------------------------------------------------------
// AIR
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_AIR
namespace {
using namespace pocketos_app;

constexpr uint16_t AIR_ACCENT = 0x55BF;

struct AirState {
    bool was_scanning = false;
};

static void air_scan( PocketOSAppContext& c ) {
#if POCKET_OS_WEB_NETWORK
    c.alert( "AIR", "WiFi scan unavailable in browser", 2500, AIR_ACCENT );
    return;
#endif
    c.service_set_bool( "NETWORK", "scan_request", true );

    ScopedAppState<AirState> state( c );
    if ( state ) state.value.was_scanning = true;
    c.beep( 920, 18 );
}

static PocketOSQuickAction AIR_Q[] = {
    { "SCAN", "Scan WiFi", pocket_os_icon( PocketOSIcon::Network ), air_scan } };

static void air_update( PocketOSAppContext& c ) {
    c.gui_page( "AIR", "NETWORK" );
#if POCKET_OS_WEB_NETWORK
    c.gui_panel( 18, 86, c.width() - 36, 130, 24, true );
    c.center_text( c.service_int( "NETWORK", "browser_online" ) == 1 ? "BROWSER ONLINE" : "BROWSER OFFLINE",
        130, PocketOSTextSize::Normal, c.theme_color( STD1 ) );
    c.center_text(
        "Internet reachability not verified", 260, PocketOSTextSize::Small, c.theme_color( STD0 ) );
    c.center_text(
        "WiFi scan / SSID / RSSI unavailable", 302, PocketOSTextSize::Small, c.theme_color( STD0 ) );
    return;
#endif

    const bool scanning = c.service_bool( "NETWORK", "scanning" );
    const int count = c.service_int( "NETWORK", "count" );
    const int rssi = c.service_int( "NETWORK", "rssi" );
    const char* ssid = c.service_string( "NETWORK", "ssid", "-" );

    ScopedAppState<AirState> state( c );

    if ( state.value.was_scanning && !scanning ) {
        state.value.was_scanning = false;

        char message[48];
        snprintf( message, sizeof( message ), "%d found | %s", count, ssid );
        c.alert( "WiFi scan complete", message, 3000, AIR_ACCENT );
    }

    char count_text[12];
    char rssi_text[16];

    snprintf( count_text, sizeof( count_text ), "%d", count );
    snprintf( rssi_text, sizeof( rssi_text ), "%d dBm", rssi );

    c.gui_metric( 18, 82, 160, 100, "NETS", scanning ? "..." : count_text, 1 );
    c.gui_metric( 190, 82, 160, 100, "SIGNAL", count ? rssi_text : "--", 0 );
    c.gui_panel( 18, 210, c.width() - 36, 108, 24, true );
    c.center_text( count ? ssid : "Tap to scan", 210 + ( 108 - c.text_height() ) / 2,
        PocketOSTextSize::Normal, c.theme_color( STD1 ) );
    c.gui_button( 70, 350, 228, 58, scanning ? "SCANNING" : "SCAN", scanning, false );
}

static bool air_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type != PocketOSEventType::Tap || event.y < 200 ) return false;
    air_scan( c );
    return true;
}

} // namespace


PocketOSApp pocket_os_air_app() {
    return pocketos_app::make_descriptor( "AIR", "Wireless scanner", pocket_os_app_icon( "AIR" ), nullptr,
        air_update, nullptr, air_event, AIR_Q, 1, nullptr, 0, AIR_ACCENT, true );
}
#endif
