// ----------------------------------------------------------------------------
// LEVEL
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_LEVEL
constexpr uint16_t LEVEL_ACCENT = 0x07E0;
static float LEVEL_ROLL_ZERO = 0.0f;
static float LEVEL_PITCH_ZERO = 0.0f;
static float LEVEL_X = 0.0f;
static float LEVEL_Y = 0.0f;

static void level_zero(PocketOSAppContext& c) {
    LEVEL_ROLL_ZERO = c.service_float("ORIENT", "roll");
    LEVEL_PITCH_ZERO = c.service_float("ORIENT", "pitch");
    c.beep(820, 20);
}

static PocketOSQuickAction LEVEL_Q[] = {
    {"ZERO", "Zero current angle",
     pocket_os_icon(PocketOSIcon::Orientation), level_zero}
};

static void level_update(PocketOSAppContext& c) {
    c.gui_page("LEVEL", "IMU");

    const float roll = c.service_float("ORIENT", "roll") - LEVEL_ROLL_ZERO;
    const float pitch = c.service_float("ORIENT", "pitch") - LEVEL_PITCH_ZERO;
    LEVEL_X = LEVEL_X * 0.82f + c.service_float("ORIENT", "ax") * 0.18f;
    LEVEL_Y = LEVEL_Y * 0.82f + c.service_float("ORIENT", "ay") * 0.18f;

    char roll_text[16];
    char pitch_text[16];
    snprintf(roll_text, sizeof(roll_text), "%+.1f", roll);
    snprintf(pitch_text, sizeof(pitch_text), "%+.1f", pitch);

    c.gui_metric(18, 78, 160, 92, "ROLL", roll_text, 1);
    c.gui_metric(190, 78, 160, 92, "PITCH", pitch_text, 1);

    const int cx = c.width() / 2;
    const int cy = 307;
    const int radius = 103;
    c.gui_panel(54, 190, 260, 232, 30, false);
    c.circle(cx, cy, radius, c.theme_color(STD0));
    c.line(cx - radius, cy, cx + radius, cy, c.theme_color(BG1));
    c.line(cx, cy - radius, cx, cy + radius, c.theme_color(BG1));

    const int bx = cx + static_cast<int>(fmaxf(-78.0f, fminf(78.0f,
        LEVEL_X * 78.0f)));
    const int by = cy + static_cast<int>(fmaxf(-78.0f, fminf(78.0f,
        LEVEL_Y * 78.0f)));
    c.fill_circle(bx, by, 25, c.theme_color(ACC1));
    c.fill_circle(bx - 6, by - 6, 6, c.rgb565(255, 255, 255));
}
#endif
