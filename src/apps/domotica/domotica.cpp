#if POCKET_OS_APP_DOMOTICA
constexpr uint16_t DOMOTICA_ACCENT = 0xFD20;
static const char* DOMOTICA_LABELS[] = {"Uit", "Alles Aan", "Gezellig", "Pauper"};
static const char* DOMOTICA_URLS[] = {POCKETOS_DOMOTICA_OFF_URL,
    POCKETOS_DOMOTICA_FULL_URL, POCKETOS_DOMOTICA_COZY_URL,
    POCKETOS_DOMOTICA_PAUPER_URL};
static int DOMOTICA_SELECTED = -1;
static void domotica_update(PocketOSAppContext& c) {
    c.gui_page("DOMOTICA", "LIGHTS");
    for (int i = 0; i < 4; ++i) {
        const int x = 18 + (i % 2) * ((c.width() - 54) / 2 + 18);
        const int y = 92 + (i / 2) * 126;
        c.gui_button(x, y, (c.width() - 54) / 2, 92, DOMOTICA_LABELS[i],
                     false, DOMOTICA_SELECTED == i);
    }
    c.center_text("HTTP GET", 366, PocketOSTextSize::Small,
                  c.theme_color(STD0));
}
static bool domotica_event(PocketOSAppContext& c,const PocketOSEvent&e) {
    if (e.type != PocketOSEventType::Tap || e.y < 82 || e.y >= 344) return false;
    const int index = ((e.y - 82) / 126) * 2 + (e.x >= c.width()/2 ? 1 : 0);
    if (index < 0 || index >= 4) return false;
    char response[96];
    const int status = c.http_get(DOMOTICA_URLS[index], response, sizeof(response));
    DOMOTICA_SELECTED = index;
    char message[48];
    snprintf(message, sizeof(message), "%s: HTTP %d", DOMOTICA_LABELS[index], status);
    c.alert("DOMOTICA", message, 2500, status >= 200 && status < 300
        ? DOMOTICA_ACCENT : c.rgb565(220,60,55));
    c.invalidate();
    return true;
}
#endif
