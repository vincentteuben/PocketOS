// ----------------------------------------------------------------------------
// REPL
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_REPL
constexpr uint16_t REPL_ACCENT = 0x36D1;
static bool REPL_SHOW_HINT = true;

static void repl_help(PocketOSAppContext& c) {
    c.repl_execute("?");
    c.invalidate();
}

static void repl_clear(PocketOSAppContext& c) {
    c.repl_clear();
    c.repl_execute("version");
    c.invalidate();
}

static PocketOSQuickAction REPL_Q[] = {
    {"HELP", "Show command help", pocket_os_icon(PocketOSIcon::Serial), repl_help},
    {"CLEAR", "Clear output", pocket_os_icon(PocketOSIcon::Log), repl_clear}
};

static PocketOSSetting REPL_SETTINGS[] = {
    {"show_hint", "Show keyboard hint", PocketOSSettingType::Bool,
     &REPL_SHOW_HINT, 0.0f, 1.0f, 1.0f, ""}
};

static void repl_update(PocketOSAppContext& c) {
    c.gui_page("REPL", REPL_SHOW_HINT ? "TYPE IN REPL WINDOW" : "KERNEL");
    const int output_y = 78;
    const int output_height = 276;
    c.gui_panel(14, output_y, c.width() - 28, output_height, 18, false);

    const int line_height = c.text_height(PocketOSTextSize::Small) + 2;
    const int visible = (output_height - 20) / line_height;
    const int count = static_cast<int>(c.repl_output_count());
    const int first = count > visible ? count - visible : 0;
    int y = output_y + 10;
    for (int index = first; index < count; ++index) {
        c.text(24, y, PocketOSTextSize::Small, c.theme_color(STD1),
               c.repl_output_line(static_cast<size_t>(index)));
        y += line_height;
    }

    c.gui_panel(14, 370, c.width() - 28, 58, 18, true);
    c.text(24, 386, PocketOSTextSize::Small, c.theme_color(ACC1), ">");
    c.text(44, 386, PocketOSTextSize::Small, c.theme_color(STD1),
           c.repl_input());
}

static bool repl_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    if (event.type != PocketOSEventType::Tap || event.y < 70) return false;
    c.service_set_bool("INPUT", "text_focus", true);
    c.alert("KEYBOARD", "Type, then press Enter", 1800, REPL_ACCENT);
    c.invalidate();
    return true;
}
#endif
