// ----------------------------------------------------------------------------
// STORAGE
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_STORAGE
constexpr uint16_t STORAGE_ACCENT = 0x07FF;

static void storage_update(PocketOSAppContext& c) {
    c.gui_page("STORAGE", "DRIVER / SERVICE");
    const bool ready = c.service_bool("STORAGE", "ready");
    const int megabytes = c.service_int("STORAGE", "mb");
    char value[20];
    snprintf(value, sizeof(value), "%d MB", megabytes);

    c.gui_panel(30, 96, c.width() - 60, 242, 30, true);
    c.fill_rect(84, 140, 200, 142, 20,
                ready ? STORAGE_ACCENT : c.theme_color(STD0));
    c.fill_rect(112, 122, 88, 30, 8,
                ready ? STORAGE_ACCENT : c.theme_color(STD0));
    c.center_text(ready ? value : "NO MEDIA", 195,
                  PocketOSTextSize::Normal, c.rgb565(255, 255, 255));
    c.gui_status_chip(30, 354, ready ? "MOUNTED" : "UNAVAILABLE", ready);
    c.gui_list_row(30, 384, c.width() - 60,
                   "CAPACITY", ready ? value : "--", false);
}
#endif
