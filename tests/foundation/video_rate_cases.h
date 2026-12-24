//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - video rate cases
//

#pragma once
// Includes
#include "platform/tab5_native/diagnostic_queue.h"
#include "platform/tab5_native/rotated_scanout.h"

// These fixtures exercise real Core/VIDEO paths with a synthetic clock and
// controlled display outcome. They are transport/accounting tests, not panel
// FPS or DMA acceptance.

TEST( VideoRate_CountsEachAttemptByOutcomeAndExpiresEmptyEpoch ) {
    using namespace pocketos;
    TestPlatformState st;
    auto p = make_platform( st );

    // 0 = success, 1 = provider proved identical pixels, 2 = failure.
    p.video_present_profile = []( void* u, PocketOSPresentProfile* d ) {
        const int mode = fixture( u ).restarts;
        if ( mode == 2 ) return false;
        d->skipped = mode == 1;
        d->changed_permille = d->skipped ? 0 : 100;
        return true;
    };

    PocketOS os( p );
    EXPECT_TRUE( os.init() );

    auto& s = *os.state_;
    auto& g = s.graphics;
    auto& r = s.service_registry;

    EXPECT_EQ( r.get_int( "/VIDEO/render_attempts" ), -1 );
    EXPECT_EQ( r.get_float( "/VIDEO/render_fps" ), -1.0f );
    EXPECT_EQ( r.get_float( "/VIDEO/present_fps" ), -1.0f );
    EXPECT_EQ( r.get_float( "/VIDEO/render_frame_ms" ), -1.0f );
    EXPECT_EQ( r.get_int( "/VIDEO/profile_render_attempts" ), -1 );

    const auto attempt = [&]( uint32_t ms, bool damage, int mode, PresentOutcome expected ) {
        st.ms = ms;
        st.us = ms * 1000;
        st.restarts = mode;
        g.begin_frame();
        if ( damage ) g.pixel( 1, 1, uint16_t( ms ) );

        const int before = st.blits;
        const bool sent = driver_video_present( os );

        EXPECT_EQ( sent, expected == PresentOutcome::Presented );
        EXPECT_EQ( s.render_profiler.outcome, expected );
        EXPECT_EQ( st.blits - before, damage ? 1 : 0 );
        driver_video_frame_complete( os, ms, sent );
    };
    attempt( 100, true, 0, PresentOutcome::Presented );
    attempt( 200, false, 0, PresentOutcome::NoDamage );
    attempt( 300, true, 1, PresentOutcome::SamePixels );
    attempt( 400, true, 2, PresentOutcome::Failed );
    EXPECT_EQ( s.frame_count, 1u );
    EXPECT_EQ( s.video_pending_counts.attempts(), 4u );
    EXPECT_EQ( s.video_pending_counts.get( PresentOutcome::NoDamage ), 1u );
    st.ms = 1000;
    st.us = 1000000;

    DriverContext driver( &os, "VIDEO" );
    driver_video_update( driver );

    ServiceContext service( &os, "VIDEO" );
    service_video_update( service );
    EXPECT_EQ( r.get_float( "/VIDEO/fps" ), 1.0f ); // existing key = presentations
    EXPECT_EQ( r.get_float( "/VIDEO/present_fps" ), 1.0f );
    EXPECT_EQ( r.get_float( "/VIDEO/render_fps" ), 4.0f );
    EXPECT_EQ( r.get_float( "/VIDEO/render_frame_ms" ), 100.0f );
    EXPECT_EQ( r.get_int( "/VIDEO/render_attempts" ), 4 );
    EXPECT_EQ( r.get_int( "/VIDEO/present_frames" ), 1 );
    EXPECT_EQ( r.get_int( "/VIDEO/skipped_no_damage" ), 1 );
    EXPECT_EQ( r.get_int( "/VIDEO/skipped_same_pixels" ), 1 );
    EXPECT_EQ( r.get_int( "/VIDEO/present_failed" ), 1 );
    EXPECT_EQ( s.video_pending_counts.attempts(), 0u );
    EXPECT_FALSE( os.app_service_set_checked( "VIDEO", "render_fps", PocketOSValue::real( 99 ) ) );
    EXPECT_FALSE( os.app_service_set_checked( "VIDEO", "present_frames", PocketOSValue::integer( 99 ) ) );

    // No calls to render in the next epoch: driver tick must expire stale rates.
    st.ms = 2000;
    st.us = 2000000;
    driver_video_update( driver );
    service_video_update( service );
    EXPECT_EQ( r.get_float( "/VIDEO/fps" ), 0.0f );
    EXPECT_EQ( r.get_float( "/VIDEO/render_fps" ), 0.0f );
    EXPECT_EQ( r.get_int( "/VIDEO/render_attempts" ), 0 );
    EXPECT_EQ( r.get_int( "/VIDEO/present_failed" ), 0 );
}

