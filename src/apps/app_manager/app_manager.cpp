// ----------------------------------------------------------------------------
// APP MANAGER
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_APPMGR
constexpr uint16_t APPMGR_ACCENT = 0xFFE0;
static PocketOSListViewState APP_LIST;

static void apps_update(PocketOSAppContext& c) {
    const int count = c.service_int("APPMGR", "count");
    auto view = c.gui_list_begin(APP_LIST, "APPS", "INSTALLED", count, 76);
    if (count <= 0) return;

    for (int i = view.first; i <= view.last; ++i) {
        char key[24];
        snprintf(key, sizeof(key), "item%d_id", i);
        const char* id = c.service_string("APPMGR", key, "?");
        snprintf(key, sizeof(key), "item%d_desc", i);
        const char* description = c.service_string("APPMGR", key, "");
        c.gui_list_item(view, i, id, description, nullptr, false);
    }
    c.gui_list_end(view, APP_LIST);
}

static bool apps_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    return c.gui_list_event(APP_LIST, event, c.service_int("APPMGR", "count"));
}
#endif
