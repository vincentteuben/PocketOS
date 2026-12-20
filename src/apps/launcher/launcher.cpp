// ----------------------------------------------------------------------------
// LAUNCHER
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_LAUNCHER
constexpr uint16_t LAUNCHER_ACCENT = 0x259F;
constexpr int LAUNCHER_COLUMNS = 3;
constexpr int LAUNCHER_ROWS = 3;
constexpr int LAUNCHER_PAGE_SIZE = LAUNCHER_COLUMNS * LAUNCHER_ROWS;
static int LAUNCHER_PAGE = 0;

static void launcher_init(PocketOSAppContext&) {
    LAUNCHER_PAGE = 0;
}

static const char* launcher_label(const char* id) {
    if (!id) return "?";
    if (strcmp(id, "REGISTRY") == 0) return "REG";
    if (strcmp(id, "APPMGR") == 0) return "APPS";
    return id;
}

static void launcher_update(PocketOSAppContext& c) {
    const int total = c.service_int("APPMGR", "count");
    const int app_count = total > 0 ? total - 1 : 0;
    const int page_count = app_count > 0
        ? (app_count + LAUNCHER_PAGE_SIZE - 1) / LAUNCHER_PAGE_SIZE : 1;
    if (LAUNCHER_PAGE >= page_count) LAUNCHER_PAGE = page_count - 1;
    c.clear(c.theme_color(BG0));
    const int top = 55;
    const int dots_height = page_count > 1 ? 22 : 4;
    const int cell_width = c.width() / LAUNCHER_COLUMNS;
    const int cell_height = (c.height() - top - dots_height) / LAUNCHER_ROWS;
    const bool touching = c.service_bool("INPUT", "touching");
    const int touch_x = c.service_int("INPUT", "x", -1);
    const int touch_y = c.service_int("INPUT", "y", -1);
    for (int slot = 0; slot < LAUNCHER_PAGE_SIZE; ++slot) {
        const int item = 1 + LAUNCHER_PAGE * LAUNCHER_PAGE_SIZE + slot;
        if (item >= total) break;
        char key[24];
        snprintf(key, sizeof(key), "item%d_id", item);
        const char* id = c.service_string("APPMGR", key, "?");
        snprintf(key, sizeof(key), "item%d_name", item);
        const char* display_name = c.service_string("APPMGR", key, id);
        const int column = slot % LAUNCHER_COLUMNS;
        const int row = slot / LAUNCHER_COLUMNS;
        const int x = column * cell_width;
        const int y = top + row * cell_height;
        const bool pressed = touching && touch_x >= x &&
            touch_x < x + cell_width && touch_y >= y &&
            touch_y < y + cell_height;
        int tile_size = cell_width - 20;
        if (tile_size > cell_height - 12) tile_size = cell_height - 12;
        if (tile_size > 104) tile_size = 104;
        if (tile_size < 58) tile_size = 58;
        const int tile_x = x + (cell_width - tile_size) / 2;
        const int tile_y = y + (cell_height - tile_size) / 2;
        c.fill_rect(tile_x, tile_y, tile_size, tile_size, 13,
                    pressed ? c.theme_color(ACC0)
                            : c.theme_color(ACC1));
        const int icon_size = tile_size >= 92 ? 52 : 36;
        c.draw_image_scaled(pocket_os_app_icon(id),
                            tile_x + (tile_size - icon_size) / 2,
                            tile_y + 8, icon_size, icon_size,
                            c.theme_color(BG0));
        const char* label = launcher_label(display_name);
        c.text(tile_x + (tile_size - c.text_width(
                   label, PocketOSTextSize::Small)) / 2,
               tile_y + tile_size - 22, PocketOSTextSize::Small,
               c.theme_color(BG0), label);
    }
    if (page_count > 1) {
        const int dot_count = page_count < 5 ? page_count : 5;
        const int shown_page = page_count <= 5 ? LAUNCHER_PAGE
            : LAUNCHER_PAGE * 4 / (page_count - 1);
        const int total_width = dot_count * 14;
        for (int i = 0; i < dot_count; ++i) {
            c.fill_circle((c.width() - total_width) / 2 + i * 14 + 7,
                          c.height() - 10, i == shown_page ? 5 : 3,
                          i == shown_page ? c.theme_color(ACC1)
                                          : c.theme_color(STD0));
        }
    }
}

static bool launcher_event(PocketOSAppContext& c,
                           const PocketOSEvent& event) {
    const int total = c.service_int("APPMGR", "count");
    const int app_count = total > 0 ? total - 1 : 0;
    const int page_count = app_count > 0
        ? (app_count + LAUNCHER_PAGE_SIZE - 1) / LAUNCHER_PAGE_SIZE : 1;
    if ((event.type == PocketOSEventType::SwipeUp ||
         event.type == PocketOSEventType::SwipeLeft) && page_count > 1) {
        LAUNCHER_PAGE = (LAUNCHER_PAGE + 1) % page_count;
        return true;
    }
    if ((event.type == PocketOSEventType::SwipeDown ||
         event.type == PocketOSEventType::SwipeRight) && page_count > 1) {
        LAUNCHER_PAGE = (LAUNCHER_PAGE + page_count - 1) % page_count;
        return true;
    }
    constexpr int top = 55;
    if (event.type != PocketOSEventType::Tap || event.y < top) return false;
    const int column = event.x * LAUNCHER_COLUMNS / c.width();
    const int cell_height = (c.height() - top - (page_count > 1 ? 22 : 4)) /
                            LAUNCHER_ROWS;
    const int row = (event.y - top) / cell_height;
    if (column < 0 || column >= LAUNCHER_COLUMNS ||
        row < 0 || row >= LAUNCHER_ROWS) return false;
    const int item = 1 + LAUNCHER_PAGE * LAUNCHER_PAGE_SIZE +
                     row * LAUNCHER_COLUMNS + column;
    if (item >= total) return false;
    char key[24];
    snprintf(key, sizeof(key), "item%d_id", item);
    return c.launch_app(c.service_string("APPMGR", key, ""));
}
#endif
