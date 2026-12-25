//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - pocket os
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/registry_schema.h"
#include "pocketos/contracts/File.h"
#include "runtime/contract_file_scope.h"

PocketOS::PocketOS( PocketOSPlatform p ) : platform_( p ) {
    state_ = new ( state_storage_ ) State();
}

PocketOS::PocketOS( PocketOSPlatform p, pocketos_peripheral::Provider peripherals ) : PocketOS( p ) {
    state_->peripherals = peripherals;
}

PocketOS::~PocketOS() {
    if ( state_ ) {
        // Retire any idle foreground guest before native providers are released.
        state_->shutting_down = true;
        state_->app_switching = true;

        if ( auto* scope = state_->contract_file_scope ) {
            if ( !scope->active && scope->abandon_owner ) scope->abandon_owner( scope->owner );
        }
    }

    if ( platform_.audio_capture_pcm_s16 )
        platform_.audio_capture_pcm_s16( platform_.user, nullptr, nullptr );

    if ( platform_.audio_stream_pcm_s16 ) platform_.audio_stream_pcm_s16( platform_.user, nullptr, nullptr );

    if ( state_ ) {
        if ( state_->peripherals.release ) state_->peripherals.release( state_->peripherals.user );
        state_->~State();
        state_ = nullptr;
    }
}

uint32_t PocketOS::clock_millis() const {
    return platform_.millis ? platform_.millis( platform_.user ) : 0;
}

uint32_t PocketOS::clock_micros() const {
    return platform_.micros ? platform_.micros( platform_.user ) : clock_millis() * 1000u;
}

void PocketOS::invalidate() {
    if ( state_ ) state_->dirty = true;
}

uint16_t PocketOS::theme_color( int slot ) const {
    if ( !state_ || slot < 0 || slot >= pocketos::ThemeSlotCount ) return 0;
    const auto& t = state_->theme_dark ? state_->dark : state_->light;
    return t.color[slot];
}

uint16_t PocketOS::rgb565( uint8_t r, uint8_t g, uint8_t b ) const {
    return pocketos::rgb565( r, g, b );
}

bool PocketOS::app_service_get( const char* s, const char* k, PocketOSValue& out ) const {
    if ( !state_ || !s || !k ) return false;
    if ( pocketos::str_eq( s, "SYSREG" ) ) return pocketos::registry_projection( *this, k, out );

    char p[64];
    pocketos::make_path( p, sizeof( p ), s, k );
    return state_->service_registry.get( p, out );
}

void PocketOS::app_service_set( const char* s, const char* k, const PocketOSValue& v ) {
    app_service_set_checked( s, k, v );
}

bool PocketOS::app_service_set_checked( const char* s, const char* k, const PocketOSValue& v ) {
    if ( !state_ ) return false;

    const auto* spec = pocketos_registry::find( s, k );

    if ( !spec || !pocketos_registry::valid( *spec, v ) ) {
        if ( state_->registry_invalid_writes < INT32_MAX ) ++state_->registry_invalid_writes;
        return false;
    }

    if ( pocketos::str_eq( s, "SYSREG" ) ) {
        state_->registry_view_start = v.i;
        return true;
    }

    char path[64];
    pocketos::make_path( path, sizeof( path ), s, k );
    if ( !state_->service_registry.set( path, v, clock_millis() ) ) return false;

    // Core settings are not mailbox commands: update their authoritative
    // state, otherwise the next bridge tick would silently revert the edit.
    if ( pocketos::str_eq( s, "SYSINFO" ) ) {
        if ( pocketos::str_eq( k, "target_fps" ) )
            set_target_fps( v.i );
        else if ( pocketos::str_eq( k, "animations" ) )
            set_animations_enabled( v.b );
    }

    return true;
}

bool PocketOS::app_play_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) {
    if ( !state_ || !state_->hw.audio_ready || state_->audio_muted || !platform_.audio_play_pcm_s16 ||
        !samples || !frames || !rate || ( channels != 1 && channels != 2 ) )
        return false;
    return platform_.audio_play_pcm_s16( platform_.user, samples, frames, rate, channels );
}

bool PocketOS::app_loop_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) {
    if ( !state_ || !state_->hw.audio_ready || state_->audio_muted || !platform_.audio_loop_pcm_s16 ||
        !samples || !frames || !rate || ( channels != 1 && channels != 2 ) )
        return false;
    return platform_.audio_loop_pcm_s16( platform_.user, samples, frames, rate, channels );
}

