// Hello World is deliberately a normal C++ source file. PocketOS currently
// composes built-in apps into one catalogue translation unit, so this file is
// included by pocket_os_apps.cpp instead of being compiled separately.

#if POCKET_OS_APP_HELLO

#include "settings.h"

constexpr uint16_t HELLO_ACCENT = 0xFBA0;
static float HELLO_BUTTON_PRESS = 0.0f;

static void hello_init(PocketOSAppContext&) {
    HELLO_BUTTON_PRESS = 0.0f;
}

static void hello_update(PocketOSAppContext& c) {
    constexpr int panel_y = 116;
    constexpr int panel_height = 238;
    c.clear(c.theme_color(PocketOSThemeColor::Background));
    c.draw_image(pocket_os_crown_image(), (c.width() - 64) / 2, 32);
    c.gui_panel(24, panel_y, c.width() - 48, panel_height, 28, true);
    c.center_text("Hello World!", panel_y + 44,
                  PocketOSTextSize::Normal,
                  c.theme_color(PocketOSThemeColor::Text));
    c.gui_button(62, panel_y + 126, c.width() - 124, 64, "Press Me",
                 HELLO_BUTTON_PRESS > 0.2f, false);
}

static bool hello_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    if (event.type != PocketOSEventType::Tap || event.x < 62 ||
        event.x >= c.width() - 62 || event.y < 242 || event.y >= 306) {
        return false;
    }
    HELLO_BUTTON_PRESS = 1.0f;
    c.animate(HELLO_BUTTON_PRESS, 0.0f, 220);
    c.alert("HELLO", "Hello World!", 5000, HELLO_ACCENT);
    c.beep(940, 24);
    return true;
}

#endif
