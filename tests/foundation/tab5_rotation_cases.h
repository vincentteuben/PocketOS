//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - tab5 rotation cases
//

// Includes
#include "platform/tab5_native/rotated_scanout.h"
#include "platform/tab5_native/tab5_present_profile.h"

TEST( Tab5_RotatedScanoutTwoPagesExactSkipRepairAndDenseFallback ) {
    using namespace tab5;
    constexpr uint16_t BG = 0x1234, A = 0xf800, B = 0x07e0, C = 0x001f, Guard = 0xa55a;

    for ( int r : { 90, 180, 270 } ) {
        const int w = width( r ), h = height( r );
        const Rect full{ 0, 0, w, h };
        std::vector<uint16_t> logical( Pixels, BG ), shadow( Pixels, Guard );
        std::vector<uint16_t> a( Pixels + 2, Guard ), b( Pixels + 2, Guard ), expected( Pixels, BG );
        RotatedScanout tracker;
        ScanoutPages pages;
        FrameAccelerator accel{};

        EXPECT_TRUE( pages.init( a.data() + 1, b.data() + 1 ) );

        auto physical_index = [r]( int x, int y ) -> size_t {
            // Independent, explicit panel row-major oracle.
            if ( r == 90 ) return size_t( x ) * 720 + 719 - y;
            if ( r == 180 ) return size_t( 1279 - y ) * 720 + 719 - x;
            return size_t( 1279 - x ) * 720 + y;
        };
        auto paint = [&]( int x, int y, uint16_t c ) {
            logical[size_t( y ) * w + x] = c;
            expected[physical_index( x, y )] = c;
        };
        auto draw = [&]( const RotationPlan& p ) {
            auto* dst = pages.writable();
            EXPECT_TRUE( dst != nullptr );

            if ( p.work == RotationWork::Partial )
                EXPECT_TRUE( tracker.rotate_partial( p, r, dst, logical.data() ) );
            else {
                Rect out{};
                EXPECT_EQ( present( accel, dst, Pixels, r, full, logical.data(), Pixels, w, out ),
                    PresentPath::Software );
            }

            EXPECT_TRUE( std::equal( dst, dst + Pixels, expected.begin() ) );
            EXPECT_TRUE( pages.submit( dst ) );
            EXPECT_TRUE( pages.writable() == nullptr );
            EXPECT_TRUE( pages.complete() );
            tracker.commit( p, r, logical.data(), shadow.data() );
            EXPECT_EQ( a.front(), Guard );
            EXPECT_EQ( a.back(), Guard );
            EXPECT_EQ( b.front(), Guard );
            EXPECT_EQ( b.back(), Guard );
        };
        auto p = tracker.plan( r, full, logical.data(), shadow.data(), true );

        EXPECT_TRUE( p.work == RotationWork::Full && p.rebase );
        draw( p );

        auto* front = pages.front();
        p = tracker.plan( r, full, logical.data(), shadow.data(), false );
        EXPECT_EQ( p.work, RotationWork::Skip );
        EXPECT_EQ( p.changed_pixels, 0 );
        EXPECT_EQ( p.rotated_pixels, 0u );
        EXPECT_TRUE( front == pages.front() ); // no swap or write on skip
        paint( 1, 2, A );
        p = tracker.plan( r, { 1, 2, 1, 1 }, logical.data(), shadow.data(), false );
        EXPECT_EQ( p.work, RotationWork::Full );
        EXPECT_EQ( p.changed_pixels, 1 );
        draw( p );
        paint( w - 1, h - 1, B );
        p = tracker.plan( r, { w - 1, h - 1, 1, 1 }, logical.data(), shadow.data(), false );
        EXPECT_EQ( p.work, RotationWork::Partial );
        EXPECT_EQ( p.changed_pixels, 1 );
        EXPECT_TRUE( p.rotated_pixels > 0 && p.rotated_pixels < 4096 );
        draw( p );

        // Old back page missed the blue corner; an unrelated edit must
        // repair both the missing corner and this current edit.
        paint( 65, 67, C );
        p = tracker.plan( r, { 65, 67, 1, 1 }, logical.data(), shadow.data(), false );
        EXPECT_EQ( p.work, RotationWork::Partial );
        EXPECT_EQ( p.changed_pixels, 1 );
        draw( p );
        paint( 65, 67, BG ); // erase a changed pixel, not only drawing nonzero
        p = tracker.plan( r, full, logical.data(), shadow.data(), false );
        EXPECT_EQ( p.work, RotationWork::Partial );
        EXPECT_EQ( p.changed_pixels, 1 );
        draw( p );
        std::fill( logical.begin(), logical.end(), C );
        std::fill( expected.begin(), expected.end(), C );
        p = tracker.plan( r, full, logical.data(), shadow.data(), false );
        EXPECT_TRUE( p.work == RotationWork::Full && p.dense );
        EXPECT_EQ( p.changed_pixels, -1 );
        draw( p );

        for ( unsigned i = 0; i < RotatedScanout::DenseCooldown; ++i ) {
            p = tracker.plan( r, full, logical.data(), shadow.data(), false );
            EXPECT_TRUE( p.work == RotationWork::Full && !p.rebase );
            draw( p );
        }

        p = tracker.plan( r, full, logical.data(), shadow.data(), false );
        EXPECT_TRUE( p.rebase && p.work == RotationWork::Full );
        draw( p );
        p = tracker.plan( r, full, logical.data(), shadow.data(), false );
        EXPECT_EQ( p.work, RotationWork::Skip );
        tracker.reset();
        EXPECT_TRUE( tracker.plan( r, full, logical.data(), shadow.data(), true ).rebase );
        pages.fault();
        EXPECT_TRUE( pages.writable() == nullptr );
    }
}