TEST( VideoRate_HistoryRetainsAllOutcomesWithoutMixingStageRoutes ) {
    using namespace pocketos;
    using O = PresentOutcome;
    using P = ProfileStage;
    FrameHistory history;

    EXPECT_EQ( history.render_fps(), -1.0f );
    EXPECT_EQ( history.present_fps(), -1.0f );
    history.add( 10000, O::Presented );
    history.add( 10000, O::NoDamage );
    history.add( 10000, O::SamePixels );
    history.add( 10000, O::Failed );
    EXPECT_EQ( history.render_fps(), 100.0f );
    EXPECT_EQ( history.present_fps(), 25.0f );

    for ( unsigned i = 4; i < FrameHistory::Capacity; ++i )
        history.add( 10000, O::NoDamage );

    EXPECT_EQ( history.count, FrameHistory::Capacity );
    EXPECT_EQ( history.frames.attempts(), FrameHistory::Capacity );
    history.add( 10000, O::SamePixels ); // evicts the sole Presented attempt
    EXPECT_EQ( history.frames.get( O::Presented ), 0u );
    EXPECT_EQ( history.present_fps(), 0.0f );
    EXPECT_EQ( history.frames.get( O::SamePixels ), 2u );
    EXPECT_EQ( history.frames.get( O::NoDamage ), FrameHistory::Capacity - 3 );
    EXPECT_EQ( history.frames.attempts(), FrameHistory::Capacity );
    EXPECT_EQ( history.elapsed_us, uint64_t( FrameHistory::Capacity ) * 10000u );

    ProfileWindow w;
    ProfileSample a, b;
    static constexpr char APP[] = "FENIX";

    a[P::Total] = 20000;
    a[P::Present] = 10000;
    a.rotate_path = 2;
    a.outcome = O::Presented;
    b[P::Total] = 10000;
    b[P::Present] = 500;
    b.rotate_path = 0;
    b.outcome = O::NoDamage;
    w.add( APP, 0, 100, a, true, 1 );
    w.add( APP, 0, 110, b, false, 2 );
    EXPECT_EQ( w.samples, 1u ); // route-specific timing stats do not mix
    EXPECT_EQ( w.stages[profile_index( P::Present )].average( w.samples ), 500 );
    EXPECT_EQ( w.history.count, 2u );
    EXPECT_EQ( w.history.frames.get( O::Presented ), 1u );
    EXPECT_EQ( w.history.frames.get( O::NoDamage ), 1u );
    EXPECT_TRUE( w.history.render_fps() > 66.6f && w.history.render_fps() < 66.7f );
    EXPECT_TRUE( w.history.present_fps() > 33.3f && w.history.present_fps() < 33.4f );
    w.add( APP, 90, 120, b, false, 3 );
    EXPECT_EQ( w.history.count, 1u ); // new orientation is a new history
    EXPECT_EQ( w.history.frames.get( O::Presented ), 0u );
}

