#include "hello_world.h"
#include "pocketos/app.h"

void pocket_os_example_hello_world(PocketOSAppContext& c) {
    c.clear(c.rgb565(8, 25, 46));
    c.draw_image_scaled(pocket_os_crown_image(), c.width()/2-48, 42, 96, 96);
    c.center_text("Hello World!", 176, PocketOSTextSize::Normal,
                  c.rgb565(255,255,255));
    c.gui_button(c.width()/2-100, 250, 200, 64, "Press Me", false, true);
}