TEST( Tab5_RotatedScanoutDirectDamageMixedHistoryAndPageGuards ) {
    using namespace tab5;
    constexpr uint16_t BG = 0x1234, A = 0xf800, B = 0x07e0, C = 0x001f, Guard = 0xa55a;
    constexpr size_t DirectBudget = 8192;

    for ( int r : { 90, 180, 270 } ) {
        const int w = width( r ), h = height( r );
        const Rect full{ 0, 0, w, h };
        std::vector<uint16_t> logical( Pixels, BG ), shadow( Pixels + 2, Guard );
        std::vector<uint16_t> a( Pixels + 2, Guard ), b( Pixels + 2, Guard ), expected( Pixels, BG ),
            visible( Pixels, Guard );
        RotatedScanout tracker;
        ScanoutPages pages;
        FrameAccelerator accel{};

        EXPECT_TRUE( pages.init( a.data() + 1, b.data() + 1 ) );

        auto physical_index = [r]( int x, int y ) -> size_t {
            // Independent, explicit panel row-major mapping; no renderer calls.
            if ( r == 90 ) return size_t( x ) * 720 + 719 - y;
            if ( r == 180 ) return size_t( 1279 - y ) * 720 + 719 - x;
            return size_t( 1279 - x ) * 720 + y;
        };
        auto paint = [&]( int x, int y, uint16_t c ) {
            logical[size_t( y ) * w + x] = c;
            expected[physical_index( x, y )] = c;
        };
        auto plan = [&]( Rect damage, bool force = false, size_t exact_budget = 8192,
                        size_t direct_budget = 8192 ) {
            return tracker.plan(
                r, damage, logical.data(), shadow.data() + 1, force, exact_budget, direct_budget );
        };
        auto check_direct = [&]( const RotationPlan& p ) {
            EXPECT_TRUE( p.direct );
            EXPECT_EQ( p.work, RotationWork::Partial );
            EXPECT_EQ( p.changed_pixels, -1 );
            EXPECT_EQ( p.compared_pixels, 0u );
            EXPECT_EQ( p.shadow_pixels, 0u );
            EXPECT_TRUE( p.rotated_pixels > 0 && p.rotated_pixels <= DirectBudget );
        };
        auto draw = [&]( const RotationPlan& p ) {
            EXPECT_TRUE( p.work != RotationWork::Skip );

            auto* dst = pages.writable();
            const auto* front = pages.front();

            EXPECT_TRUE( dst && front && dst != front );
            if ( !dst || !front || dst == front || p.work == RotationWork::Skip ) return;

            const auto prior_shadow = shadow;

            if ( p.work == RotationWork::Partial )
                EXPECT_TRUE( tracker.rotate_partial( p, r, dst, logical.data() ) );
            else {
                Rect out{};
                EXPECT_EQ( present( accel, dst, Pixels, r, full, logical.data(), Pixels, w, out, false ),
                    PresentPath::Software );
            }

            EXPECT_TRUE( graphics_test::matches_rgb565(
                dst, Pixels, 720, 1280, 720, expected.data(), expected.size() ) );
            EXPECT_TRUE( graphics_test::matches_rgb565(
                front, Pixels, 720, 1280, 720, visible.data(), visible.size() ) );
            EXPECT_TRUE( pages.submit( dst ) );
            EXPECT_TRUE( pages.writable() == nullptr );
            EXPECT_TRUE( pages.front() == front );
            EXPECT_TRUE( pages.complete() );
            tracker.commit( p, r, logical.data(), shadow.data() + 1 );
            EXPECT_TRUE( pages.front() == dst );
            EXPECT_TRUE( graphics_test::matches_rgb565(
                front, Pixels, 720, 1280, 720, visible.data(), visible.size() ) );
            if ( p.direct ) EXPECT_TRUE( shadow == prior_shadow );
            visible = expected;
            EXPECT_EQ( a.front(), Guard );
            EXPECT_EQ( a.back(), Guard );
            EXPECT_EQ( b.front(), Guard );
            EXPECT_EQ( b.back(), Guard );
            EXPECT_EQ( shadow.front(), Guard );
            EXPECT_EQ( shadow.back(), Guard );
        };

        // Establish two completely known pages via the exact route before
        // exercising the shadow-free route. The initial visible page is garbage.
        auto p = plan( full, true, DirectBudget, 0 );

        EXPECT_EQ( p.work, RotationWork::Full );
        draw( p );
        paint( 1, 2, A );
        p = plan( { 1, 2, 1, 1 }, false, DirectBudget, 0 );
        EXPECT_EQ( p.work, RotationWork::Full );
        draw( p );

        // The clipped final tile is only 16x32 or 32x16. The prior page
        // misses the red corner, so both separated tiles must be repaired.
        paint( w - 1, h - 1, B );
        p = plan( { w - 1, h - 1, 1, 1 } );
        check_direct( p );
        EXPECT_EQ( p.rotated_pixels, 1536u );
        draw( p );

        // A 2x2 logical rect crossing both tile boundaries represents four
        // full tiles, plus the old clipped back-page tile. Only two actual
        // pixels have changed; the direct route does not pretend to know that.
        paint( 31, 31, C );
        paint( 32, 32, A );
        p = plan( { 31, 31, 2, 2 } );
        check_direct( p );
        EXPECT_EQ( p.rotated_pixels, 4608u );

        auto repeated = plan( { 31, 31, 2, 2 } );
        EXPECT_EQ( repeated.rotated_pixels, p.rotated_pixels );
        draw( p );
        paint( w - 1, h - 1, BG );
        p = plan( { w - 1, h - 1, 1, 1 } );
        check_direct( p );
        EXPECT_EQ( p.rotated_pixels, 4608u );
        draw( p );
        paint( 31, 31, BG );
        p = plan( { 31, 31, 1, 1 } );
        check_direct( p );
        draw( p );

        // An identical logical edit is legal; a direct plan may repaint. Do
        // not assert a same-pixels skip on that path (no comparison was done).
        p = plan( { 31, 31, 1, 1 } );

        if ( p.work != RotationWork::Skip )
            draw( p );
        else
            EXPECT_TRUE( graphics_test::matches_rgb565(
                pages.front(), Pixels, 720, 1280, 720, expected.data(), expected.size() ) );

        // Broader damage needs a valid shadow again, not a stale shadow left
        // after direct updates. Two real broad edits must reach the panel.
        paint( 67, 89, B );
        p = plan( full );
        EXPECT_TRUE( p.work != RotationWork::Skip );
        draw( p );
        paint( 500, 500, C );
        p = plan( full );
        EXPECT_TRUE( p.work != RotationWork::Skip );
        draw( p );

        // Dense fallback followed by tiny damage: never assume the old back
        // page contains a dense update it never received.
        std::fill( logical.begin(), logical.end(), C );
        std::fill( expected.begin(), expected.end(), C );
        p = plan( full, false, 1024 );
        EXPECT_EQ( p.work, RotationWork::Full );
        draw( p );
        paint( 4, 4, A );
        p = plan( { 4, 4, 1, 1 } );
        EXPECT_EQ( p.work, RotationWork::Full );
        draw( p );
        paint( w - 1, h - 1, B );
        p = plan( { w - 1, h - 1, 1, 1 } );
        check_direct( p );
        draw( p );

        // Rotation/force-full resets can invalidate both pages. A small
        // damage rectangle must not bypass the forced complete repair.
        tracker.reset();
        paint( 4, 4, BG );
        p = plan( { 4, 4, 1, 1 }, true );
        EXPECT_EQ( p.work, RotationWork::Full );
        draw( p );
        paint( 7, 7, A );
        p = plan( { 7, 7, 1, 1 } );
        EXPECT_EQ( p.work, RotationWork::Full );
        draw( p );
        paint( 8, 8, B );
        p = plan( { 8, 8, 1, 1 } );
        check_direct( p );
        draw( p );
        pages.fault();
        EXPECT_TRUE( pages.writable() == nullptr );
    }
}

