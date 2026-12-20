// ----------------------------------------------------------------------------
// LOG
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_LOG
constexpr uint16_t LOG_ACCENT = 0xFD20;
static PocketOSListViewState LOG_LIST;

static void log_update(PocketOSAppContext& c) {
    const int count = c.service_int("LOG", "count");
    auto view = c.gui_list_begin(LOG_LIST, "LOG", "SERVICE", count, 92);
    if (count <= 0) return;

    c.service_set_int("LOG", "view_offset", view.first);
    for (int i = view.first; i <= view.last; ++i) {
        char key[20];
        snprintf(key, sizeof(key), "view%d", i - view.first);
        const char* message=c.service_string("LOG", key, "");
        snprintf(key, sizeof(key), "view%d_meta", i - view.first);
        c.gui_list_item(view, i, message, c.service_string("LOG", key, ""),
                        nullptr, false);
    }
    c.gui_list_end(view, LOG_LIST);
}

static bool log_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    return c.gui_list_event(LOG_LIST, event, c.service_int("LOG", "count"));
}
#endif
