// ----------------------------------------------------------------------------
// VIDEO
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_VIDEO
constexpr uint16_t VIDEO_ACCENT = 0x07E0;
constexpr int VIDEO_HISTORY_SIZE = 48;
constexpr float VIDEO_GRAPH_MAX_MS = 40.0f;
static float VIDEO_FRAME_HISTORY[VIDEO_HISTORY_SIZE] = {};
static int VIDEO_HISTORY_HEAD = 0;
static uint32_t VIDEO_HISTORY_MS = 0;

static float video_theme_value(PocketOSAppContext& c) {
    return c.service_bool("THEME", "dark") ? 1.0f : 0.0f;
}

static void video_theme_set(PocketOSAppContext& c, float value) {
    const bool dark = value >= 0.5f;
    if (dark != c.service_bool("THEME", "dark")) {
        c.service_set_bool("THEME", "toggle", true);
    }
    c.invalidate();
}

static float video_brightness_value(PocketOSAppContext& c) {
    return static_cast<float>(c.service_int("VIDEO", "brightness", 80));
}

static void video_brightness_set(PocketOSAppContext& c, float value) {
    c.service_set_int("VIDEO", "brightness", static_cast<int>(value));
    c.invalidate();
}

static PocketOSQuickAction VIDEO_Q[] = {
    {"THEME", "LIGHT / DARK", pocket_os_icon(PocketOSIcon::Theme), nullptr,
     PocketOSQuickActionKind::Toggle, video_theme_value, video_theme_set,
     0.0f, 1.0f, 1.0f, ""},
    {"BRIGHT", "BRIGHTNESS", pocket_os_icon(PocketOSIcon::Video), nullptr,
     PocketOSQuickActionKind::Slider, video_brightness_value,
     video_brightness_set, 5.0f, 100.0f, 5.0f, "%"}
};

static void video_init(PocketOSAppContext&) {
    memset(VIDEO_FRAME_HISTORY, 0, sizeof(VIDEO_FRAME_HISTORY));
    VIDEO_HISTORY_HEAD = 0;
    VIDEO_HISTORY_MS = 0;
}

static void video_update(PocketOSAppContext& c) {
    c.gui_page("VIDEO", "DRIVER");

    const float fps = c.service_float("VIDEO", "fps");
    const float frame_ms = c.service_float("VIDEO", "frame_ms");
    if (VIDEO_HISTORY_MS == 0 || c.millis() - VIDEO_HISTORY_MS >= 250) {
        VIDEO_HISTORY_MS = c.millis();
        VIDEO_FRAME_HISTORY[VIDEO_HISTORY_HEAD] = frame_ms;
        VIDEO_HISTORY_HEAD = (VIDEO_HISTORY_HEAD + 1) % VIDEO_HISTORY_SIZE;
    }

    float graph[VIDEO_HISTORY_SIZE];
    for (int i = 0; i < VIDEO_HISTORY_SIZE; ++i) {
        const float sample = VIDEO_FRAME_HISTORY[
            (VIDEO_HISTORY_HEAD + i) % VIDEO_HISTORY_SIZE];
        graph[i] = fmaxf(0.0f, fminf(1.0f, sample / VIDEO_GRAPH_MAX_MS));
    }

    char fps_text[16];
    char frame_text[16];
    snprintf(fps_text, sizeof(fps_text), "%.1f", fps);
    snprintf(frame_text, sizeof(frame_text), "%.1f ms", frame_ms);

    c.center_text(fps_text, 66, PocketOSTextSize::Big, VIDEO_ACCENT);
    c.center_text("FPS", 132, PocketOSTextSize::Small, c.theme_color(STD0));
    c.gui_metric(c.width() - 132, 76, 114, 74, "FRAME", frame_text, 1);
    constexpr const char* HISTORY_LABEL = "HISTORY";
    constexpr const char* MAX_LABEL = "40MS";
    pocketos::PocketGUIContainer captions(
        {18, 164, c.width() - 36,
         c.text_height(PocketOSTextSize::Small)});
    pocketos::PocketGUILabel history_label(
        {0, 0, c.text_width(HISTORY_LABEL, PocketOSTextSize::Small),
         c.text_height(PocketOSTextSize::Small)},
        HISTORY_LABEL, PocketOSTextSize::Small, c.theme_color(STD0));
    pocketos::PocketGUILabel max_label(
        {0, 0, c.text_width(MAX_LABEL, PocketOSTextSize::Small),
         c.text_height(PocketOSTextSize::Small)},
        MAX_LABEL, PocketOSTextSize::Small, c.theme_color(STD0),
        pocketos::PocketGUITextAlign::Right);
    captions.add_child(history_label, 0, 0,
                       pocketos::PocketGUIAlign::NorthWest);
    captions.add_child(max_label, 0, 0,
                       pocketos::PocketGUIAlign::NorthEast);
    captions.render(c);
    c.gui_line_graph(18, 194, c.width() - 36, c.height() - 214,
                    graph, VIDEO_HISTORY_SIZE, VIDEO_ACCENT);
}
#endif
