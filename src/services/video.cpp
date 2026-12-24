//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - video
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {

static void publish_video_state( ServiceContext& c, bool force = false ) {
    c.push( "ready", PocketOSValue::boolean( c.driver_bool( "VIDEO", "ready" ) ) );
    c.push( "width", PocketOSValue::integer( c.driver_int( "VIDEO", "width" ) ) );
    c.push( "height", PocketOSValue::integer( c.driver_int( "VIDEO", "height" ) ) );
    c.push( "format", PocketOSValue::integer( c.driver_int( "VIDEO", "format", -1 ) ) );

    auto* s = S( c.os() );

    if ( force || s->video_service_epoch_ms != s->fps_epoch_ms ) {
        s->video_service_epoch_ms = s->fps_epoch_ms;
        c.push( "fps", PocketOSValue::real( c.driver_float( "VIDEO", "fps" ) ) );
        c.push( "present_fps", PocketOSValue::real( c.driver_float( "VIDEO", "present_fps", -1.0f ) ) );
        c.push( "render_fps", PocketOSValue::real( c.driver_float( "VIDEO", "render_fps", -1.0f ) ) );
        c.push( "render_attempts", PocketOSValue::integer( c.driver_int( "VIDEO", "render_attempts", -1 ) ) );
        c.push( "present_frames", PocketOSValue::integer( c.driver_int( "VIDEO", "present_frames", -1 ) ) );
        c.push(
            "skipped_no_damage", PocketOSValue::integer( c.driver_int( "VIDEO", "skipped_no_damage", -1 ) ) );
        c.push( "skipped_same_pixels",
            PocketOSValue::integer( c.driver_int( "VIDEO", "skipped_same_pixels", -1 ) ) );
        c.push( "present_failed", PocketOSValue::integer( c.driver_int( "VIDEO", "present_failed", -1 ) ) );
    }

    c.push( "frame_ms", PocketOSValue::real( c.driver_float( "VIDEO", "frame_ms" ) ) );
    c.push( "render_frame_ms", PocketOSValue::real( c.driver_float( "VIDEO", "render_frame_ms", -1.0f ) ) );
}

static void publish_render_profile( ServiceContext& c, bool force = false ) {
    auto* s = S( c.os() );
    auto& profiler = s->render_profiler;
    const uint32_t now = c.os()->clock_millis();
    const int mode = clamp_int( s->service_registry.get_int( "/VIDEO/profile_mode", 0 ), 0, 2 );

    // Keep diagnostic registry overhead bounded. A selector change updates
    // immediately on the next service tick; live data refreshes at 2 Hz.
    const auto& snapshot = profiler.selected( mode );

    if ( !force && mode == profiler.published_mode &&
        ( snapshot.revision == profiler.published_revision || now - profiler.published_ms < 500u ) )
        return;

    profiler.published_mode = mode;
    profiler.published_ms = now;
    profiler.published_revision = snapshot.revision;
    c.push( "profile_app", PocketOSValue::string( snapshot.app ? snapshot.app : "-" ) );
    c.push( "profile_orientation", PocketOSValue::integer( snapshot.orientation ) );
    c.push( "profile_samples", PocketOSValue::integer( profile_us( snapshot.samples ) ) );
    c.push( "profile_rotate_path", PocketOSValue::integer( snapshot.rotate_path ) );

    for ( unsigned i = 0; i < profile_stage_count; ++i ) {
        char key[40];
        const auto& stat = snapshot.stages[i];

        snprintf( key, sizeof( key ), "profile_%s_us", profile_names[i] );
        c.push( key, PocketOSValue::integer( stat.last ) );
        snprintf( key, sizeof( key ), "profile_%s_avg_us", profile_names[i] );
        c.push( key, PocketOSValue::integer( stat.average( snapshot.samples ) ) );
        snprintf( key, sizeof( key ), "profile_%s_peak_us", profile_names[i] );
        c.push( key, PocketOSValue::integer( stat.maximum() ) );
    }

    int32_t p95 = -1, p99 = -1;
    snapshot.history.percentile( p95, p99 );
    c.push( "profile_p95_us", PocketOSValue::integer( p95 ) );
    c.push( "profile_p99_us", PocketOSValue::integer( p99 ) );
#if POCKET_OS_SERVICE_VIDEO
    const auto& cadence = snapshot.cadence;
#else
    const PresentCadence cadence{};
#endif
    c.push( "profile_interval_p95_us", PocketOSValue::integer( cadence.percentile( 95 ) ) );
    c.push( "profile_interval_p99_us", PocketOSValue::integer( cadence.percentile( 99 ) ) );
    c.push( "profile_interval_max_us",
        PocketOSValue::integer( cadence.count ? profile_us( cadence.maximum ) : -1 ) );
    c.push( "profile_interval_jitter_us", PocketOSValue::integer( cadence.jitter() ) );
    c.push( "profile_interval_count", PocketOSValue::integer( profile_us( cadence.count ) ) );
    c.push( "profile_interval_over50", PocketOSValue::integer( profile_us( cadence.over50 ) ) );
    c.push( "profile_interval_elapsed_ms",
        PocketOSValue::integer( cadence.count ? profile_us( uint32_t( cadence.elapsed / 1000 ) ) : -1 ) );
    c.push( "profile_history_samples", PocketOSValue::integer( snapshot.history.count ) );

    const auto& counts = snapshot.history.frames;
    c.push( "profile_render_fps", PocketOSValue::real( snapshot.history.render_fps() ) );
    c.push( "profile_present_fps", PocketOSValue::real( snapshot.history.present_fps() ) );
    c.push( "profile_render_attempts",
        PocketOSValue::integer( snapshot.history.count ? static_cast<int32_t>( counts.attempts() ) : -1 ) );
    c.push( "profile_present_frames",
        PocketOSValue::integer(
            snapshot.history.count ? static_cast<int32_t>( counts.get( PresentOutcome::Presented ) ) : -1 ) );
    c.push( "profile_skipped_no_damage",
        PocketOSValue::integer(
            snapshot.history.count ? static_cast<int32_t>( counts.get( PresentOutcome::NoDamage ) ) : -1 ) );
    c.push( "profile_skipped_same_pixels",
        PocketOSValue::integer( snapshot.history.count
                ? static_cast<int32_t>( counts.get( PresentOutcome::SamePixels ) )
                : -1 ) );
    c.push( "profile_present_failed",
        PocketOSValue::integer(
            snapshot.history.count ? static_cast<int32_t>( counts.get( PresentOutcome::Failed ) ) : -1 ) );
    c.push( "profile_changed_permille", PocketOSValue::integer( snapshot.changed_permille ) );
    c.push( "profile_rotated_permille", PocketOSValue::integer( snapshot.rotated_permille ) );
    c.push( "profile_skipped", PocketOSValue::integer( snapshot.skipped ? 1 : 0 ) );

    // Marker follows the snapshot; source selection is writable separately.
    c.push( "profile_snapshot_mode", PocketOSValue::integer( mode ) );
}

bool service_video_init( ServiceContext& c ) {
    publish_video_state( c, true );
    c.push( "profile_mode", PocketOSValue::integer( 0 ) );
    publish_render_profile( c, true );
    c.push( "brightness", PocketOSValue::integer( c.driver_int( "VIDEO", "brightness", 80 ) ) );
    c.push( "orientation", PocketOSValue::integer( c.driver_int( "VIDEO", "orientation", 0 ) ) );
    return c.driver_bool( "VIDEO", "ready" );
}

void service_video_update( ServiceContext& c ) {
    publish_video_state( c );
    publish_render_profile( c );

    auto* s = S( c.os() );
    const int brightness = clamp_int(
        s->service_registry.get_int( "/VIDEO/brightness", c.driver_int( "VIDEO", "brightness", 80 ) ), 5,
        100 );

    c.driver_push( "VIDEO", "brightness", PocketOSValue::integer( brightness ) );
    c.push( "brightness", PocketOSValue::integer( brightness ) );

    const int requested_orientation =
        s->service_registry.get_int( "/VIDEO/orientation", c.driver_int( "VIDEO", "orientation", 0 ) );
    const int orientation =
        requested_orientation == 90 || requested_orientation == 180 || requested_orientation == 270
        ? requested_orientation
        : 0;

    c.driver_push( "VIDEO", "orientation", PocketOSValue::integer( orientation ) );
    c.push( "orientation", PocketOSValue::integer( orientation ) );
}

} // namespace pocketos
