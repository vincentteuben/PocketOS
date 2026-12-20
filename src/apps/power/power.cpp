// ----------------------------------------------------------------------------
// POWER
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_POWER
constexpr uint16_t POWER_ACCENT = 0x07E0;
static void power_update(PocketOSAppContext& c) {
    c.gui_page("POWER", "BATTERY");

    const int percent = c.service_int("POWER", "percent");
    const int millivolts = c.service_int("POWER", "mv");
    const bool charging = c.service_bool("POWER", "charging");
    const bool usb = c.service_bool("POWER", "usb");

    char percent_text[12];
    char voltage_text[16];
    if(percent>=0)snprintf(percent_text, sizeof(percent_text), "%d%%", percent);
    else snprintf(percent_text,sizeof(percent_text),"--");
    if(millivolts>=0)snprintf(voltage_text, sizeof(voltage_text), "%.2fV", millivolts / 1000.0f);
    else snprintf(voltage_text,sizeof(voltage_text),"--");

    c.gui_metric(18, 82, c.width() - 36, 122,
                 "BATTERY", percent_text, charging ? 3 : 2);
    if(percent>=0)c.gui_progress(42, 245, c.width() - 84, percent / 100.0f, 0, true);
    c.gui_metric(18, 302, 160, 100, "VOLTS", voltage_text, 0);
    c.gui_metric(190, 302, 160, 100, "SOURCE",
                 usb ? "PLUG" : percent<0 ? "UNKNOWN" : "BATTERY", usb ? 3 : 0);
    if (usb) {
        c.fill_rect(c.width() / 2 - 20, 218, 40, 44, 8, POWER_ACCENT);
        c.line(c.width() / 2 - 10, 204, c.width() / 2 - 10, 220,
               POWER_ACCENT);
        c.line(c.width() / 2 + 10, 204, c.width() / 2 + 10, 220,
               POWER_ACCENT);
    }
}
#endif
