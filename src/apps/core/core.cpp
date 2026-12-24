//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core
//

// Includes
#include "apps/app_support.h"
#include "apps/core/runtime.h"

// ----------------------------------------------------------------------------
// CORE
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_CORE
namespace {
using namespace pocketos_app;

constexpr uint16_t CORE_ACCENT = 0x36D1;

static void core_restart( PocketOSAppContext& c ) {
    c.restart();
}

static float core_animations_value( PocketOSAppContext& c ) {
    return c.animations_enabled() ? 1.0f : 0.0f;
}

static void core_animations_set( PocketOSAppContext& c, float value ) {
    c.set_animations_enabled( value >= 0.5f );
}

static float core_fps_value( PocketOSAppContext& c ) {
    return static_cast<float>( c.target_fps() );
}

static void core_fps_set( PocketOSAppContext& c, float value ) {
    c.set_target_fps( static_cast<int>( value ) );
}

static PocketOSQuickAction CORE_Q[] = {
    { "RESTART", "RESTART KERNEL", pocket_os_icon( PocketOSIcon::Restart ), core_restart },
    { "ANIM", "ANIMATIONS", pocket_os_icon( PocketOSIcon::Animation ), nullptr,
        PocketOSQuickActionKind::Toggle, core_animations_value, core_animations_set, 0.0f, 1.0f, 1.0f, "" },
    { "FPS", "TARGET FPS", pocket_os_icon( PocketOSIcon::Performance ), nullptr,
        PocketOSQuickActionKind::Slider, core_fps_value, core_fps_set, 10.0f, 60.0f, 5.0f, " FPS" } };

static void core_update( PocketOSAppContext& c ) {
    if ( pocketos::display_profile( c.width(), c.height() ) == pocketos::DisplayProfile::XS ) {
        const auto tokens = pocketos::display_tokens( c.width(), c.height() );
        c.clear( c.theme_color( BG0 ) );

        [[maybe_unused]] char line[64];
        auto row = [&]( const char* value, int i ) {
            c.center_text( value, tokens.titlebar + tokens.gap + i * ( tokens.normal_font + tokens.gap ),
                PocketOSTextSize::Normal, c.theme_color( STD1 ) );
        };

        snprintf( line, sizeof( line ), "Drivers %d  Services %d", c.service_int( "SYSINFO", "driver_count" ),
            c.service_int( "SYSINFO", "service_count" ) );
        row( line, 0 );
        snprintf( line, sizeof( line ), "Apps %d  Target %d FPS", c.service_int( "SYSINFO", "app_count" ),
            c.target_fps() );
        row( line, 1 );
        snprintf( line, sizeof( line ), "Workload %.1f%%", c.service_float( "SYSINFO", "workload_pct" ) );
        row( line, 2 );
        return;
    }

    c.gui_page( "CORE", "KERNEL" );

    const int drivers = c.service_int( "SYSINFO", "driver_count" );
    const int services = c.service_int( "SYSINFO", "service_count" );
    const int apps = c.service_int( "SYSINFO", "app_count" );
    const float workload = c.service_float( "SYSINFO", "workload_pct" );
    const int state_bytes = c.service_int( "SYSINFO", "state_bytes" );
    const int state_capacity = c.service_int( "SYSINFO", "state_capacity", 1 );
    const int framebuffer = c.service_int( "SYSINFO", "framebuffer_bytes" );

    char driver_text[8], service_text[8], app_text[8];
    char workload_text[16], target_text[12], state_text[24], framebuffer_text[20];

    snprintf( driver_text, sizeof( driver_text ), "%d", drivers );
    snprintf( service_text, sizeof( service_text ), "%d", services );
    snprintf( app_text, sizeof( app_text ), "%d", apps );
    snprintf( workload_text, sizeof( workload_text ), "%.1f%%", workload );
    snprintf( target_text, sizeof( target_text ), "%d", c.target_fps() );
    snprintf( state_text, sizeof( state_text ), "%d / %dK", state_bytes / 1024, state_capacity / 1024 );
    snprintf( framebuffer_text, sizeof( framebuffer_text ), "%dK", framebuffer / 1024 );

    c.gui_metric( 18, 78, 104, 88, "DRIVERS", driver_text, 1 );
    c.gui_metric( 132, 78, 104, 88, "SERVICES", service_text, 1 );
    c.gui_metric( 246, 78, 104, 88, "APPS", app_text, 1 );
    c.gui_metric( 18, 180, 160, 92, "WORKLOAD", workload_text, 2 );
    c.gui_metric( 190, 180, 160, 92, "TARGET FPS", target_text, 0 );
    c.gui_progress( 34, 292, c.width() - 68, workload / 100.0f, CORE_ACCENT, true );
    c.gui_list_row( 18, 330, c.width() - 36, "STATE", state_text, false );
    c.gui_list_row( 18, 386, c.width() - 36, "FRAMEBUFFER", framebuffer_text, false );
}

} // namespace


PocketOSApp pocket_os_core_app() {
    return pocketos_app::make_descriptor( "CORE", "Kernel monitor and controls", pocket_os_app_icon( "CORE" ),
        nullptr, core_update, nullptr, nullptr, CORE_Q, 3, nullptr, 0, CORE_ACCENT, true );
}
#endif
