// ----------------------------------------------------------------------------
// REGISTRY
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_REGISTRY
constexpr uint16_t REGISTRY_ACCENT = 0x07FF;
static PocketOSListViewState REG_LIST;

static void registry_update(PocketOSAppContext& c) {
    const int count = c.service_int("SYSREG", "count");
    auto view = c.gui_list_begin(REG_LIST, "REGISTRY", "SYSTEM", count, 76);
    if (count <= 0) return;

    c.service_set_int("SYSREG", "view_start", view.first);
    for (int i = view.first; i <= view.last; ++i) {
        const int row = i - view.first;
        char key[24];

        snprintf(key, sizeof(key), "row%d_path", row);
        const char* path = c.service_string("SYSREG", key, "");
        snprintf(key, sizeof(key), "row%d_group", row);
        const char* group = c.service_string("SYSREG", key, "");
        snprintf(key, sizeof(key), "row%d_value", row);
        const char* value = c.service_string("SYSREG", key, "");

        c.gui_list_item(view, i, path, group, value, false);
    }
    c.gui_list_end(view, REG_LIST);
}

static bool registry_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    return c.gui_list_event(REG_LIST, event, c.service_int("SYSREG", "count"));
}
#endif
