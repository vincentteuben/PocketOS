//
//   ###  #   # ####  #####  ###
//  #   # #   # #   #   #   #   #
//  ##### #   # #   #   #   #   #
//  #   # #   # #   #   #   #   #
//  #   #  ###  ####  #####  ###
//
//  PocketOS - audio
//

// Includes
#include "apps/app_support.h"
#include "apps/audio/runtime.h"

// ----------------------------------------------------------------------------
// AUDIO
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_AUDIO
namespace {
using namespace pocketos_app;

constexpr uint16_t AUDIO_ACCENT = 0x55BF;

static float audio_mute_value( PocketOSAppContext& c ) {
    return c.service_bool( "AUDIO", "muted" ) ? 1.0f : 0.0f;
}

static void audio_mute_set( PocketOSAppContext& c, float value ) {
    c.service_set_bool( "AUDIO", "muted", value >= 0.5f );
}

static float audio_volume_value( PocketOSAppContext& c ) {
    return static_cast<float>( c.service_int( "AUDIO", "volume", 70 ) );
}

static void audio_volume_set( PocketOSAppContext& c, float value ) {
    c.service_set_int( "AUDIO", "volume", static_cast<int>( value ) );
}

static void audio_test( PocketOSAppContext& c ) {
    c.beep( 880, 120 );
}

static PocketOSQuickAction AUDIO_Q[] = {
    { "MUTE", "MUTE AUDIO", pocket_os_icon( PocketOSIcon::Audio ), nullptr, PocketOSQuickActionKind::Toggle,
        audio_mute_value, audio_mute_set, 0.0f, 1.0f, 1.0f, "" },
    { "VOLUME", "VOLUME", pocket_os_icon( PocketOSIcon::Audio ), nullptr, PocketOSQuickActionKind::Slider,
        audio_volume_value, audio_volume_set, 0.0f, 100.0f, 5.0f, "%" },
    { "TEST", "TEST TONE", pocket_os_icon( PocketOSIcon::Audio ), audio_test } };

static void audio_update( PocketOSAppContext& c ) {
    c.gui_page( "AUDIO", "DRIVER / SERVICE" );

    const int volume = c.service_int( "AUDIO", "volume", 70 );
    const float microphone = clamp_unit( c.service_float( "AUDIO", "mic_level" ) );
    const bool muted = c.service_bool( "AUDIO", "muted" );
    char volume_text[12], mic_text[12];

    snprintf( volume_text, sizeof( volume_text ), "%d%%", volume );
    snprintf( mic_text, sizeof( mic_text ), "%d%%", static_cast<int>( microphone * 100.0f ) );

    c.gui_metric( 18, 82, 160, 110, "VOLUME", volume_text, muted ? 0 : 2 );
    c.gui_metric( 190, 82, 160, 110, "MIC", mic_text, 1 );
    c.gui_panel( 18, 214, c.width() - 36, 140, 26, false );
    c.gui_gauge( c.width() / 2, 284, 52, microphone, AUDIO_ACCENT );

    const int indicator_width = ( c.width() - 84 ) / 10;

    for ( int i = 0; i < 10; ++i ) {
        const uint16_t color =
            i < 5 ? c.rgb565( 40, 190, 90 ) : ( i < 8 ? c.rgb565( 235, 185, 30 ) : c.rgb565( 225, 55, 50 ) );
        c.fill_rect( 42 + i * indicator_width, 366, indicator_width - 3, 18, 5,
            i * 10 < volume ? color : c.theme_color( BG1 ) );
    }

    c.gui_progress( 42, 397, c.width() - 84, volume / 100.0f, AUDIO_ACCENT, true );
    c.gui_status_chip( 18, 425, muted ? "MUTED" : "ACTIVE", !muted );
}

static bool audio_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( ( event.type != PocketOSEventType::Tap && event.type != PocketOSEventType::Drag ) || event.y < 360 )
        return false;

    const int value =
        static_cast<int>( clamp_unit( ( event.x - 42 ) / static_cast<float>( c.width() - 84 ) ) * 100.0f );
    c.service_set_int( "AUDIO", "volume", value );
    c.invalidate();
    return true;
}

} // namespace


PocketOSApp pocket_os_audio_app() {
    return pocketos_app::make_descriptor( "AUDIO", "Audio input and output", pocket_os_app_icon( "AUDIO" ),
        nullptr, audio_update, nullptr, audio_event, AUDIO_Q, 3, nullptr, 0, AUDIO_ACCENT, true );
}
#endif