bool PocketOS::app_queue_pcm_loop( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) {
    if ( !state_ || !state_->hw.audio_ready || state_->audio_muted || !platform_.audio_queue_loop_pcm_s16 ||
        !samples || !frames || !rate || ( channels != 1 && channels != 2 ) )
        return false;
    return platform_.audio_queue_loop_pcm_s16( platform_.user, samples, frames, rate, channels );
}

bool PocketOS::app_stop_pcm_loop() {
    return platform_.audio_loop_pcm_s16 && platform_.audio_loop_pcm_s16( platform_.user, nullptr, 0, 0, 0 );
}

bool PocketOS::app_supports_stream_pcm() const {
    return platform_.audio_stream_pcm_s16 != nullptr;
}

bool PocketOS::app_stream_pcm( void ( *render )( void*, int16_t*, size_t ), void* user ) {
    if ( !platform_.audio_stream_pcm_s16 ) return false;
    if ( render && ( !state_ || !state_->hw.audio_ready || state_->audio_muted ) ) return false;
    return platform_.audio_stream_pcm_s16( platform_.user, render, user );
}

bool PocketOS::app_supports_capture_pcm() const {
    return platform_.audio_capture_pcm_s16 != nullptr;
}

bool PocketOS::app_capture_pcm( void ( *receive )( void*, const int16_t*, size_t, uint32_t ), void* user ) {
    return platform_.audio_capture_pcm_s16 &&
        platform_.audio_capture_pcm_s16( platform_.user, receive, user );
}

void PocketOS::app_beep( int hz, int ms ) {
    if ( !POCKET_OS_SERVICE_AUDIO ) return;
    if ( hz < 0 ) hz = state_->ui_beep_hz;
    app_service_set( "AUDIO", "hz", PocketOSValue::integer( hz ) );
    app_service_set( "AUDIO", "ms", PocketOSValue::integer( ms ) );
    app_service_set( "AUDIO", "command", PocketOSValue::integer( 1 ) );
}

void PocketOS::app_alert(
    const char* source, const char* title, const char* message, uint32_t duration, uint16_t accent ) {
    const pocketos::SilkNotification request{ source, title, message, duration, accent };
    state_->silk.dispatch( *this, { PocketOSEventType::Notification }, &request );
}