TEST( Tab5_RotatedScanoutDirectBudgetIgnoresUnperformedShadowWork ) {
    using namespace tab5;
    RotationCosts costs;

    costs.full( PresentPath::Software, 55000 );
    costs.full( PresentPath::Accelerated, 43000 );
    costs.partial( 66000, Pixels );

    const auto direct = costs.direct_budget( true );
    EXPECT_TRUE( direct > 0 && direct <= Pixels );
    costs.compare( 54000, Pixels );
    costs.shadow( 34000, Pixels );
    EXPECT_EQ( costs.direct_budget( true ), direct );
    EXPECT_EQ( costs.budget( Pixels, true ), 0u );
    EXPECT_TRUE( costs.direct_budget( false ) > 0 );
}

TEST( Tab5_RotationCostUsesAllPreparationAndCalibratesAngleChoice ) {
    using namespace tab5;
    RotationCosts landscape, portrait_upside_down;

    landscape.full( PresentPath::Software, 100000 );
    landscape.full( PresentPath::Accelerated, 30000 );
    portrait_upside_down.full( PresentPath::Software, 12000 );
    portrait_upside_down.full( PresentPath::Accelerated, 30000 );
    EXPECT_TRUE( landscape.prefer_ppa( true ) );
    EXPECT_TRUE( !portrait_upside_down.prefer_ppa( true ) );
    EXPECT_TRUE( !landscape.prefer_ppa( false ) );

    const size_t sparse_budget = landscape.budget( Pixels, true );
    landscape.compare( 30000, Pixels );
    EXPECT_EQ( landscape.budget( Pixels, true ), 0u );
    EXPECT_TRUE( landscape.budget( Pixels / 16, true ) > 0 );
    EXPECT_TRUE( sparse_budget > 0 && sparse_budget <= Pixels / 4 );
}