TEST( VideoRate_CoreAndPlatformPacingAreExplicitNonOverlappingStages ) {
    using namespace pocketos;
    using P = ProfileStage;
    TestPlatformState st;
    auto p = make_platform( st );

    p.delay_ms = []( void* u, uint32_t ms ) {
        auto& f = fixture( u );
        f.ms += ms;
        f.us += ms * 1000u;
    };

    PocketOS os( p );
    EXPECT_TRUE( os.init() );
    os.state_->boot_active = false;
    os.set_animations_enabled( false );
    EXPECT_TRUE( os.app_launch( "HELLO" ) );
    os.state_->silk.finish_motion( os );
    os.set_core_mode( PocketOSCoreMode::SleepyCore );
    os.note_idle_us( 9999 ); // before first measured interval: must be ignored
    st.ms = 20;
    st.us = 20000;
    os.loop();

    const auto& w = os.state_->render_profiler.selected( 0 );
    EXPECT_EQ( w.stages[profile_index( P::Idle )].last, 0 );
    EXPECT_EQ( st.ms, 40u ); // core requested 20 ms delay, now in next interval
    st.ms += 1;
    st.us += 1000;
    os.note_idle_us( 1000 ); // outer platform yield
    os.loop();
    EXPECT_EQ( w.stages[profile_index( P::Total )].last, 21000 );
    EXPECT_EQ( w.stages[profile_index( P::Idle )].last, 21000 );
    EXPECT_EQ( w.stages[profile_index( P::Bridge )].last, 0 );
    EXPECT_EQ( w.stages[profile_index( P::Other )].last, 0 );

    int32_t sum = 0;

    for ( unsigned i = profile_index( P::Platform ); i <= profile_index( P::Other ); ++i )
        sum += w.stages[i].last;

    EXPECT_EQ( sum, w.stages[profile_index( P::Total )].last );
    EXPECT_EQ( w.history.frames.attempts(), 2u );

    ServiceContext service( &os, "VIDEO" );
    EXPECT_TRUE( os.app_service_set_checked( "VIDEO", "profile_mode", PocketOSValue::integer( 1 ) ) );
    service_video_update( service );
    EXPECT_EQ( os.state_->service_registry.get_int( "/VIDEO/profile_idle_us" ), 21000 );
    EXPECT_EQ( os.state_->service_registry.get_int( "/VIDEO/profile_render_attempts" ), 2 );
}

TEST( VideoRate_NoClockLeavesNewTelemetryUnknownRatherThanInventingZero ) {
    using namespace pocketos;
    TestPlatformState st;
    auto p = make_platform( st );

    p.millis = nullptr;
    p.micros = nullptr;

    PocketOS os( p );
    EXPECT_TRUE( os.init() );
    os.state_->boot_active = false;
    os.set_animations_enabled( false );
    os.set_core_mode( PocketOSCoreMode::NoBrakes );
    os.loop();
    os.loop();

    auto& r = os.state_->service_registry;
    ServiceContext service( &os, "VIDEO" );

    service_video_update( service );
    EXPECT_EQ( r.get_float( "/VIDEO/fps" ), 0.0f ); // historical fallback
    EXPECT_EQ( r.get_float( "/VIDEO/render_fps" ), -1.0f );
    EXPECT_EQ( r.get_float( "/VIDEO/present_fps" ), -1.0f );
    EXPECT_EQ( r.get_int( "/VIDEO/render_attempts" ), -1 );
    EXPECT_EQ( r.get_int( "/VIDEO/profile_render_attempts" ), -1 );
    EXPECT_EQ( r.get_float( "/VIDEO/profile_render_fps" ), -1.0f );
    EXPECT_EQ( r.get_int( "/VIDEO/profile_idle_us" ), -1 );
}

TEST( VideoCadence_SessionHistogramCountsStallsAndWrap ) {
    using namespace pocketos;
    PresentCadence c;

    EXPECT_EQ( c.percentile( 99 ), -1 );

    uint32_t t = UINT32_MAX - 10000u;
    c.add( t );

    for ( unsigned i = 0; i < 26999; ++i ) {
        t += 33333;
        c.add( t );
    }

    t += 51000;
    c.add( t );
    EXPECT_EQ( c.count, 27000u );
    EXPECT_EQ( c.maximum, 51000u );
    EXPECT_EQ( c.over50, 1u );
    EXPECT_EQ( c.percentile( 95 ), 34000 );
    EXPECT_EQ( c.percentile( 99 ), 34000 );
    EXPECT_EQ( c.elapsed, uint64_t( 26999 ) * 33333 + 51000 );
    EXPECT_EQ( c.jitter(), 0 ); // integer mean variation over the entire session

    PresentCadence edge;
    edge.add( 0 );
    edge.add( 40000 );
    edge.add( 90000 );
    edge.add( 141001 );
    EXPECT_EQ( edge.over50, 1u );
    EXPECT_EQ( edge.percentile( 99 ), 51001 );
    EXPECT_EQ( edge.jitter(), 5500 );
}