bool PocketOS::init() {
    if ( !state_ ) return false;
    if ( platform_.init && !platform_.init( platform_.user, &state_->hw ) ) return false;

    if ( platform_.diagnostic_enable ) {
        state_->log_serial = false;
        platform_.diagnostic_enable( platform_.user, false );
    }

    pocketos::init_console( *this );

    uint32_t now = clock_millis();
    state_->core_registry.set( "/version", PocketOSValue::string( pocket_os_version() ), now );
    state_->core_registry.set( "/root/os_name", PocketOSValue::string( "PocketOS" ), now );
    state_->core_registry.set( "/IDENTITY/address", PocketOSValue::string( POCKETOS_IDENTITY_ADDRESS ), now );
    state_->core_registry.set( "/IDENTITY/owner", PocketOSValue::string( POCKETOS_IDENTITY_OWNER ), now );
    state_->core_registry.set(
        "/architecture", PocketOSValue::string( "core-drivers-services-apps-platform" ), now );
    state_->core_registry.set( "/target/capabilities",
        PocketOSValue::integer( static_cast<int32_t>( pocket_os_target_capabilities() ) ), now );
    state_->service_registry.set( "/SYSINFO/registry_rejected", PocketOSValue::integer( 0 ), now );
    state_->service_registry.set(
        "/SILK/titlebar", PocketOSValue::boolean( POCKETOS_TITLE_BAR_ON != 0 ), now );
    state_->service_registry.set( "/SILK/swipe_down", PocketOSValue::integer( 2 ), now );
    state_->service_registry.set( "/SILK/swipe_up", PocketOSValue::integer( 1 ), now );
    state_->service_registry.set( "/SILK/swipe_left", PocketOSValue::integer( 0 ), now );
    state_->service_registry.set( "/SILK/swipe_right", PocketOSValue::integer( 0 ), now );
    pocketos::register_drivers( *this );
    pocketos::register_services( *this );
    state_->apps = pocket_os_default_apps( state_->app_count );

    for ( size_t i = 0; i < state_->app_count; ++i ) {
        const PocketOSAppCompatibility compatibility =
            pocket_os_app_compatibility( state_->apps[i].manifest );
        if ( compatibility != PocketOSAppCompatibility::Compatible ) {
            pocketos::core_log( *this, pocketos::LogLevel::Error, "BOOT", "app %s incompatible (%d)",
                state_->apps[i].id, static_cast<int>( compatibility ) );
            return false;
        }
    }

    for ( size_t i = 0; i < state_->driver_count; ++i ) {
        pocketos::DriverContext c( this, state_->drivers[i].id );
        bool ok = state_->drivers[i].init ? state_->drivers[i].init( c ) : true;

        state_->driver_init_ok[i] = ok;
        pocketos::core_log( *this, ok ? pocketos::LogLevel::Info : pocketos::LogLevel::Error, "BOOT",
            "driver %s %s", state_->drivers[i].id, ok ? "OK" : "FAIL" );
    }

    for ( size_t i = 0; i < state_->service_count; ++i ) {
        pocketos::ServiceContext c( this, state_->services[i].id );
        bool ok = state_->services[i].init ? state_->services[i].init( c ) : true;

        state_->service_init_ok[i] = ok;
        pocketos::core_log( *this, ok ? pocketos::LogLevel::Info : pocketos::LogLevel::Error, "BOOT",
            "service %s %s", state_->services[i].id, ok ? "OK" : "FAIL" );
    }

    for ( size_t i = 0; i < state_->app_count; ++i ) {
        char p[64];
        pocketos::make_path( p, sizeof( p ), state_->apps[i].id, "description" );
        state_->app_registry.set( p, PocketOSValue::string( state_->apps[i].description ), now );
    }

    if ( platform_.video_brightness )
        platform_.video_brightness( platform_.user, state_->display_brightness );

    if ( platform_.audio_volume ) platform_.audio_volume( platform_.user, state_->audio_volume );
    state_->fps_epoch_ms = now;
    state_->boot_started_ms = now;
    state_->boot_active = state_->graphics.ready() && state_->app_count;
    state_->dirty = true;
    pocketos::publish_core_bridge( *this );

    if ( state_->apps && state_->app_count ) {
        PocketOSAppContext c( this, state_->apps[0].id );
        if ( state_->apps[0].init ) state_->apps[0].init( c );
    }

    pocketos::core_log( *this, pocketos::LogLevel::Info, "CORE", "PocketOS ready" );
#if POCKET_OS_DRIVER_VIDEO
    return state_->graphics.ready();
#else
    return true;
#endif
}

