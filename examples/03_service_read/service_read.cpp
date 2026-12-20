#include "pocketos/app.h"

void service_read_render(PocketOSAppContext& app) {
    const int battery = app.service_int("POWER", "percent", 0);
    app.gui_page("POWER");
    app.gui_progress(32, 180, app.width() - 64, battery / 100.0f);
}