TEST( FramePacing_AbsoluteFractionalDeadlinesAndNoCatchUp ) {
    using namespace pocketos;
    FramePacing p;
    uint32_t t = UINT32_MAX - 1000u;

    p.configure( t, 30 );
    EXPECT_TRUE( p.due( t ) );

    for ( unsigned i = 0; i < 30; ++i ) {
        EXPECT_TRUE( p.due( t ) );
        p.consume( t );
        EXPECT_FALSE( p.due( t ) );
        t = p.next;
    }

    EXPECT_EQ( t, uint32_t( UINT32_MAX - 1000u + 1000000u ) );

    const uint32_t late = t + 200000;
    p.consume( late );
    EXPECT_EQ( p.remaining( late ), 33333u );
    p.configure( late, 60 );
    EXPECT_TRUE( p.due( late ) );
    p.consume( late );
    EXPECT_EQ( p.remaining( late ), 16666u );
}

#include "pocketos/refresh_pacing.h"
TEST( RefreshPacing_StableHalfRefreshAndFencePhase ) {
    using namespace pocketos;
    // 60 Hz and the suspected 57.8 Hz panel: render starts one refresh
    // before the fence and neither free-running drift nor catch-up occurs.
    for ( const uint32_t period : { 16667u, 17300u } ) {
        RefreshPacing p;
        RefreshStamp stamp{ UINT32_MAX - 7, UINT32_MAX - 50000 };
        uint32_t start = 0;

        p.observe( stamp );
        EXPECT_FALSE( p.deadline( stamp.us, 30, start ) );

        for ( unsigned i = 0; i < 3; ++i ) {
            ++stamp.sequence;
            stamp.us += period;
            p.observe( stamp );
        }

        EXPECT_TRUE( p.deadline( stamp.us, 30, start ) );
        EXPECT_EQ( p.stride, 2u );
        EXPECT_EQ( start, stamp.us );
        p.begin();
        EXPECT_FALSE( p.before_submit( stamp ) );
        ++stamp.sequence;
        stamp.us += period;
        p.observe( stamp );
        p.presented( stamp );

        uint32_t previous = stamp.us;

        for ( unsigned i = 0; i < 27000; ++i ) {
            EXPECT_TRUE( p.deadline( stamp.us, 30, start ) );
            EXPECT_EQ( start, stamp.us + period );

            // Wake 300 us late, still plenty of time to draw and submit.
            ++stamp.sequence;
            stamp.us += period;
            p.observe( stamp );
            EXPECT_TRUE( p.deadline( stamp.us + 300, 30, start ) );
            p.begin();
            EXPECT_FALSE( p.before_submit( stamp ) );
            ++stamp.sequence;
            stamp.us += period;
            p.observe( stamp );
            p.presented( stamp );
            EXPECT_EQ( stamp.us - previous, 2 * period );
            previous = stamp.us;
        }

        EXPECT_EQ( p.missed_frames, 0u );
        EXPECT_EQ( p.late_starts, 0u );
    }
}