void PocketOS::loop() {
    if ( !state_ ) return;
    if ( state_->core_mode == PocketOSCoreMode::OneTick && state_->one_tick_complete ) return;

    // A synchronous provider must not recursively schedule Core or draw in
    // the middle of a guest invocation or native app transition.
    if ( state_->loop_running || state_->app_switching ||
        ( state_->contract_file_scope && state_->contract_file_scope->active ) )
        return;

    state_->loop_running = true;

    using Stage = pocketos::ProfileStage;
    auto& profiler = state_->render_profiler;
    const bool profiling = platform_.micros != nullptr && POCKET_OS_SERVICE_VIDEO;
    const auto tick = [&]() { return platform_.micros ? platform_.micros( platform_.user ) : 0u; };
#if defined( POCKETOS_VIDEO_PROFILE_DRAW ) && POCKETOS_VIDEO_PROFILE_DRAW
    const bool phase_timing = true;
#else
    const bool phase_timing = profiling;
#endif
    const auto phase_tick = [&]() { return phase_timing ? tick() : 0u; };
    const uint32_t loop_start = tick();

    if ( profiling ) profiler.begin( loop_start );

    const uint32_t now = clock_millis();
#ifdef POCKETOS_DEADLINE_PACING
    const bool deadline_pacing = platform_.micros && state_->core_mode == PocketOSCoreMode::SleepyCore;
    const unsigned pacing_rate =
        deadline_pacing ? unsigned( pocketos::clamp_int( state_->target_fps, 10, 60 ) ) : 0;
    if ( deadline_pacing )
        state_->frame_pacing.configure( loop_start, pacing_rate );
    else
        state_->frame_pacing.reset();
    uint32_t refresh_deadline = 0;
    const bool refresh_pacing = platform_.video_frame_pacing &&
        platform_.video_frame_pacing( platform_.user, loop_start, pacing_rate, false, &refresh_deadline );
#endif
    if ( platform_.update ) platform_.update( platform_.user, &state_->hw );

    const uint32_t platform_end = phase_tick();
    if ( profiling ) profiler.accumulate( Stage::Platform, platform_end - loop_start );
    pocketos::update_console( *this );

    const uint32_t console_end = phase_tick();
    if ( profiling ) profiler.accumulate( Stage::Console, console_end - platform_end );

    for ( size_t i = 0; i < state_->driver_count; ++i ) {
        auto& d = state_->drivers[i];
        if ( now - d.last_ms >= d.period_ms ) {
            d.last_ms = now;
            pocketos::DriverContext c( this, d.id );
            if ( d.update ) d.update( c );
        }
    }

    const uint32_t driver_end = phase_tick();
    if ( profiling ) profiler.accumulate( Stage::Driver, driver_end - console_end );

    for ( size_t i = 0; i < state_->service_count; ++i ) {
        auto& s = state_->services[i];
        if ( now - s.last_ms >= s.period_ms ) {
            s.last_ms = now;
            pocketos::ServiceContext c( this, s.id );
            if ( s.update ) s.update( c );
        }
    }

    const uint32_t service_end = phase_tick();
    if ( profiling ) profiler.accumulate( Stage::Service, service_end - driver_end );
    pocketos::update_animations( *this );

    const char* rendered_app = nullptr;
    int rendered_orientation = -1;
    uint32_t app_us = 0, silk_us = 0, pre_draw_us = 0;

    if ( state_->graphics.ready() && state_->apps && state_->app_count ) {
        pocketos::update_boot( *this );
        state_->silk.update( *this );

        const uint32_t interval = 1000u / (uint32_t)pocketos::clamp_int( state_->target_fps, 10, 60 );
        bool frame_due = now - state_->last_frame_ms >= interval;
#ifdef POCKETOS_DEADLINE_PACING
        if ( deadline_pacing )
            frame_due = refresh_pacing ? int32_t( loop_start - refresh_deadline ) >= 0
                                       : state_->frame_pacing.due( loop_start );
        // In refresh lock, coalesce invalidations until the next render slot.
        const bool dirty_now = state_->dirty && !refresh_pacing;
#else
        const bool dirty_now = state_->dirty;
#endif
        if ( state_->core_mode == PocketOSCoreMode::NoBrakes || dirty_now || frame_due ) {
#ifdef POCKETOS_DEADLINE_PACING
            if ( deadline_pacing ) state_->frame_pacing.consume( loop_start );
            if ( refresh_pacing )
                platform_.video_frame_pacing(
                    platform_.user, loop_start, pacing_rate, true, &refresh_deadline );
#endif
            rendered_app = state_->boot_active ? "BOOT" : state_->apps[state_->current_app].id;
            rendered_orientation = state_->display_orientation;

            const uint32_t draw_start = tick();
            state_->graphics.begin_frame();

            const uint32_t frame_begin = phase_tick();
            pre_draw_us = frame_begin - service_end;
            if ( profiling ) profiler.app_notes = {};

            if ( state_->boot_active ) {
                pocketos::render_boot( *this );
                app_us = phase_tick() - frame_begin;
            } else {
                // Time outgoing compositor work as SILK, not as the next
                // app's update. The two measured phases never overlap.
                const bool outgoing = state_->silk.render_before_app( *this );

                // No app update occurred: publish a live compositor sample,
                // but never overwrite the owner's last actual app capture.
                if ( outgoing ) rendered_app = "SILK";

                const uint32_t app_start = phase_tick();
                silk_us = app_start - frame_begin;

                if ( !outgoing ) {
                    if ( profiling ) profiler.begin_app();

                    PocketOSAppContext c( this, state_->apps[state_->current_app].id );

                    if ( state_->apps[state_->current_app].update )
                        state_->apps[state_->current_app].update( c );
                }

                const uint32_t silk_start = phase_tick();
                app_us = silk_start - app_start;
                profiler.recording_app = false;
                if ( !outgoing ) state_->silk.render( *this );
                silk_us += phase_tick() - silk_start;
            }

            profiler.recording_app = false;

            const uint32_t draw_end = tick();
            state_->draw_us = draw_end - draw_start;
            profiler.present = {};
            profiler.outcome = pocketos::PresentOutcome::Failed;
#if POCKET_OS_DRIVER_VIDEO
            const bool presented = pocketos::driver_video_present( *this );
#else
            const bool presented = false;
#endif
            const uint32_t present_end = phase_tick();
            profiler.present_end_us = present_end;

            if ( profiling ) {
                profiler.accumulate( Stage::PreDraw, pre_draw_us );
                profiler.accumulate( Stage::App, app_us );
                profiler.accumulate( Stage::Silk, silk_us );
                profiler.accumulate( Stage::Present, present_end - draw_end );
            }
#if POCKET_OS_DRIVER_VIDEO
            pocketos::driver_video_frame_complete( *this, clock_millis(), presented );
#else
            (void)presented;
#endif
            state_->last_frame_ms = now;
            state_->dirty = false;
            if ( state_->core_mode == PocketOSCoreMode::OneTick ) state_->one_tick_complete = true;
        }
    } else {
        state_->boot_active = false;
    }

    const uint32_t loop_end = tick();
    state_->loop_us = loop_end - loop_start;
    if ( profiling && !rendered_app ) profiler.accumulate( Stage::PreDraw, loop_end - service_end );

    uint32_t bridge_us = 0;
    const bool bridge_due = now - state_->last_bridge_ms >= 50;
    const uint32_t bridge_start = phase_tick();

    if ( bridge_due ) {
        state_->last_bridge_ms = now;
        pocketos::publish_core_bridge( *this );
    }

    const uint32_t bridge_end = phase_tick();
    if ( bridge_due ) bridge_us = bridge_end - bridge_start;
    if ( profiling ) profiler.accumulate( Stage::Bridge, bridge_us );

    if ( profiling && rendered_app ) {
        const unsigned slot = pocketos::str_eq( rendered_app, "LAUNCHER" )
            ? pocketos::RenderProfiler::Launcher
            : ( pocketos::str_eq( rendered_app, "SYSTEM" ) || pocketos::str_eq( rendered_app, "BOOT" ) ||
                  pocketos::str_eq( rendered_app, "SILK" ) )
            ? pocketos::RenderProfiler::SystemOrBoot
            : pocketos::RenderProfiler::LastApp;
        profiler.complete( slot, rendered_app, rendered_orientation, now, bridge_end );
    }
#if defined( POCKETOS_VIDEO_PROFILE_DRAW ) && POCKETOS_VIDEO_PROFILE_DRAW
    if ( rendered_app && now - state_->last_profile_ms >= 1000 &&
        ( !platform_.diagnostic_enable || state_->log_serial ) ) {
        state_->last_profile_ms = now;

        const uint32_t log_started = tick();
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "active_app %s", rendered_app );
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "platform_us %lu",
            (unsigned long)( platform_end - loop_start ) );

        // The serial mailbox stores 39 characters including its 13-char
        // prefix. Preserve traditional paired fields only when they fit.
        const auto log_pair = [&]( const char* a, uint32_t av, const char* b, uint32_t bv ) {
            char line[48];
            const int n =
                snprintf( line, sizeof( line ), "%s %lu %s %lu", a, (unsigned long)av, b, (unsigned long)bv );

            if ( n >= 0 && n <= 26 )
                pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "%s", line );
            else {
                pocketos::core_log(
                    *this, pocketos::LogLevel::Debug, "PERF", "%s %lu", a, (unsigned long)av );
                pocketos::core_log(
                    *this, pocketos::LogLevel::Debug, "PERF", "%s %lu", b, (unsigned long)bv );
            }
        };
        log_pair( "console_us", console_end - platform_end, "drv_us", driver_end - console_end );
        log_pair( "svc_us", service_end - driver_end, "pre_draw_us", pre_draw_us );
        log_pair( "app_us", app_us, "silk_us", silk_us );
        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "bridge_us %lu", (unsigned long)bridge_us );
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "total_us %lu",
            (unsigned long)( bridge_end - loop_start ) );

        const auto& work = profiler.selected( 0 );
        const auto last = [&]( Stage stage ) { return work.stages[pocketos::profile_index( stage )].last; };
        int32_t p95 = -1, p99 = -1;

        work.history.percentile( p95, p99 );
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "p95_us %ld", (long)p95 );
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "p99_us %ld", (long)p99 );
        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "history_n %lu", (unsigned long)work.history.count );
