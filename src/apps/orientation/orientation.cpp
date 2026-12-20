// ----------------------------------------------------------------------------
// ORIENTATION
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_ORIENTATION
constexpr uint16_t ORIENTATION_ACCENT = 0x1C9F;

static float orientation_lock_value(PocketOSAppContext& c) {
    return c.service_bool("ORIENT", "locked") ? 1.0f : 0.0f;
}

static void orientation_lock_set(PocketOSAppContext& c, float value) {
    c.service_set_bool("ORIENT", "locked", value >= 0.5f);
    c.invalidate();
}

static PocketOSQuickAction ORIENTATION_Q[] = {
    {"LOCK", "LOCK ORIENTATION",
     pocket_os_icon(PocketOSIcon::Orientation), nullptr,
     PocketOSQuickActionKind::Toggle, orientation_lock_value,
     orientation_lock_set, 0.0f, 1.0f, 1.0f, ""}
};

static void orientation_update(PocketOSAppContext& c) {
    c.gui_page("ORIENTATION", "SERVICE");
    const bool landscape = c.service_bool("ORIENT", "landscape");
    const bool locked = c.service_bool("ORIENT", "locked");
    const char* mode = c.service_string("ORIENT", "mode", "PORTRAIT");
    const char* detail = c.service_string("ORIENT", "detail", "PORTRAIT UP");
    const int rotation = c.service_int("ORIENT", "rotation", 0);

    c.center_text(mode, 72, PocketOSTextSize::Normal,
                  c.theme_color(STD1));
    c.center_text(detail, 116, PocketOSTextSize::Small,
                  c.theme_color(STD0));

    if (landscape) {
        c.fill_rect(56, 216, c.width() - 112, 74, 20,
                    ORIENTATION_ACCENT);
        c.rect(86, 196, c.width() - 172, 114, c.theme_color(STD0));
        c.line(86, 253, c.width() - 86, 253, c.theme_color(STD0));
    } else {
        c.fill_rect(132, 174, 104, 158, 20, ORIENTATION_ACCENT);
        c.rect(118, 164, 132, 178, c.theme_color(STD0));
        c.line(118, 196, 250, 196, c.theme_color(STD0));
    }

    char rotation_text[12];
    snprintf(rotation_text, sizeof(rotation_text), "%d DEG", rotation);
    c.center_text(rotation_text, 378, PocketOSTextSize::Small,
                  ORIENTATION_ACCENT);

    const char* status = locked ? "LOCKED" : "AUTO";
    c.text((c.width() - c.text_width(
               status, PocketOSTextSize::Small)) / 2,
           412, PocketOSTextSize::Small,
           locked ? ORIENTATION_ACCENT : c.theme_color(STD0), status);
}
#endif
