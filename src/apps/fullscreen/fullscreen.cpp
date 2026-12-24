//
//  ##### #   # #     #      ####  #### ####  ##### ##### #   #
//  #     #   # #     #     #     #     #   # #     #     ##  #
//  ####  #   # #     #      ###  #     ####  ####  ####  # # #
//  #     #   # #     #         # #     #  #  #     #     #  ##
//  #      ###  ##### ##### ####   #### #   # ##### ##### #   #
//
//  PocketOS - fullscreen
//

// Includes
#include "apps/app_support.h"
#include "apps/fullscreen/runtime.h"

#if POCKET_OS_APP_FULLSCREEN
namespace {
using namespace pocketos_app;

constexpr uint16_t FULLSCREEN_ACCENT = 0x07FF;

static void fullscreen_update( PocketOSAppContext& c ) {
    c.clear( c.rgb565( 3, 12, 28 ) );

    for ( int y = 0; y < c.height(); y += 8 ) {
        c.line( 0, y, c.width(), y, c.rgb565( 3, static_cast<uint8_t>( 24 + y * 50 / c.height() ), 52 ) );
    }

    const int edge = c.width() < c.height() ? c.width() : c.height();
    const int side = edge < 160 ? edge / 2 : 128;

    c.draw_image_scaled(
        pocket_os_crown_image(), ( c.width() - side ) / 2, ( c.height() - side ) / 2, side, side );
    c.center_text( "FULL SCREEN FRAME", c.height() - 42, PocketOSTextSize::Small, c.rgb565( 255, 255, 255 ) );
}

} // namespace


PocketOSApp pocket_os_fullscreen_app() {
    return pocketos_app::make_descriptor( "FULLSCREEN", "Chrome-free full-screen frame",
        pocket_os_app_icon( "FULLSCREEN" ), nullptr, fullscreen_update, nullptr, nullptr, nullptr, 0, nullptr,
        0, FULLSCREEN_ACCENT, false, true );
}
#endif
