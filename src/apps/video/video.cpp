//
//  #   # ##### ####  #####  ###
//  #   #   #   #   # #     #   #
//  #   #   #   #   # ####  #   #
//   # #    #   #   # #     #   #
//    #   ##### ####  #####  ###
//
//  PocketOS - video
//

// Includes
#include "apps/app_state.h"
#include "apps/video/history.h"
#include "apps/video/runtime.h"

// ----------------------------------------------------------------------------
// VIDEO
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_VIDEO
namespace {
using namespace pocketos_app;

constexpr uint16_t VIDEO_ACCENT = 0x07E0;
constexpr float VIDEO_GRAPH_MAX_MS = 40.0f;

static float video_theme_value( PocketOSAppContext& c ) {
    return c.service_bool( "THEME", "dark" ) ? 1.0f : 0.0f;
}

static void video_theme_set( PocketOSAppContext& c, float value ) {
    const bool dark = value >= 0.5f;

    if ( dark != c.service_bool( "THEME", "dark" ) ) {
        c.service_set_bool( "THEME", "toggle", true );
    }

    c.invalidate();
}

static float video_brightness_value( PocketOSAppContext& c ) {
    return static_cast<float>( c.service_int( "VIDEO", "brightness", 80 ) );
}

static void video_brightness_set( PocketOSAppContext& c, float value ) {
    c.service_set_int( "VIDEO", "brightness", static_cast<int>( value ) );
    c.invalidate();
}

static PocketOSQuickAction VIDEO_Q[] = {
    { "THEME", "LIGHT / DARK", pocket_os_icon( PocketOSIcon::Theme ), nullptr,
        PocketOSQuickActionKind::Toggle, video_theme_value, video_theme_set, 0.0f, 1.0f, 1.0f, "" },
    { "BRIGHT", "BRIGHTNESS", pocket_os_icon( PocketOSIcon::Video ), nullptr, PocketOSQuickActionKind::Slider,
        video_brightness_value, video_brightness_set, 5.0f, 100.0f, 5.0f, "%" } };

static void video_init( PocketOSAppContext& c ) {
    ScopedAppState<VideoHistory> history( c );
    history.value = {};
}

static void video_update( PocketOSAppContext& c ) {
    if ( pocketos::display_profile( c.width(), c.height() ) == pocketos::DisplayProfile::XS ) {
        const auto tokens = pocketos::display_tokens( c.width(), c.height() );
        c.clear( c.theme_color( BG0 ) );

        [[maybe_unused]] char line[64];
        auto row = [&]( const char* value, int i ) {
            c.center_text( value, tokens.titlebar + tokens.gap + i * ( tokens.normal_font + tokens.gap ),
                PocketOSTextSize::Normal, c.theme_color( STD1 ) );
        };

        snprintf( line, sizeof( line ), "%.1f FPS", c.service_float( "VIDEO", "fps" ) );
        row( line, 0 );
        snprintf( line, sizeof( line ), "Frame %.1f ms", c.service_float( "VIDEO", "frame_ms" ) );
        row( line, 1 );
        snprintf( line, sizeof( line ), "%d x %d", c.width(), c.height() );
        row( line, 2 );
        return;
    }

    const float fps = c.service_float( "VIDEO", "fps" );
    const float frame_ms = c.service_float( "VIDEO", "frame_ms" );
    ScopedAppState<VideoHistory> history( c );

    history.value.sample( c.millis(), frame_ms );

    float graph[VideoHistory::size];

    for ( int i = 0; i < VideoHistory::size; ++i ) {
        const float sample = history.value.at( i );
        graph[i] = fmaxf( 0.0f, fminf( 1.0f, sample / VIDEO_GRAPH_MAX_MS ) );
    }

    const int graph_x = 18, graph_y = 194, graph_w = c.width() - 36, graph_h = c.height() - 214;

    // All dynamic labels are above the opaque graph; other layouts use
    // the original full-render ordering. PocketGUI owns the delta logic.
    const bool retainable = c.text_height( PocketOSTextSize::Small ) <= 30 &&
        c.text_height( PocketOSTextSize::Big ) <= graph_y - 66;
    const bool retained = retainable &&
        c.gui_retain_line_graph(
            graph_x, graph_y, graph_w, graph_h, graph, VideoHistory::size, VIDEO_ACCENT );

    if ( retained )
        c.gui_page_header( "VIDEO", "DRIVER" );
    else
        c.gui_page( "VIDEO", "DRIVER" );

    char fps_text[16];
    char frame_text[16];

    snprintf( fps_text, sizeof( fps_text ), "%.1f", fps );
    snprintf( frame_text, sizeof( frame_text ), "%.1f ms", frame_ms );

    c.center_text( fps_text, 66, PocketOSTextSize::Big, VIDEO_ACCENT );
    c.center_text( "FPS", 132, PocketOSTextSize::Small, c.theme_color( STD0 ) );
    c.gui_metric( c.width() - 132, 76, 114, 74, "FRAME", frame_text, 1 );

    constexpr const char* HISTORY_LABEL = "HISTORY";
    constexpr const char* MAX_LABEL = "40MS";
    pocketos::PocketGUIContainer captions(
        { 18, 164, c.width() - 36, c.text_height( PocketOSTextSize::Small ) } );
    pocketos::PocketGUILabel history_label( { 0, 0, c.text_width( HISTORY_LABEL, PocketOSTextSize::Small ),
                                                c.text_height( PocketOSTextSize::Small ) },
        HISTORY_LABEL, PocketOSTextSize::Small, c.theme_color( STD0 ) );
    pocketos::PocketGUILabel max_label( { 0, 0, c.text_width( MAX_LABEL, PocketOSTextSize::Small ),
                                            c.text_height( PocketOSTextSize::Small ) },
        MAX_LABEL, PocketOSTextSize::Small, c.theme_color( STD0 ), pocketos::PocketGUITextAlign::Right );

    captions.add_child( history_label, 0, 0, pocketos::PocketGUIAlign::NorthWest );
    captions.add_child( max_label, 0, 0, pocketos::PocketGUIAlign::NorthEast );
    captions.render( c );

    if ( !retained ) {
        c.gui_line_graph( graph_x, graph_y, graph_w, graph_h, graph, VideoHistory::size, VIDEO_ACCENT );
        if ( retainable )
            c.gui_remember_line_graph(
                graph_x, graph_y, graph_w, graph_h, graph, VideoHistory::size, VIDEO_ACCENT );
    }
}

} // namespace


PocketOSApp pocket_os_video_app() {
    return pocketos_app::make_descriptor( "VIDEO", "Video driver telemetry", pocket_os_app_icon( "VIDEO" ),
        video_init, video_update, nullptr, nullptr, VIDEO_Q, 2, nullptr, 0, VIDEO_ACCENT, true );
}
#endif