TEST( RefreshPacing_EarlyWakeMissAndSkipFallback ) {
    using namespace pocketos;
    RefreshPacing p;
    RefreshStamp s{ 100, 100000 };
    uint32_t start = 0;

    p.observe( s );

    // Sampling every other/third IRQ still estimates individual refreshes.
    for ( unsigned n : { 2u, 3u, 1u } ) {
        s.sequence += n;
        s.us += n * 17300;
        p.observe( s );
    }

    EXPECT_TRUE( p.deadline( s.us, 30, start ) );
    p.begin();
    ++s.sequence;
    s.us += 17300;
    p.observe( s );
    p.presented( s );
    EXPECT_TRUE( p.deadline( s.us, 30, start ) );
    p.begin(); // predicted early wake
    EXPECT_TRUE( p.before_submit( s ) );
    ++s.sequence;
    s.us += 17300;
    p.observe( s );
    EXPECT_FALSE( p.before_submit( s ) );

    // Fence completed one tick late; next deadline follows actual fence.
    s.sequence += 2;
    s.us += 34600;
    p.observe( s );
    p.presented( s );
    EXPECT_EQ( p.missed_frames, 1u );
    EXPECT_EQ( p.missed_refreshes, 1u );
    EXPECT_TRUE( p.deadline( s.us, 30, start ) );
    EXPECT_EQ( start, s.us + 17300 );
    ++s.sequence;
    s.us += 17300;
    p.observe( s );
    p.begin();
    p.finish_attempt(); // no damage: do not claim a fence
    s.sequence += 2;
    s.us += 34600;
    p.observe( s );
    EXPECT_TRUE( p.deadline( s.us, 30, start ) );
    EXPECT_EQ( start, s.us );
    EXPECT_EQ( p.missed_frames, 1u );

    // Deadlines missed before rendering are distinct from late DMA fences.
    s.sequence += 3;
    s.us += 51900;
    p.observe( s );
    EXPECT_TRUE( p.deadline( s.us, 30, start ) );
    EXPECT_EQ( start, s.us );
    EXPECT_EQ( p.late_starts, 1u );
    EXPECT_FALSE( p.deadline( s.us + 34601, 30, start ) ); // stale IRQ, software pacing
    EXPECT_FALSE( p.deadline( s.us, 0, start ) );
    ++s.sequence;
    s.us += 100000;
    p.observe( s ); // broken phase
    EXPECT_FALSE( p.deadline( s.us, 30, start ) );

    for ( unsigned i = 0; i < 3; ++i ) {
        ++s.sequence;
        s.us += 16667;
        p.observe( s );
    }

    EXPECT_TRUE( p.deadline( s.us, 30, start ) );
    EXPECT_EQ( p.stride, 2u );
    EXPECT_TRUE( p.deadline( s.us, 60, start ) );
    EXPECT_EQ( p.stride, 1u );
}

TEST( RefreshPacing_DivisorDoesNotOscillateAtRoundingBoundary ) {
    using namespace pocketos;
    RefreshPacing p;
    RefreshStamp stamp{ 0, 0 };
    uint32_t start = 0;

    p.observe( stamp );

    for ( unsigned i = 0; i < 3; ++i ) {
        ++stamp.sequence;
        stamp.us += 16666;
        p.observe( stamp );
    }

    EXPECT_TRUE( p.deadline( stamp.us, 40, start ) );
    EXPECT_EQ( p.stride, 2u );

    for ( unsigned i = 0; i < 30; ++i ) {
        ++stamp.sequence;
        stamp.us += 16700;
        p.observe( stamp );
        EXPECT_TRUE( p.deadline( stamp.us, 40, start ) );
        EXPECT_EQ( p.stride, 2u );
        p.begin();
        p.finish_attempt();
    }
}

TEST( RefreshPacing_AdaptsToRealWorkWithoutExtraRefreshIdle ) {
    using namespace pocketos;
    for ( const uint32_t work : { 5000u, 15000u, 42000u, 55000u } ) {
        RefreshPacing p;
        RefreshStamp stamp{ 100, 100000 };
        uint32_t start = 0;

        p.observe( stamp );

        for ( unsigned i = 0; i < 3; ++i ) {
            ++stamp.sequence;
            stamp.us += 17311;
            p.observe( stamp );
        }

        EXPECT_TRUE( p.deadline( stamp.us, 30, start ) );
        p.begin();
        p.measure_work( work );

        const uint32_t ticks = ( work + 17310 ) / 17311;
        stamp.sequence += ticks;
        stamp.us += ticks * 17311;
        p.observe( stamp );
        p.presented( stamp );
        EXPECT_TRUE( p.deadline( stamp.us, 30, start ) );

        const uint32_t budget = 34622;
        const uint32_t lead = work + 1500 > budget ? budget : work + 1500 < 17311 ? 17311 : work + 1500;

        EXPECT_EQ( p.lead_us(), lead );
        EXPECT_EQ( start - stamp.us, budget - lead );
        if ( work > budget ) EXPECT_EQ( start, stamp.us ); // overloaded: no artificial idle

        // 30 more periods at constant work: no accumulating phase drift.
        for ( unsigned i = 0; i < 30; ++i ) {
            const uint32_t delay = start - stamp.us;
            p.begin();
            p.measure_work( work );

            // The submission window intentionally holds early short work.
            const uint32_t used = delay + work > budget ? delay + work : budget;
            const uint32_t n = ( used + 17310 ) / 17311;

            stamp.sequence += n;
            stamp.us += n * 17311;
            p.observe( stamp );
            p.presented( stamp );
            EXPECT_TRUE( p.deadline( stamp.us, 30, start ) );
            EXPECT_EQ( start - stamp.us, budget - lead );
        }
    }
}