#if POCKET_OS_SERVICE_VIDEO && defined( POCKETOS_DEADLINE_PACING )
        // Keep the cadence snapshot together and out of the 24-entry log
        // mailbox. Native serial_write is bounded/best-effort.
        if ( platform_.video_frame_pacing && platform_.serial_write && state_->log_serial ) {
            const auto& c = work.cadence;
            char line[240];

            snprintf( line, sizeof( line ),
                "CADENCE app=%s n=%lu elapsed_ms=%llu p95_us=%ld p99_us=%ld max_us=%ld jitter_us=%ld over50=%lu",
                rendered_app, (unsigned long)c.count, (unsigned long long)( c.elapsed / 1000 ),
                (long)c.percentile( 95 ), (long)c.percentile( 99 ),
                (long)( c.count ? pocketos::profile_us( c.maximum ) : -1 ), (long)c.jitter(),
                (unsigned long)c.over50 );
            platform_.serial_write( platform_.user, line );
        }
#endif
        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "changed_permille %ld", (long)work.changed_permille );
        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "rotated_permille %ld", (long)work.rotated_permille );
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "skipped %d", int( work.skipped ) );
        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "diff_us %ld", (long)last( Stage::Diff ) );
        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "shadow_us %ld", (long)last( Stage::Shadow ) );
        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "idle_us %ld", (long)last( Stage::Idle ) );

        const int32_t total = last( Stage::Total ), idle = last( Stage::Idle );

        if ( total >= 0 && idle >= 0 && total >= idle )
            pocketos::core_log(
                *this, pocketos::LogLevel::Debug, "PERF", "nonidle_us %ld", (long)( total - idle ) );

        pocketos::core_log(
            *this, pocketos::LogLevel::Debug, "PERF", "residual_us %ld", (long)last( Stage::Other ) );
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "retained_hits %lu",
            (unsigned long)state_->graphics.retained_hits() );
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "graph_deltas %lu",
            (unsigned long)state_->graphics.graph_delta_updates() );
        pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "graph_pixels %lu",
            (unsigned long)state_->graphics.graph_delta_pixels() );
