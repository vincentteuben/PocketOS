//
//  #     ##### #   # ##### #
//  #     #     #   # #     #
//  #     ####  #   # ####  #
//  #     #      # #  #     #
//  ##### #####   #   ##### #####
//
//  PocketOS - level
//

// Includes
#include "apps/app_state.h"
#include "apps/level/runtime.h"

// ----------------------------------------------------------------------------
// LEVEL
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_LEVEL
namespace {
using namespace pocketos_app;

constexpr uint16_t LEVEL_ACCENT = 0x07E0;

struct LevelState {
    float roll_zero = 0.0f, pitch_zero = 0.0f;
    float x = 0.0f, y = 0.0f;
};

static void level_zero( PocketOSAppContext& c ) {
    ScopedAppState<LevelState> state( c );
    if ( !state ) return;
    state.value.roll_zero = c.service_float( "ORIENT", "roll" );
    state.value.pitch_zero = c.service_float( "ORIENT", "pitch" );
    c.beep( 820, 20 );
}

static PocketOSQuickAction LEVEL_Q[] = {
    { "ZERO", "Zero current angle", pocket_os_icon( PocketOSIcon::Orientation ), level_zero } };

static void level_update( PocketOSAppContext& c ) {
    c.gui_page( "LEVEL", "IMU" );
#if POCKET_OS_WEB_IMU
    if ( !c.service_bool( "ORIENT", "ready" ) ) {
        c.center_text( "IMU UNAVAILABLE", 240, PocketOSTextSize::Small, c.theme_color( STD1 ) );
        return;
    }
#endif

    ScopedAppState<LevelState> state( c );
    const float roll = c.service_float( "ORIENT", "roll" ) - state.value.roll_zero;
    const float pitch = c.service_float( "ORIENT", "pitch" ) - state.value.pitch_zero;

    state.value.x = state.value.x * 0.82f + c.service_float( "ORIENT", "ax" ) * 0.18f;
    state.value.y = state.value.y * 0.82f + c.service_float( "ORIENT", "ay" ) * 0.18f;

    char roll_text[16];
    char pitch_text[16];

    snprintf( roll_text, sizeof( roll_text ), "%+.1f", roll );
    snprintf( pitch_text, sizeof( pitch_text ), "%+.1f", pitch );

    c.gui_metric( 18, 78, 160, 92, "ROLL", roll_text, 1 );
    c.gui_metric( 190, 78, 160, 92, "PITCH", pitch_text, 1 );

    const int cx = c.width() / 2;
    const int cy = 307;
    const int radius = 103;

    c.gui_panel( 54, 190, 260, 232, 30, false );
    c.circle( cx, cy, radius, c.theme_color( STD0 ) );
    c.line( cx - radius, cy, cx + radius, cy, c.theme_color( BG1 ) );
    c.line( cx, cy - radius, cx, cy + radius, c.theme_color( BG1 ) );

    const int bx = cx + static_cast<int>( fmaxf( -78.0f, fminf( 78.0f, state.value.x * 78.0f ) ) );
    const int by = cy + static_cast<int>( fmaxf( -78.0f, fminf( 78.0f, state.value.y * 78.0f ) ) );

    c.fill_circle( bx, by, 25, c.theme_color( ACC1 ) );
    c.fill_circle( bx - 6, by - 6, 6, c.rgb565( 255, 255, 255 ) );
}

} // namespace


PocketOSApp pocket_os_level_app() {
    return pocketos_app::make_descriptor( "LEVEL", "Orientation level", pocket_os_app_icon( "LEVEL" ),
        nullptr, level_update, nullptr, nullptr, LEVEL_Q, 1, nullptr, 0, LEVEL_ACCENT, true );
}
#endif