TEST( PresentCadence_TailBucketsDistinguishPercentileFromMaximum ) {
    using namespace pocketos;
    PresentCadence c;
    uint32_t t = 10;

    c.add( t );

    for ( unsigned i = 0; i < 98; ++i ) {
        t += 51000;
        c.add( t );
    }

    t += 69000;
    c.add( t );
    t += 1000000;
    c.add( t );
    EXPECT_EQ( c.percentile( 95 ), 55000 );
    EXPECT_EQ( c.percentile( 99 ), 70000 );
    EXPECT_EQ( c.maximum, 1000000u );
    EXPECT_EQ( c.over50, 100u );
}

TEST( DamageTiles_SeparatedRegionsDoNotFillBoundingRectangle ) {
    PocketOSDamageTiles t;
    t.mark( 0, 0, 33, 1 );
    t.mark( 1279, 719, 1, 1 );
    EXPECT_EQ( t.row[0], 3u );
    EXPECT_EQ( t.row[22], uint64_t( 1 ) << 39 );

    for ( unsigned i = 1; i < 22; ++i )
        EXPECT_EQ( t.row[i], 0u );
}


TEST( Tab5DiagnosticQueueNeverRetriesBlockedSinkInSameTick ) {
    tab5::DiagnosticQueue q;
    EXPECT_FALSE( q.enabled );
    q.set( true );

    for ( unsigned i = 0; i < q.Slots; ++i )
        EXPECT_TRUE( q.push( "abc", 3 ) );

    EXPECT_FALSE( q.push( "overflow", 8 ) );
    EXPECT_EQ( q.dropped, 1u );

    unsigned calls = 0;

    for ( unsigned n = 0; n < 100; ++n )
        q.drain_one( [&]( const char*, size_t ) {
            ++calls;
            return 0;
        } );

    EXPECT_EQ( calls, 100u );
    EXPECT_EQ( q.count, q.Slots );
    EXPECT_EQ( q.blocked, 100u );
    q.drain_one( [&]( const char* text, size_t count ) {
        EXPECT_EQ( count, 3u );
        EXPECT_EQ( text[0], 'a' );
        return 1;
    } );
    q.drain_one( [&]( const char* text, size_t count ) {
        EXPECT_EQ( count, 2u );
        EXPECT_EQ( text[0], 'b' );
        return 2;
    } );
    EXPECT_EQ( q.count, q.Slots - 1 );
    EXPECT_EQ( q.bytes, 3u );
    q.set( false );
    EXPECT_EQ( q.count, 0u );
    EXPECT_FALSE( q.enabled );
    q.drain_one( [&]( const char*, size_t ) {
        ++calls;
        return 0;
    } );
    EXPECT_EQ( calls, 100u );
}

