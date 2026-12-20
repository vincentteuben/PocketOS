#include "pocketos/internal.h"
namespace pocketos {
bool driver_input_init(DriverContext& c) {
    c.push("touch_ready", PocketOSValue::boolean(c.hw().touch_ready));
    c.push("buttons_ready", PocketOSValue::boolean(c.hw().buttons_ready));
    c.push("button_count", PocketOSValue::integer(c.platform().button_count));
    return true;
}

void driver_input_update(DriverContext& c) {
    uint32_t total = c.hw().button_left_count + c.hw().button_right_count;
    for (uint8_t index = 0; index < c.platform().button_count && index < 32;
         ++index) {
        total += c.hw().button_press_count[index];
    }
    c.push("touch_ready", PocketOSValue::boolean(c.hw().touch_ready));
    c.push("buttons_ready", PocketOSValue::boolean(c.hw().buttons_ready));
    c.push("touching", PocketOSValue::boolean(c.hw().touching));
    c.push("x", PocketOSValue::integer(c.hw().touch_x));
    c.push("y", PocketOSValue::integer(c.hw().touch_y));
    c.push("left_count", PocketOSValue::integer(
        static_cast<int>(c.hw().button_left_count)));
    c.push("right_count", PocketOSValue::integer(
        static_cast<int>(c.hw().button_right_count)));
    c.push("button_count", PocketOSValue::integer(c.platform().button_count));
    c.push("total_presses", PocketOSValue::integer(static_cast<int>(total)));
}
}
