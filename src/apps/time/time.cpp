// ----------------------------------------------------------------------------
// TIME
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_TIME
constexpr uint16_t TIME_ACCENT = 0x07FF;

static void time_update(PocketOSAppContext& c) {
    c.clear(c.theme_color(BG0));

    const char* time = c.service_string("DATETIME", "hhmmss", "--:--:--");
    const PocketOSTextSize size = c.text_width(time, PocketOSTextSize::Big) <=
        c.width() - 36 ? PocketOSTextSize::Big : PocketOSTextSize::Normal;
    c.center_text(time, (c.height() - c.text_height(size)) / 2,
                  size, c.theme_color(STD1));
    c.fill_rect(38, c.height() - 38, c.width() - 76, 5, 3,
                c.theme_color(ACC1));
}
#endif