TEST( Tab5RotationBandsCoalesceAndConserveCoverage ) {
    tab5::RotationTiles t;
    t.mark_rect( { 32, 32, 128, 96 } );
    t.mark_rect( { 320, 160, 64, 64 } );

    unsigned blocks = 0;
    size_t pixels = 0;

    t.blocks( 1280, 720, [&]( tab5::Rect r ) {
        ++blocks;
        pixels += size_t( r.w ) * r.h;
    } );
    EXPECT_EQ( blocks, 2u );
    EXPECT_EQ( pixels, t.area( 1280, 720 ) );

    tab5::RotatedScanout planner;
    PocketOSDamageTiles hint;

    hint.mark( 0, 0, 1280, 720 );

    auto p = planner.plan_tiles( 90, { 0, 0, 1280, 720 }, &hint, true, tab5::Pixels / 4, tab5::Pixels / 2 );
    planner.commit( p, 90, nullptr, nullptr );
    planner.commit( p, 90, nullptr, nullptr );

    PocketOSDamageTiles band;
    band.mark( 32, 384, 1152, 224 );
    p = planner.plan_tiles( 90, { 0, 0, 1280, 720 }, &band, false, tab5::Pixels / 4, tab5::Pixels / 2 );
    planner.commit( p, 90, nullptr, nullptr ); // stale full page repaired once
    p = planner.plan_tiles( 90, { 0, 0, 1280, 720 }, &band, false, tab5::Pixels / 4, tab5::Pixels / 2 );
    EXPECT_TRUE( p.cropped );
    EXPECT_EQ( p.rotated_pixels, size_t( 1152 * 224 ) );
    EXPECT_EQ( p.repair.block_count( 1280, 720 ), 1u );

    const auto fallback = planner.plan_tiles( 90, { 0, 0, 1280, 720 }, &band, false, tab5::Pixels / 4, 0 );
    EXPECT_TRUE( fallback.work == tab5::RotationWork::Full );
}


TEST( Tab5DiagnosticProviderBootsQuietAndFollowsLogSerialCommand ) {
    TestPlatformState st;
    auto p = make_platform( st );

    p.diagnostic_enable = []( void* u, bool on ) { fixture( u ).restarts = on ? 1 : 0; };
    st.restarts = 7;

    PocketOS os( p );
    EXPECT_TRUE( os.init() );
    EXPECT_FALSE( os.state_->log_serial );
    EXPECT_EQ( st.restarts, 0 );
    EXPECT_TRUE( pocket_os_console_execute( os, "log serial on" ) );
    EXPECT_TRUE( os.state_->log_serial );
    EXPECT_EQ( st.restarts, 1 );
    EXPECT_TRUE( pocket_os_console_execute( os, "log serial off" ) );
    EXPECT_FALSE( os.state_->log_serial );
    EXPECT_EQ( st.restarts, 0 );
}

TEST( Tab5CropEncodingsKeepExactRgb565CoordinatesAndAlignedBases ) {
    using namespace tab5;
    for ( int r : { 90, 180, 270 } ) {
        const Rect areas[] = { { 64, 96, 128, 64 }, { width( r ) - 32, height( r ) - 16, 32, 16 },
            { 0, 0, 32, 32 }, { width( r ) - 16, 32, 16, 96 },
            { 32, 384, width( r ) > 720 ? 1152 : 640, 224 } };
        for ( auto mode : { CropEncoding::Native, CropEncoding::Rebased, CropEncoding::Mirrored,
                  CropEncoding::RebasedMirrored } ) {
            for ( auto a : areas ) {
                const auto g = crop_geometry( r, a, mode );
                EXPECT_EQ( ( size_t( g.source_rows ) * width( r ) * 2 ) % 128, 0u );
                EXPECT_EQ( ( size_t( g.dest_rows ) * PW * 2 ) % 128, 0u );
                EXPECT_EQ( ( size_t( PH - g.dest_rows ) * PW * 2 ) % 128, 0u );
                EXPECT_EQ( g.in.y + g.source_rows, a.y );
                EXPECT_EQ( g.in.x, a.x );
                EXPECT_TRUE( g.in.y >= 0 && g.in.y + a.h <= height( r ) - g.source_rows );

                const int ow = g.ccw % 180 ? a.h : a.w, oh = g.ccw % 180 ? a.w : a.h;
                EXPECT_TRUE(
                    g.out.x >= 0 && g.out.x + ow <= PW && g.out.y >= 0 && g.out.y + oh <= PH - g.dest_rows );

                for ( int y = 0; y < a.h; ++y )
                    for ( int x = 0; x < a.w; ++x ) {
                        int X = x, Y = y;

                        switch ( g.ccw ) {
                        case 90:
                            X = y;
                            Y = a.w - 1 - x;
                            break;
                        case 180:
                            X = a.w - 1 - x;
                            Y = a.h - 1 - y;
                            break;
                        case 270:
                            X = a.h - 1 - y;
                            Y = x;
                            break;
                        }

                        if ( g.mirror ) {
                            X = ow - 1 - X;
                            Y = oh - 1 - Y;
                        }

                        const auto expected = physical( r, { a.x + x, a.y + y } );
                        EXPECT_EQ( g.out.x + X, expected.x );
                        EXPECT_EQ( g.dest_rows + g.out.y + Y, expected.y );
                    }
            }
        }
    }
}

