#include "pocketos/internal.h"

namespace pocketos {

static void publish_input(ServiceContext& c) {
    c.push("touch_ready", PocketOSValue::boolean(
        c.driver_bool("INPUT", "touch_ready")));
    c.push("buttons_ready", PocketOSValue::boolean(
        c.driver_bool("INPUT", "buttons_ready")));
    c.push("touching", PocketOSValue::boolean(
        c.driver_bool("INPUT", "touching")));
    c.push("x", PocketOSValue::integer(c.driver_int("INPUT", "x")));
    c.push("y", PocketOSValue::integer(c.driver_int("INPUT", "y")));
    c.push("left_count", PocketOSValue::integer(
        c.driver_int("INPUT", "left_count")));
    c.push("right_count", PocketOSValue::integer(
        c.driver_int("INPUT", "right_count")));
    c.push("button_count", PocketOSValue::integer(
        c.driver_int("INPUT", "button_count")));
    c.push("total_presses", PocketOSValue::integer(
        c.driver_int("INPUT", "total_presses")));
}

bool service_input_init(ServiceContext& c) {
    publish_input(c);
    c.push("text_focus", PocketOSValue::boolean(false));
    return c.driver_bool("INPUT", "touch_ready") ||
           c.driver_bool("INPUT", "buttons_ready");
}

void service_input_update(ServiceContext& c) {
    publish_input(c);
    auto* state = S(c.os());
    const bool requested = state->service_registry.get_bool(
        "/INPUT/text_focus", false);
    if (requested != c.hw().text_input_focus) {
        c.hw().text_input_focus = requested;
        if (c.platform().virtual_keyboard) {
            c.platform().virtual_keyboard(c.platform().user, requested);
        }
    }
    c.push("text_focus", PocketOSValue::boolean(requested));
}

} // namespace pocketos
