// ----------------------------------------------------------------------------
// AIR
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_AIR
constexpr uint16_t AIR_ACCENT = 0x55BF;
static bool AIR_WAS_SCANNING = false;

static void air_scan(PocketOSAppContext& c) {
    c.service_set_bool("NETWORK", "scan_request", true);
    AIR_WAS_SCANNING = true;
    c.beep(920, 18);
}

static PocketOSQuickAction AIR_Q[] = {
    {"SCAN", "Scan WiFi", pocket_os_icon(PocketOSIcon::Network), air_scan}
};

static void air_update(PocketOSAppContext& c) {
    c.gui_page("AIR", "NETWORK");

    const bool scanning = c.service_bool("NETWORK", "scanning");
    const int count = c.service_int("NETWORK", "count");
    const int rssi = c.service_int("NETWORK", "rssi");
    const char* ssid = c.service_string("NETWORK", "ssid", "-");

    if (AIR_WAS_SCANNING && !scanning) {
        AIR_WAS_SCANNING = false;
        char message[48];
        snprintf(message, sizeof(message), "%d found | %s", count, ssid);
        c.alert("WiFi scan complete", message, 3000, AIR_ACCENT);
    }

    char count_text[12];
    char rssi_text[16];
    snprintf(count_text, sizeof(count_text), "%d", count);
    snprintf(rssi_text, sizeof(rssi_text), "%d dBm", rssi);

    c.gui_metric(18, 82, 160, 100,
                 "NETS", scanning ? "..." : count_text, 1);
    c.gui_metric(190, 82, 160, 100,
                 "SIGNAL", count ? rssi_text : "--", 0);
    c.gui_panel(18, 210, c.width() - 36, 108, 24, true);
    c.center_text(count ? ssid : "Tap to scan",
                  210 + (108 - c.text_height()) / 2,
                  PocketOSTextSize::Normal, c.theme_color(STD1));
    c.gui_button(70, 350, 228, 58,
                 scanning ? "SCANNING" : "SCAN", scanning, false);
}

static bool air_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    if (event.type != PocketOSEventType::Tap || event.y < 200) return false;
    air_scan(c);
    return true;
}
#endif