#endif
        if ( platform_.diagnostic_enable && state_->log_serial )
            pocketos::core_log( *this, pocketos::LogLevel::Debug, "PERF", "log_format_us %lu",
                (unsigned long)( tick() - log_started ) );
    }
#endif
    if ( state_->core_mode == PocketOSCoreMode::SleepyCore && platform_.delay_ms ) {
        const uint32_t budget = 1000000u / (uint32_t)pocketos::clamp_int( state_->target_fps, 10, 60 );
        uint32_t remaining = budget > state_->loop_us ? budget - state_->loop_us : 0;
#ifdef POCKETOS_DEADLINE_PACING
        // Include bridge, profiler and logging work; no second relative sleep.
        if ( deadline_pacing ) {
            const uint32_t current = tick();
            uint32_t next = 0;

            if ( platform_.video_frame_pacing &&
                platform_.video_frame_pacing( platform_.user, current, pacing_rate, false, &next ) )
                remaining = int32_t( next - current ) > 0 ? next - current : 0;
            else
                remaining = state_->frame_pacing.remaining( current );
        }
#endif
        if ( remaining >= 1000u ) {
            const uint32_t idle_start = profiling ? tick() : 0u;
            platform_.delay_ms( platform_.user, remaining / 1000u );
            if ( profiling ) profiler.accumulate( Stage::Idle, tick() - idle_start );
        }
    }

    state_->loop_running = false;
}

void PocketOS::note_idle_us( uint32_t elapsed_us ) {
    if ( !state_ || !platform_.micros || !POCKET_OS_SERVICE_VIDEO ) return;
    auto& profiler = state_->render_profiler;
    if ( profiler.started ) profiler.accumulate( pocketos::ProfileStage::Idle, elapsed_us );
}

void PocketOS::set_target_fps( int fps ) {
    state_->target_fps = pocketos::clamp_int( fps, 10, 60 );
    invalidate();
}

PocketOSCoreMode PocketOS::core_mode() const {
    return state_ ? state_->core_mode : PocketOSCoreMode::SleepyCore;
}

void PocketOS::set_core_mode( PocketOSCoreMode mode ) {
    if ( !state_ ) return;
    state_->core_mode = mode;
    state_->one_tick_complete = false;
#ifdef POCKETOS_DEADLINE_PACING
    state_->frame_pacing.reset();
#endif
    invalidate();
}

void PocketOS::set_animations_enabled( bool enabled ) {
    if ( !state_ ) return;
    state_->animations = enabled;

    if ( !enabled ) {
        pocketos::update_animations( *this );
        state_->silk.finish_motion( *this );
    }

    invalidate();
}

int PocketOS::target_fps() const {
    return state_ ? state_->target_fps : 0;
}

bool PocketOS::animations_enabled() const {
    return state_ && state_->animations;
}