TEST( RenderProfiler_FramePercentilesAndSkippedWork ) {
    using namespace pocketos;
    using P = ProfileStage;
    FrameHistory history;
    int32_t p95, p99;

    history.percentile( p95, p99 );
    EXPECT_EQ( p95, -1 );
    EXPECT_EQ( p99, -1 );

    for ( int i = 1; i <= 128; ++i )
        history.add( i );

    history.percentile( p95, p99 );
    EXPECT_EQ( p95, 122 );
    EXPECT_EQ( p99, 127 );
    history.add( 1000 );
    history.percentile( p95, p99 );
    EXPECT_EQ( p95, 123 );
    EXPECT_EQ( p99, 128 );

    ProfileWindow w;
    ProfileSample sample;

    sample[P::Total] = 100;
    sample.rotate_path = 2;
    w.add( "FENIX", 90, 0, sample, true, 1 );
    sample.rotate_path = 1;
    sample[P::Total] = 200;
    w.add( "FENIX", 90, 10, sample, false, 2 );
    EXPECT_EQ( w.history.count, 2u );
    EXPECT_EQ( w.samples, 1u );
    w.history.percentile( p95, p99 );
    EXPECT_EQ( p95, 200 );
    w.add( "FENIX", 270, 20, sample, false, 3 );
    EXPECT_EQ( w.history.count, 1u );

    tab5::PresentTelemetry t;
    PocketOSPresentProfile pp{};

    t.skip( 17 );
    EXPECT_TRUE( t.take( &pp ) );
    EXPECT_TRUE( pp.skipped );
    EXPECT_EQ( pp.changed_permille, 0 );
    EXPECT_EQ( pp.rotated_permille, 0 );

    ProfileSample skipped;
    skipped[P::Present] = 20;
    skipped.present( pp );
    EXPECT_EQ( skipped[P::Diff], 17 );
    EXPECT_EQ( skipped[P::PresentOther], 3 );
    EXPECT_EQ( skipped[P::Rotate], 0 );
    EXPECT_EQ( skipped[P::Shadow], 0 );
}
