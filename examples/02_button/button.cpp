#include "pocketos/app.h"

bool button_event(PocketOSAppContext& app, const PocketOSEvent& event) {
    if (event.type != PocketOSEventType::Tap) return false;
    app.alert("Button", "Pressed");
    return true;
}

void button_render(PocketOSAppContext& app) {
    app.gui_page("BUTTON");
    app.gui_button(32, 180, app.width() - 64, 60, "PRESS ME");
}
