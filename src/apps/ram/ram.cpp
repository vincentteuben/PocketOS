#if POCKET_OS_APP_RAM
constexpr uint16_t RAM_ACCENT = 0x55BF;
static void ram_update(PocketOSAppContext& c) {
    c.gui_page("RAM", "MEMORY");
    const int used = c.service_int("SYSINFO", "state_bytes") +
                     c.service_int("SYSINFO", "framebuffer_bytes");
    const int capacity = c.service_int("SYSINFO", "state_capacity", 1) +
                         c.service_int("SYSINFO", "framebuffer_bytes");
    const float fraction = clamp_unit(used / static_cast<float>(capacity));
    char percentage[12];
    snprintf(percentage, sizeof(percentage), "%d%%",
             static_cast<int>(fraction * 100.0f));
    const int x = c.width() / 2 - 92;
    const int y = 105;
    c.center_text("RAM MEMORY", 68, PocketOSTextSize::Small,
                  c.theme_color(STD1));
    c.fill_rect(x, y, 184, 236, 22, c.theme_color(STD0));
    for (int pin = 0; pin < 7; ++pin) {
        c.fill_rect(x - 10, y + 18 + pin * 30, 12, 10, 2,
                    c.theme_color(STD1));
        c.fill_rect(x + 182, y + 18 + pin * 30, 12, 10, 2,
                    c.theme_color(STD1));
    }
    c.fill_rect(x + 18, y + 18, 148, 200, 14, c.theme_color(BG0));
    const int fill = static_cast<int>(200 * fraction);
    c.fill_rect(x + 18, y + 218 - fill, 148, fill, 12, RAM_ACCENT);
    c.center_text(percentage, y + 100, PocketOSTextSize::Normal,
                  c.rgb565(255, 255, 255));
}
#endif