static bool app_has_permission( PocketOS::State* s, const char* id, uint16_t bit ) {
    if ( !s || !id ) return false;

    for ( size_t i = 0; i < s->app_count; ++i ) {
        if ( pocketos::str_eq( s->apps[i].id, id ) ) return ( s->apps[i].permissions & bit ) != 0;
    }

    return false;
}

pocketos_peripheral::Result PocketOS::app_peripheral(
    const char* id, const pocketos_peripheral::Request& r ) {
    const bool allowed = app_has_permission( state_, id, PocketOSPermissionPeripherals ) &&
        ( r.op != pocketos_peripheral::Op::CameraCapture ||
            app_has_permission( state_, id, PocketOSPermissionStorageWrite ) );
    return pocketos_peripheral::dispatch(
        state_ ? state_->peripherals : pocketos_peripheral::Provider{}, r, allowed );
}

int PocketOS::app_http_request(
    const char* id, const char* method, const char* url, const char* body, char* out, size_t cap ) {
    if ( out && cap ) out[0] = 0;
    if ( !app_has_permission( state_, id, PocketOSPermissionNetwork ) ) return -403;
    if ( !platform_.network_http ) return -1;

    const int status = platform_.network_http( platform_.user, method, url, body, out, cap );
    if ( out && cap ) out[cap - 1] = 0;
    return status;
}

bool PocketOS::app_storage_read( const char* id, const char* path, void* out, size_t cap, size_t* size ) {
    if ( size ) *size = 0;
    return app_has_permission( state_, id, PocketOSPermissionStorageRead ) && platform_.storage_read &&
        platform_.storage_read( platform_.user, path, out, cap, size );
}

PocketOSStorageReadResult PocketOS::app_storage_read_checked(
    const char* id, const char* path, void* out, size_t cap, size_t* size ) {
    using R = PocketOSStorageReadResult;
    if ( size ) *size = 0;
    if ( !path || !*path || !out || !size || !cap ) return R::InvalidArgument;
    if ( !app_has_permission( state_, id, PocketOSPermissionStorageRead ) ) return R::AccessDenied;
    if ( platform_.storage_read_checked )
        return platform_.storage_read_checked( platform_.user, path, out, cap, size );
    if ( !platform_.storage_read ) return R::Unavailable;

    // False from the old API does not prove that the file is absent.
    return platform_.storage_read( platform_.user, path, out, cap, size ) ? R::Ok : R::IoError;
}

bool PocketOS::app_storage_write( const char* id, const char* path, const void* data, size_t size ) {
    return app_has_permission( state_, id, PocketOSPermissionStorageWrite ) && platform_.storage_write &&
        platform_.storage_write( platform_.user, path, data, size );
}

PocketOSStorageResult PocketOS::app_storage_write_checked(
    const char* id, const char* path, const void* data, size_t size ) {
    using R = PocketOSStorageResult;
    if ( !path || !*path || ( !data && size ) ) return R::InvalidArgument;
    if ( !app_has_permission( state_, id, PocketOSPermissionStorageWrite ) ) return R::AccessDenied;
    if ( !platform_.storage_write ) return R::Unavailable;
    return platform_.storage_write( platform_.user, path, data, size ) ? R::Ok : R::IoError;
}

bool PocketOS::app_ipc_publish( const char* id, const char* target, const char* topic, const char* payload ) {
    if ( !app_has_permission( state_, id, PocketOSPermissionSharedMemory ) || !target || !topic )
        return false;

    PocketOSIPCMessage& m = state_->ipc[state_->ipc_sequence % POCKETOS_IPC_MESSAGE_CAPACITY];
    m = {};
    m.sequence = ++state_->ipc_sequence;
    if ( state_->ipc_count < POCKETOS_IPC_MESSAGE_CAPACITY ) ++state_->ipc_count;
    pocketos::str_copy( m.sender, sizeof( m.sender ), id );
    pocketos::str_copy( m.target, sizeof( m.target ), target );
    pocketos::str_copy( m.topic, sizeof( m.topic ), topic );
    pocketos::str_copy( m.payload, sizeof( m.payload ), payload );
    return true;
}