TEST( Tab5DiagnosticQueueUsesOnlyScheduledIdleSlack ) {
    tab5::DiagnosticQueue q;
    q.set( true );
    EXPECT_TRUE( q.push( "abc", 3 ) );

    unsigned calls = 0;
    auto blocked = [&]( const char*, size_t ) {
        ++calls;
        return 0;
    };

    // Overloaded/fallback and sub-guard idle must leave queue untouched.
    for ( unsigned ticks = 0; ticks <= 2; ++ticks )
        EXPECT_FALSE( q.drain_idle( ticks, 1000, blocked ) );

    EXPECT_FALSE( q.drain_idle( 2, 999, blocked ) );
    EXPECT_EQ( calls, 0u );
    EXPECT_EQ( q.count, 1u );
    EXPECT_EQ( q.blocked, 0u );
    EXPECT_TRUE( q.drain_idle( 3, 1000, blocked ) );
    EXPECT_EQ( calls, 1u );
    EXPECT_EQ( q.count, 1u );
    EXPECT_EQ( q.blocked, 1u );
    EXPECT_TRUE( q.drain_idle( 17, 1000, [&]( const char* data, size_t n ) {
        ++calls;
        EXPECT_EQ( data[0], 'a' );
        EXPECT_EQ( n, 3u );
        return 1;
    } ) );
    EXPECT_EQ( calls, 2u );
    EXPECT_EQ( q.count, 1u );
    EXPECT_TRUE( q.drain_idle( 17, 1000, [&]( const char* data, size_t n ) {
        ++calls;
        EXPECT_EQ( data[0], 'b' );
        EXPECT_EQ( n, 2u );
        return 2;
    } ) );
    EXPECT_EQ( q.bytes, 3u );
    EXPECT_EQ( q.count, 0u );
    EXPECT_EQ( calls, 3u );
    EXPECT_FALSE( q.drain_idle( 30, 1000, blocked ) );
    q.set( false );
    EXPECT_FALSE( q.drain_idle( 30, 1000, blocked ) );
    EXPECT_EQ( calls, 3u );
}

TEST( Tab5DiagnosticIdleDoesNotMoveWakeTickOverFifteenMinutes ) {
    using namespace tab5;

    // 57.8 Hz panel, half-refresh pacing. Model a 17 ms idle in every
    // ~34 ms frame with variable tick crossing; backpressure covered above.
    DiagnosticQueue q;

    q.set( true );

    uint32_t tick = UINT32_MAX - 7;
    unsigned writes = 0, frames = 0;

    for ( uint32_t elapsed = 0; elapsed < 900000; elapsed += 34 ) {
        const uint32_t anchor = tick;
        EXPECT_TRUE( q.push( "trace", 5 ) );
        q.idle_window(
            uint32_t( 17 ), 1000, [&] { return tick; },
            [&]( const char*, size_t n ) {
                ++writes;
                tick += frames % 2;
                return int( n );
            },
            [&]( uint32_t old, uint32_t duration ) {
                EXPECT_EQ( old, anchor );
                EXPECT_EQ( duration, 17u );
                EXPECT_TRUE( uint32_t( tick - old ) < duration );
                tick = old + duration;
            } );
        EXPECT_EQ( tick, anchor + 17u );
        EXPECT_EQ( q.count, 0u );
        tick += 17;
        ++frames;
    }

    EXPECT_EQ( writes, frames );
    EXPECT_EQ( q.blocked, 0u );
    EXPECT_EQ( q.dropped, 0u );
    EXPECT_EQ( tick, uint32_t( UINT32_MAX - 7 + frames * 34 ) );
}
