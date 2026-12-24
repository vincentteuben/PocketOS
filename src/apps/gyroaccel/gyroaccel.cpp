//
//   #### #   # ####   ###   ###   ####  #### ##### #
//  #      # #  #   # #   # #   # #     #     #     #
//  #  ##   #   ####  #   # ##### #     #     ####  #
//  #   #   #   #  #  #   # #   # #     #     #     #
//   ####   #   #   #  ###  #   #  ####  #### ##### #####
//
//  PocketOS - gyroaccel
//

// Includes
#include "apps/app_support.h"
#include "apps/gyroaccel/runtime.h"

// ----------------------------------------------------------------------------
// GYROACCEL
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_GYROACCEL
namespace {
using namespace pocketos_app;

constexpr uint16_t GYROACCEL_ACCENT = 0x1C9F;

static void motion_bar( PocketOSAppContext& c, int x, const char* axis, float value, float range ) {
    constexpr int BAR_Y = 137;
    constexpr int BAR_WIDTH = 34;
    constexpr int BAR_HEIGHT = 224;
    const float normalized = clamp_unit( ( value / range + 1.0f ) * 0.5f );
    const int knob_y = BAR_Y + static_cast<int>( ( 1.0f - normalized ) * ( BAR_HEIGHT - BAR_WIDTH ) );
    const int fill_y = knob_y + BAR_WIDTH / 2;

    c.text( x + ( BAR_WIDTH - c.text_width( axis, PocketOSTextSize::Small ) ) / 2, 105,
        PocketOSTextSize::Small, c.theme_color( STD1 ), axis );
    c.fill_rect( x, BAR_Y, BAR_WIDTH, BAR_HEIGHT, BAR_WIDTH / 2, c.theme_color( BG1 ) );
    c.fill_rect( x, fill_y, BAR_WIDTH, BAR_Y + BAR_HEIGHT - fill_y, BAR_WIDTH / 2, GYROACCEL_ACCENT );
    c.fill_circle( x + BAR_WIDTH / 2, knob_y + BAR_WIDTH / 2, BAR_WIDTH / 2 + 3, c.theme_color( BG0 ) );
    c.fill_circle( x + BAR_WIDTH / 2, knob_y + BAR_WIDTH / 2, BAR_WIDTH / 2 - 2, GYROACCEL_ACCENT );

    char raw[12];
    snprintf( raw, sizeof( raw ), "%+.1f", value );
    c.text( x + ( BAR_WIDTH - c.text_width( raw, PocketOSTextSize::Small ) ) / 2, 372,
        PocketOSTextSize::Small, c.theme_color( STD0 ), raw );
}

static void gyroaccel_update( PocketOSAppContext& c ) {
    c.gui_page( "GYRO / ACCEL", "RAW IMU" );
#if POCKET_OS_WEB_IMU
    if ( !c.service_bool( "ORIENT", "ready" ) ) {
        c.center_text( "IMU UNAVAILABLE", 240, PocketOSTextSize::Small, c.theme_color( STD1 ) );
        return;
    }
#endif
    const char* axes[] = { "X", "Y", "Z" };
    const int gyro_x[] = { 18, 72, 126 };
    const int accel_x[] = { 210, 264, 318 };
    const char* gyro_keys[] = { "gx", "gy", "gz" };
    const char* accel_keys[] = { "ax", "ay", "az" };

    c.text( 61, 76, PocketOSTextSize::Small, c.theme_color( STD1 ), "GYRO" );
    c.text( 249, 76, PocketOSTextSize::Small, c.theme_color( STD1 ), "ACCEL" );

    for ( int axis = 0; axis < 3; ++axis ) {
        motion_bar( c, gyro_x[axis], axes[axis], c.service_float( "ORIENT", gyro_keys[axis] ), 256.0f );
        motion_bar( c, accel_x[axis], axes[axis], c.service_float( "ORIENT", accel_keys[axis] ), 2.0f );
    }

    c.text( 70, 414, PocketOSTextSize::Small, c.theme_color( STD0 ), "DEG/S" );
    c.text( 268, 414, PocketOSTextSize::Small, c.theme_color( STD0 ), "G" );
}

} // namespace


PocketOSApp pocket_os_gyroaccel_app() {
    return pocketos_app::make_descriptor( "GYROACCEL", "Raw gyroscope and accelerometer",
        pocket_os_app_icon( "GYROACCEL" ), nullptr, gyroaccel_update, nullptr, nullptr, nullptr, 0, nullptr,
        0, GYROACCEL_ACCENT, true );
}
#endif
