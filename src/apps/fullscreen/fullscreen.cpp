#if POCKET_OS_APP_FULLSCREEN
constexpr uint16_t FULLSCREEN_ACCENT = 0x07FF;
static void fullscreen_update(PocketOSAppContext& c) {
    c.clear(c.rgb565(3, 12, 28));
    for (int y = 0; y < c.height(); y += 8) {
        c.line(0, y, c.width(), y,
               c.rgb565(3, static_cast<uint8_t>(24 + y * 50 / c.height()), 52));
    }
    c.draw_image_scaled(pocket_os_crown_image(), c.width()/2-64,
                        c.height()/2-64, 128, 128);
    c.center_text("FULL SCREEN FRAME", c.height()-42,
                  PocketOSTextSize::Small, c.rgb565(255,255,255));
}
#endif