bool PocketOS::app_ipc_read( const char* id, uint32_t after, PocketOSIPCMessage& out ) const {
    if ( !app_has_permission( state_, id, PocketOSPermissionSharedMemory ) ) return false;

    const uint32_t newest = state_->ipc_sequence;
    const uint32_t distance = newest - after;

    // Serial-number arithmetic: a cursor more than half the range ahead is
    // invalid/ambiguous. Never scan more than the retained message count.
    if ( distance > UINT32_MAX / 2u ) return false;

    const size_t count = distance < state_->ipc_count ? distance : state_->ipc_count;

    for ( size_t i = count; i > 0; --i ) {
        const uint32_t seq = newest - static_cast<uint32_t>( i - 1 );
        const PocketOSIPCMessage& m = state_->ipc[( seq - 1u ) % POCKETOS_IPC_MESSAGE_CAPACITY];

        if ( m.sequence == seq &&
            ( pocketos::str_eq( m.target, id ) || pocketos::str_eq( m.target, "*" ) ) ) {
            out = m;
            return true;
        }
    }

    return false;
}

void* PocketOS::app_private_memory( const char* id, size_t requested ) {
    if ( !state_ || !id || requested > POCKETOS_PRIVATE_MEMORY_BYTES ) return nullptr;

    for ( size_t i = 0; i < state_->app_count && i < POCKETOS_MAX_APPS; ++i )
        if ( pocketos::str_eq( state_->apps[i].id, id ) ) return state_->app_private_memory[i];

    return nullptr;
}


namespace {
// Only canonical relative ASCII paths are accepted by the new scoped API.
// The backend never receives the caller's raw path.
bool scoped_storage_path( const char* id, const char* path, char ( &out )[256] ) {
    if ( !id || !*id || !path || !*path ) return false;

    size_t pos = 0;

    for ( const char* p = "appdata/"; *p; ++p )
        out[pos++] = *p;

    for ( size_t i = 0; id[i]; ++i ) {
        const char c = id[i];
        if ( i >= 11 || !( ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) || c == '_' ) ) return false;
        out[pos++] = c;
    }

    out[pos++] = '/';

    size_t component = 0;
    size_t start = pos;

    for ( size_t i = 0;; ++i ) {
        const char c = path[i];

        if ( c == '/' || !c ) {
            if ( !component || ( component == 1 && out[start] == '.' ) ||
                ( component == 2 && out[start] == '.' && out[start + 1] == '.' ) || out[pos - 1] == '.' )
                return false;

            if ( !c ) {
                out[pos] = 0;
                return true;
            }

            component = 0;
        } else {
            if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) ||
                     c == '_' || c == '-' || c == '.' ) )
                return false;
            ++component;
        }

        if ( pos >= sizeof( out ) - 1 ) return false;
        out[pos++] = c;
        if ( c == '/' ) start = pos;
    }
}
}


bool PocketOS::app_storage_resolve( const char* id, const char* path, char ( &out )[256] ) {
    return scoped_storage_path( id, path, out );
}

uint8_t PocketOS::app_storage_open( const char* id, const char* path, uint8_t mode, void*& handle ) {
    using R = File::Result;
    using M = File::Mode;

    handle = nullptr;

    const auto m = static_cast<M>( mode );

    if ( m != M::Read && m != M::ReadWrite && m != M::CreateNew && m != M::Truncate )
        return static_cast<uint8_t>( R::InvalidArgument );
    if ( !app_has_permission( state_, id, PocketOSPermissionStorageRead ) ||
        ( m != M::Read && !app_has_permission( state_, id, PocketOSPermissionStorageWrite ) ) )
        return static_cast<uint8_t>( R::AccessDenied );

    char scoped[256];
    if ( !app_storage_resolve( id, path, scoped ) ) return static_cast<uint8_t>( R::InvalidArgument );
    if ( !platform_.storage_open ) return static_cast<uint8_t>( R::NotSupported );

    const auto result = platform_.storage_open( platform_.user, scoped, mode, handle );
    if ( result == static_cast<uint8_t>( R::Ok ) && !handle ) return static_cast<uint8_t>( R::IoError );
    return result;
}


// Replacement must never truncate the destination before a write succeeds.
uint8_t PocketOS::app_storage_replace( const char* id, const char* path, const void* data, uint32_t size ) {
    using R = File::Result;

    if ( !app_has_permission( state_, id, PocketOSPermissionStorageRead ) ||
        !app_has_permission( state_, id, PocketOSPermissionStorageWrite ) )
        return static_cast<uint8_t>( R::AccessDenied );

    char scoped[256];

    if ( !app_storage_resolve( id, path, scoped ) || ( size && !data ) )
        return static_cast<uint8_t>( R::InvalidArgument );
    if ( !platform_.storage_replace ) return static_cast<uint8_t>( R::NotSupported );

    return platform_.storage_replace( platform_.user, scoped, data, size );
}
