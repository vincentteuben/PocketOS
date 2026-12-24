//
//   ###  #   # ##### #   #  ###  ##### #####  ###  #   #
//  #   # ##  #   #   ## ## #   #   #     #   #   # ##  #
//  ##### # # #   #   # # # #####   #     #   #   # # # #
//  #   # #  ##   #   #   # #   #   #     #   #   # #  ##
//  #   # #   # ##### #   # #   #   #   #####  ###  #   #
//
//  PocketOS - animation
//

// Includes
#include "apps/app_support.h"
#include "apps/animation/runtime.h"

// ----------------------------------------------------------------------------
// ANIMATION
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_ANIMATION
namespace {
using namespace pocketos_app;

constexpr uint16_t ANIMATION_ACCENT = 0xFD20;
constexpr int ANIMATION_DURATION_MS = 900;

enum AnimationMode { AnimationDirect, AnimationSmooth, AnimationNone };

static int ANIMATION_MODE = AnimationDirect;
static float ANIMATION_PROGRESS = 0.0f;
static constexpr const char* ANIMATION_OPTIONS[] = { "DIRECT", "SMOOTH", "NONE" };
static PocketOSSetting ANIMATION_SETTINGS[] = {
    { "mode", "Animation mode", PocketOSSettingType::Int, &ANIMATION_MODE, 0.0f, 2.0f, 1.0f, "" } };

static void animation_init( PocketOSAppContext& c ) {
    ANIMATION_MODE = AnimationDirect;
    c.animate( ANIMATION_PROGRESS, 0.0f, 0 );
}

static void animation_select( PocketOSAppContext& c, float value, void* ) {
    ANIMATION_MODE = static_cast<int>( value );
    c.animate( ANIMATION_PROGRESS, 0.0f, 0 );
    c.beep( 760, 16 );
}

static void animation_start( PocketOSAppContext& c, void* ) {
    c.animate( ANIMATION_PROGRESS, 0.0f, 0 );

    if ( ANIMATION_MODE == AnimationNone ) {
        c.animate( ANIMATION_PROGRESS, 1.0f, 0 );
    } else {
        c.animate( ANIMATION_PROGRESS, 1.0f, ANIMATION_DURATION_MS );
    }

    c.beep( 900, 20 );
}

static float animation_visual_progress() {
    const float progress =
        ANIMATION_PROGRESS < 0.0f ? 0.0f : ( ANIMATION_PROGRESS > 1.0f ? 1.0f : ANIMATION_PROGRESS );

    if ( ANIMATION_MODE == AnimationSmooth ) {
        return progress * progress * ( 3.0f - 2.0f * progress );
    }

    return progress;
}

static void animation_update( PocketOSAppContext& c ) {
    c.gui_page( "ANIMATION", ANIMATION_OPTIONS[ANIMATION_MODE] );
    c.gui_panel( 18, 78, c.width() - 36, 144, 24, true );

    const int left = 32;
    const int right = c.width() - 32 - 64;
    const int image_x = left + static_cast<int>( ( right - left ) * animation_visual_progress() );

    c.line( left, 184, right + 64, 184, c.theme_color( STD0 ) );
    c.draw_image( pocket_os_crown_image(), image_x, 108 );

    pocketos::PocketGUIChoice choice(
        { 18, 246, c.width() - 36, 56 }, ANIMATION_OPTIONS, 3, ANIMATION_MODE, animation_select );
    pocketos::PocketGUIButton start( { 62, 330, c.width() - 124, 64 }, "PLAY", animation_start );

    choice.render( c );
    start.render( c );
}

static bool animation_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    pocketos::PocketGUIChoice choice(
        { 18, 246, c.width() - 36, 56 }, ANIMATION_OPTIONS, 3, ANIMATION_MODE, animation_select );
    pocketos::PocketGUIButton start( { 62, 330, c.width() - 124, 64 }, "PLAY", animation_start );

    return start.event( c, event ) || choice.event( c, event );
}

} // namespace


PocketOSApp pocket_os_animation_app() {
    return pocketos_app::make_descriptor( "ANIMATION", "Animation modes", pocket_os_app_icon( "ANIMATION" ),
        animation_init, animation_update, nullptr, animation_event, nullptr, 0, ANIMATION_SETTINGS, 1,
        ANIMATION_ACCENT, false );
}
#endif
