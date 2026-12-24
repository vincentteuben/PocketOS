//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - host test
//

// Includes
#include "tab5_logic.h"
#include "tab5_present_profile.h"
#include "rotated_scanout.h"
#include <vector>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <algorithm>
using namespace tab5;
static int checks = 0;
#define CHECK( x ) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::abort();}}while(0)
static void touch_poll_policy() {
    TouchPollPolicy p;
    CHECK( p.due( 0, false, false ) );
    p.sampled( 0, true, false );
    CHECK( p.due( 1, false, false ) ); // no IRQ proof: legacy rate
    CHECK( p.due( 2, true, false ) );
    CHECK( p.irq_verified );
    p.sampled( 2, true, false );
    CHECK( !p.due( 20, false, false ) );
    CHECK( p.due( 21, false, true ) ); // asserted level fallback
    p.sampled( 21, true, true );
    CHECK( p.due( 22, false, false ) ); // drag and release always polled
    p.sampled( 22, true, false );
    CHECK( !p.due( 141, false, false ) );
    CHECK( p.due( 142, false, false ) ); // bounded missed-IRQ recovery
    p.sampled( 142, false, false );
    CHECK( p.due( 143, false, false ) ); // keep retrying a failed read
    p.sampled( UINT32_MAX - 10, true, false );
    CHECK( !p.due( 108, false, false ) );
    CHECK( p.due( 109, false, false ) );
    CHECK( p.due( 110, true, false ) );

    const uint8_t good[5] = { 2, 208, 5, 0, 10 }, bad_resolution[5] = { 2, 209, 5, 0, 10 },
                  bad_count[5] = { 2, 208, 5, 0, 11 };
    const uint8_t different[5] = { 2, 208, 5, 0, 9 }, empty[5] = {};

    CHECK( st7123_info_matches( good, good ) );
    CHECK( !st7123_info_matches( good, different ) );
    CHECK( !st7123_info_matches( bad_resolution, bad_resolution ) );
    CHECK( !st7123_info_matches( bad_count, bad_count ) );
    CHECK( !st7123_info_matches( empty, empty ) );

    bool active = true;
    int reads = 0, restores = 0;

    CHECK( read_touch_with_fallback(
        active,
        [&] {
            ++reads;
            return true;
        },
        [&] { ++restores; } ) );
    CHECK( active && reads == 1 && restores == 0 );
    CHECK( read_touch_with_fallback( active, [&] { return ++reads == 3; }, [&] { ++restores; } ) );
    CHECK( !active && reads == 3 && restores == 1 );
    CHECK( !read_touch_with_fallback(
        active,
        [&] {
            ++reads;
            return false;
        },
        [&] { ++restores; } ) );
    CHECK( reads == 4 && restores == 1 );
}

static void rotations() {
    for ( int r : { 0, 90, 180, 270 } ) {
        int w = width( r ), h = height( r );
        CHECK( size_t( w ) * h == Pixels );

        std::vector<uint16_t> src( Pixels ), dst( Pixels + 2, 0xa55a );

        for ( size_t i = 0; i < Pixels; ++i )
            src[i] = uint16_t( i * 1237 + 77 );

        Rect out{};
        CHECK( copy_damage( dst.data() + 1, Pixels, r, { 0, 0, w, h }, src.data(), Pixels, w, out ) );
        CHECK( out.x == 0 && out.y == 0 && out.w == PW && out.h == PH );

        for ( int y = 0; y < h; ++y )
            for ( int x = 0; x < w; ++x ) {
                Point p = physical( r, { x, y } ), q{};
                CHECK( p.x >= 0 && p.x < PW && p.y >= 0 && p.y < PH );
                CHECK( touch( r, p, q ) && q.x == x && q.y == y );
                CHECK( dst[1 + size_t( p.y ) * PW + p.x] == src[size_t( y ) * w + x] );
            }

        CHECK( dst.front() == 0xa55a && dst.back() == 0xa55a );

        // Strided partial damage, verify every touched and untouched pixel.
        std::fill( dst.begin(), dst.end(), 0xa55a );

        Rect area{ w - 9, h - 7, 7, 5 };
        size_t off = size_t( area.y ) * w + area.x;

        CHECK( copy_damage( dst.data() + 1, Pixels, r, area, src.data() + off, Pixels - off, w, out ) );

        for ( int y = 0; y < PH; ++y )
            for ( int x = 0; x < PW; ++x ) {
                Point q = logical( r, { x, y } );
                bool in = q.x >= area.x && q.x < area.x + area.w && q.y >= area.y && q.y < area.y + area.h;

                CHECK( dst[1 + size_t( y ) * PW + x] == ( in ? src[size_t( q.y ) * w + q.x] : 0xa55a ) );
                CHECK( in == ( x >= out.x && x < out.x + out.w && y >= out.y && y < out.y + out.h ) );
            }

        auto before = dst;
        CHECK( !copy_damage( dst.data() + 1, Pixels, r, { w - 1, 0, 2, 1 }, src.data(), Pixels, w, out ) );
        CHECK( !copy_damage( dst.data() + 1, Pixels - 1, r, { 0, 0, 1, 1 }, src.data(), Pixels, w, out ) );
        CHECK( !copy_damage( dst.data() + 1, Pixels, r, { 0, 0, 2, 2 }, src.data(), 1, w, out ) );
        CHECK( !copy_damage( dst.data() + 1, Pixels, r, { 0, 0, 2, 2 }, src.data(), Pixels, 1, out ) );
        CHECK( !copy_damage( dst.data() + 1, Pixels, r, { 0, 0, 0, 2 }, src.data(), Pixels, w, out ) );
        CHECK( !copy_damage( dst.data() + 1, Pixels, r, { -1, 0, 2, 2 }, src.data(), Pixels, w, out ) );
        CHECK( !copy_damage( dst.data() + 1, Pixels, 45, { 0, 0, 1, 1 }, src.data(), Pixels, w, out ) );
        CHECK( !copy_damage( dst.data() + 1, Pixels, r, { 0, 0, 1, 1 }, nullptr, Pixels, w, out ) );
        CHECK( dst == before );

        Point p{};
        CHECK( !touch( r, { -1, 0 }, p ) );
        CHECK( !touch( r, { PW, 0 }, p ) );
        CHECK( !touch( r, { 0, PH }, p ) );
    }
}

struct MockAccel {
    int calls = 0;
    int mode = 0;
};

static bool mock_rotate( void* user, uint16_t* dst, const uint16_t* src, int r ) {
    auto& m = *static_cast<MockAccel*>( user );
    ++m.calls;

    if ( m.mode == 1 ) {
        dst[0] = 0xffff;
        return false;
    }

    if ( m.mode == 2 ) {
        std::fill( dst, dst + Pixels, 0 );
        return true;
    }

    Rect out{};
    return copy_damage( dst, Pixels, r, { 0, 0, width( r ), height( r ) }, src, Pixels, width( r ), out );
}

static void tiled_partial_rotation() {
    // Odd dimensions and padding exercise both transpose tile edges. A
    // separately written inverse mapping is the oracle for every pixel;
    // untouched pixels and both end canaries must remain unchanged.
    constexpr int sw = 19, sh = 21, stride = 25;
    constexpr uint16_t guard = 0xa55a;
    uint16_t src[stride * sh];

    for ( int y = 0; y < sh; ++y )
        for ( int x = 0; x < stride; ++x )
            src[y * stride + x] = uint16_t( y * stride + x + 1 );

    Rect a{ 37, 43, sw, sh };

    for ( int r : { 0, 90, 180, 270 } ) {
        std::vector<uint16_t> dst( Pixels + 2, guard );
        Rect out{};

        CHECK( copy_damage( dst.data() + 1, Pixels, r, a, src, stride * sh, stride, out ) );

        for ( int py = 0; py < PH; ++py )
            for ( int px = 0; px < PW; ++px ) {
                int lx = px, ly = py;

                if ( r == 90 ) {
                    lx = py;
                    ly = 719 - px;
                }

                if ( r == 180 ) {
                    lx = 719 - px;
                    ly = 1279 - py;
                }

                if ( r == 270 ) {
                    lx = 1279 - py;
                    ly = px;
                }

                int x = lx - a.x, y = ly - a.y;
                bool covered = x >= 0 && x < sw && y >= 0 && y < sh;

                CHECK(
                    dst[1 + size_t( py ) * PW + px] == ( covered ? uint16_t( y * stride + x + 1 ) : guard ) );
                CHECK(
                    covered == ( px >= out.x && px < out.x + out.w && py >= out.y && py < out.y + out.h ) );
            }

        CHECK( dst.front() == guard && dst.back() == guard );
    }
}

static void present_telemetry() {
    using P = PocketOSPresentProfile;
    PresentTelemetry telemetry;
    P value{};

    CHECK( !telemetry.take( &value ) );
    telemetry.finish( true, 0, PresentPath::Software, 999, 14, 3000 );
    CHECK( telemetry.take( &value ) );
    CHECK( value.valid_mask == ( P::Rotate | P::Copy | P::Submit | P::Fence ) );
    CHECK( value.rotate_path == 0 && value.rotate_us == 0 && value.copy_us == 0 && value.submit_us == 14 &&
        value.fence_us == 3000 );
    CHECK( !telemetry.take( &value ) );
    telemetry.finish( true, 90, PresentPath::Accelerated, 31000, 600, 7000 );
    CHECK( telemetry.take( &value ) );
    CHECK( value.rotate_path == 2 && value.rotate_us == 31000 && value.submit_us == 600 &&
        value.fence_us == 7000 );
    telemetry.finish( false, 270, PresentPath::Software, 40000, 800, 0 );
    CHECK( telemetry.take( &value ) );
    CHECK( value.valid_mask == ( P::Rotate | P::Submit ) );
    CHECK( value.rotate_path == 1 && value.rotate_us == 40000 && value.submit_us == 800 );
    telemetry.finish( true, 180, PresentPath::Accelerated, 10, 20, 30 );
    telemetry.begin(); // next presentation fails before completion
    CHECK( !telemetry.take( &value ) );
    telemetry.finish( true, 0, PresentPath::Software, 10, 20, 30 );
    telemetry.finish( true, 90, PresentPath::Rejected, 10, 20, 30 );
    CHECK( !telemetry.take( &value ) );
}

static void acceleration() {
    std::vector<uint16_t> src( Pixels ), dst( Pixels ), ref( Pixels );

    for ( size_t i = 0; i < Pixels; ++i )
        src[i] = uint16_t( i * 1237 + 17 );

    for ( int r : { 90, 180, 270 } ) {
        Rect a{ 0, 0, width( r ), height( r ) }, out{};
        CHECK( copy_damage( ref.data(), Pixels, r, a, src.data(), Pixels, a.w, out ) );

        for ( int mode = 0; mode < 3; ++mode ) {
            MockAccel m{ 0, mode };
            FrameAccelerator ac{ &m, mock_rotate };

            CHECK( present( ac, dst.data(), Pixels, r, a, src.data(), Pixels, a.w, out ) ==
                ( mode == 0 ? PresentPath::Accelerated : PresentPath::Software ) );
            CHECK( dst == ref );
            CHECK( m.calls == 1 );
            CHECK( ac.disabled == ( mode != 0 ) );
            CHECK( present( ac, dst.data(), Pixels, r, a, src.data(), Pixels, a.w, out ) ==
                ( mode == 0 ? PresentPath::Accelerated : PresentPath::Software ) );
            CHECK( dst == ref );
            CHECK( m.calls == ( mode == 0 ? 2 : 1 ) );
        }

        FrameAccelerator none{};
        CHECK( present( none, dst.data(), Pixels, r, a, src.data(), Pixels, a.w, out ) ==
            PresentPath::Software );
        CHECK( dst == ref );

        MockAccel m{};
        FrameAccelerator ac{ &m, mock_rotate };

        CHECK( present( ac, dst.data(), Pixels, r, { 1, 2, 2, 2 }, src.data(), Pixels, a.w, out ) ==
            PresentPath::Software );
        CHECK( m.calls == 0 );
        CHECK( present( ac, dst.data(), Pixels, r, a, src.data(), Pixels, a.w, out, false ) ==
            PresentPath::Software );
        CHECK( m.calls == 0 && !ac.disabled && dst == ref ); // cost-choice CPU is not a hardware fault
        CHECK( present( ac, dst.data(), Pixels, r, a, src.data(), 1, a.w, out ) == PresentPath::Rejected );
        CHECK( m.calls == 0 );
    }
}

static void rotation_cost_policy() {
    RotationCosts costs;
    CHECK( costs.prefer_ppa( true ) && !costs.prefer_ppa( false ) );
    CHECK( costs.budget( Pixels, true ) == Pixels / 8 ); // conservative before calibration
    costs.full( PresentPath::Software, 100000 );
    costs.full( PresentPath::Accelerated, 30000 );
    CHECK( costs.prefer_ppa( true ) );
    CHECK( costs.budget( Pixels, true ) > 0 && costs.budget( Pixels, true ) < Pixels / 4 );

    const size_t initial = costs.budget( Pixels, true );
    costs.compare( 24000, Pixels );
    costs.shadow( 15000, Pixels );
    costs.partial( 25000, Pixels / 4 );
    CHECK( costs.diff_us == 24000 && costs.shadow_us == 15000 && costs.partial_cpu_us == 100000 );
    CHECK( costs.budget( Pixels, true ) < initial ); // diff+shadow consume preparation headroom
    CHECK( costs.budget( Pixels / 16, true ) > costs.budget( Pixels, true ) );
    costs.compare( 48000, Pixels );
    CHECK( costs.diff_us == 30000 && costs.budget( Pixels, true ) == 0 );
    CHECK( costs.budget( Pixels / 16, true ) > 0 ); // small damage can still win
    costs.compare( 5, 1 );
    CHECK( costs.diff_us == 30000 ); // tiny-call noise ignored

    RotationCosts cpu;
    cpu.full( PresentPath::Software, 12000 );
    cpu.full( PresentPath::Accelerated, 31000 );
    CHECK( !cpu.prefer_ppa( true ) );
    cpu.full( PresentPath::Software, 42000 );
    CHECK( cpu.cpu_us == 19500 );

    for ( int r : { 90, 180, 270 } ) {
        const int w = width( r ), h = height( r );
        const Rect full{ 0, 0, w, h };
        std::vector<uint16_t> logical( Pixels, 0x1234 ), shadow( Pixels, 0 ), expected( Pixels, 0x1234 );
        std::vector<uint16_t> a( Pixels + 2, 0xa55a ), b( Pixels + 2, 0xa55a );
        RotatedScanout tracker;
        ScanoutPages pages;
        FrameAccelerator accel{};

        CHECK( pages.init( a.data() + 1, b.data() + 1 ) );

        auto paint = [&]( int x, int y, uint16_t c ) {
            logical[size_t( y ) * w + x] = c;

            const size_t index = r == 90 ? size_t( x ) * 720 + 719 - y
                : r == 180               ? size_t( 1279 - y ) * 720 + 719 - x
                                         : size_t( 1279 - x ) * 720 + y;
            expected[index] = c;
        };
        auto draw = [&]( const RotationPlan& plan ) {
            auto* dst = pages.writable();
            CHECK( dst );

            if ( plan.work == RotationWork::Partial )
                CHECK( tracker.rotate_partial( plan, r, dst, logical.data() ) );
            else {
                Rect out{};
                CHECK( present( accel, dst, Pixels, r, full, logical.data(), Pixels, w, out, false ) ==
                    PresentPath::Software );
            }

            CHECK( std::equal( dst, dst + Pixels, expected.begin() ) );
            CHECK( pages.submit( dst ) );
            CHECK( pages.writable() == nullptr );
            CHECK( pages.complete() );
            tracker.commit( plan, r, logical.data(), shadow.data() );
            CHECK( a.front() == 0xa55a && a.back() == 0xa55a && b.front() == 0xa55a && b.back() == 0xa55a );
        };
        auto p = tracker.plan( r, full, logical.data(), shadow.data(), true, 2048 );

        CHECK( p.rebase && p.shadow_pixels == Pixels && !p.compared_pixels );
        draw( p );
        paint( 1, 2, 0xf800 );
        p = tracker.plan( r, full, logical.data(), shadow.data(), false, 2048 );
        CHECK( p.work == RotationWork::Full && p.changed_pixels == 1 && p.compared_pixels == Pixels );
        draw( p );

        // Same tile repair should take the CPU partial path.
        paint( 2, 3, 0x07e0 );
        p = tracker.plan( r, full, logical.data(), shadow.data(), false, 2048 );
        CHECK( p.work == RotationWork::Partial && p.rotated_pixels == 1024 && p.shadow_pixels == 1024 );
        draw( p );

        // Identical damage uses no page. A changed pixel in a different tile
        // would need that tile plus the stale one already at the budget.
        p = tracker.plan( r, full, logical.data(), shadow.data(), false, 1024 );
        CHECK( p.work == RotationWork::Skip && p.changed_pixels == 0 && p.compared_pixels == Pixels );
        paint( 65, 1, 0x001f );
        p = tracker.plan( r, full, logical.data(), shadow.data(), false, 1024 );
        CHECK( p.work == RotationWork::Full && p.dense && p.changed_pixels < 0 && p.shadow_pixels == 0 );
        CHECK( p.compared_pixels <= size_t( w ) * 2 ); // bail out at first differing tile
        draw( p );

        for ( unsigned n = 0; n < RotatedScanout::DenseCooldown; ++n ) {
            p = tracker.plan( r, full, logical.data(), shadow.data(), false, 0 );
            CHECK(
                p.work == RotationWork::Full && !p.rebase && p.compared_pixels == 0 && p.shadow_pixels == 0 );
            draw( p );
        }

        p = tracker.plan( r, full, logical.data(), shadow.data(), false, 0 );
        CHECK( p.work == RotationWork::Full && p.dense && p.compared_pixels == 0 && p.shadow_pixels == 0 );
        draw( p );
        tracker.reset();
        p = tracker.plan( r, full, logical.data(), shadow.data(), true, 0 );
        CHECK( p.work == RotationWork::Full && !p.rebase && p.dense );
        draw( p );
        tracker.reset();
        p = tracker.plan( r, full, logical.data(), shadow.data(), true, 2048 );
        draw( p );
        p = tracker.plan( r, full, logical.data(), shadow.data(), false, 2048 );
        CHECK( p.work == RotationWork::Skip );
        pages.fault();
        CHECK( !pages.writable() );
    }
}

static void disjoint_damage_scanout() {
    for ( int r : { 90, 180, 270 } ) {
        const int w = width( r ), h = height( r );
        Rect full{ 0, 0, w, h };
        std::vector<uint16_t> logical( Pixels, 0x1234 ), expected( Pixels, 0x1234 ), a( Pixels + 2, 0xbeef ),
            b( Pixels + 2, 0xbeef );
        ScanoutPages pages;
        RotatedScanout tracker;

        CHECK( pages.init( a.data() + 1, b.data() + 1 ) );

        for ( unsigned n = 0; n < 12; ++n ) {
            PocketOSDamageTiles tiles;

            if ( n == 0 ) {
                tiles.mark( 0, 0, w, h );
            } else {
                // Both corners and an independent changing center tile.
                for ( Point p : { Point{ 0, 0 }, Point{ w - 1, h - 1 }, Point{ w / 2 + int( n ), h / 2 } } ) {
                    uint16_t color = uint16_t( 0x4560 + n );
                    logical[size_t( p.y ) * w + p.x] = color;

                    const size_t i = r == 90 ? size_t( p.x ) * 720 + 719 - p.y
                        : r == 180           ? size_t( 1279 - p.y ) * 720 + 719 - p.x
                                             : size_t( 1279 - p.x ) * 720 + p.y;
                    expected[i] = color;
                    tiles.mark( p.x, p.y, 1, 1 );
                }
            }

            const auto plan = tracker.plan_tiles( r, full, &tiles, n == 0, Pixels / 4 );
            CHECK( plan.direct && plan.compared_pixels == 0 && plan.shadow_pixels == 0 );
            if ( n >= 3 ) CHECK( plan.work == RotationWork::Partial && plan.rotated_pixels < Pixels / 16 );

            auto* dst = pages.writable();
            auto* front = pages.front();
            const std::vector<uint16_t> old( front, front + Pixels );

            if ( plan.work == RotationWork::Partial )
                CHECK( tracker.rotate_partial( plan, r, dst, logical.data() ) );
            else {
                Rect out{};
                CHECK( copy_damage( dst, Pixels, r, full, logical.data(), Pixels, w, out ) );
            }

            CHECK( std::equal( old.begin(), old.end(), front ) ); // no active-page writes
            CHECK( std::equal( expected.begin(), expected.end(), dst ) );
            CHECK( pages.submit( dst ) && pages.complete() );
            tracker.commit( plan, r, logical.data(), nullptr ); // no logical shadow needed
            CHECK( a.front() == 0xbeef && a.back() == 0xbeef && b.front() == 0xbeef && b.back() == 0xbeef );
        }
    }
}

static void direct_damage_scanout() {
    constexpr uint16_t BG = 0x9ca6, Guard = 0xa55a;
    for ( int r : { 90, 180, 270 } ) {
        const int w = width( r ), h = height( r );
        const Rect full{ 0, 0, w, h };
        std::vector<uint16_t> logical( Pixels, BG ), shadow( Pixels + 2, Guard );
        std::vector<uint16_t> a( Pixels + 2, Guard ), b( Pixels + 2, Guard ), expected( Pixels, BG ),
            visible( Pixels, Guard );
        RotatedScanout tracker;
        ScanoutPages pages;
        FrameAccelerator accel{};

        CHECK( pages.init( a.data() + 1, b.data() + 1 ) );

        auto set = [&]( int x, int y, uint16_t c ) {
            logical[size_t( y ) * w + x] = c;

            // Mathematical oracle independent of the copy/present helpers.
            const size_t index = r == 90 ? size_t( x ) * 720 + 719 - y
                : r == 180               ? size_t( 1279 - y ) * 720 + 719 - x
                                         : size_t( 1279 - x ) * 720 + y;
            expected[index] = c;
        };
        auto equal = [&]( const uint16_t* dst, const std::vector<uint16_t>& wanted ) {
            const auto it = std::mismatch( dst, dst + Pixels, wanted.begin() );

            if ( it.first != dst + Pixels ) {
                const size_t i = size_t( it.first - dst );
                std::fprintf( stderr, "direct rotation %d pixel (%zu,%zu) actual=%04x expected=%04x\n", r,
                    i % 720, i / 720, unsigned( *it.first ), unsigned( *it.second ) );
            }

            CHECK( it.first == dst + Pixels );
        };
        unsigned partials = 0;

        for ( unsigned n = 0; n < 18; ++n ) {
            // Deliberate alternation of full, old-shadow, dense, forced,
            // direct and conservative edge damage. Every edit is real.
            Rect damage = full;
            bool force = n == 0 || n == 11;
            size_t budget = 8192, direct_budget = 8192;

            if ( n == 0 || n == 8 ) {
                const uint16_t bg = n == 0 ? 0x07e0 : 0x001f;
                std::fill( logical.begin(), logical.end(), bg );
                std::fill( expected.begin(), expected.end(), bg );
                if ( n == 8 ) budget = 1024;
            } else {
                const int x = n % 3 == 0 ? w - 2 : int( n * 43u ) % ( w - 1 ),
                          y = n % 4 == 0 ? h - 2 : int( n * 97u ) % ( h - 1 );
                set( x, y, uint16_t( 0x8000 + n ) );
                set( x + 1, y + 1, uint16_t( 0x0400 + n ) );
                damage = { x, y, 2, 2 };

                if ( n == 1 || n == 6 || n == 7 || n == 15 ) {
                    direct_budget = 0;
                    damage = full;
                }
            }

            if ( force ) tracker.reset();

            const auto before = shadow;
            const auto p =
                tracker.plan( r, damage, logical.data(), shadow.data() + 1, force, budget, direct_budget );

            CHECK( p.work != RotationWork::Skip );
            if ( force ) CHECK( p.work == RotationWork::Full );

            auto* dst = pages.writable();
            const auto* front = pages.front();

            CHECK( dst && front && dst != front );

            if ( p.work == RotationWork::Partial ) {
                CHECK( tracker.rotate_partial( p, r, dst, logical.data() ) );
                if ( p.direct ) {
                    ++partials;
                    CHECK( p.changed_pixels == -1 && p.compared_pixels == 0 && p.shadow_pixels == 0 );
                }
            } else {
                Rect out{};
                CHECK( present( accel, dst, Pixels, r, full, logical.data(), Pixels, w, out, false ) ==
                    PresentPath::Software );
            }

            equal( dst, expected );
            equal( front, visible );
            CHECK( pages.submit( dst ) );
            CHECK( !pages.writable() );
            CHECK( pages.front() == front );
            CHECK( pages.complete() );
            tracker.commit( p, r, logical.data(), shadow.data() + 1 );
            equal( front, visible );
            visible = expected;
            if ( p.direct ) CHECK( shadow == before );
            CHECK( a.front() == Guard && a.back() == Guard && b.front() == Guard && b.back() == Guard );
            CHECK( shadow.front() == Guard && shadow.back() == Guard );
        }

        CHECK( partials >= 4 );
    }
}

static void rtc_power() {
    Clock c{};
    uint8_t bytes[] = { 0x59, 0x58, 0x23 };

    CHECK( clock_decode( bytes, 0, c ) && c.h == 23 && c.m == 58 && c.s == 59 );
    CHECK( !clock_decode( bytes, 2, c ) );
    CHECK( c.h == 23 && c.m == 58 && c.s == 59 );
    CHECK( !clock_decode( nullptr, 0, c ) );
    bytes[0] = 0x6a;
    CHECK( !clock_decode( bytes, 0, c ) );
    bytes[0] = 0x60;
    CHECK( !clock_decode( bytes, 0, c ) );
    bytes[0] = 0;
    bytes[2] = 0x24;
    CHECK( !clock_decode( bytes, 0, c ) );
    bytes[2] = 0;
    bytes[1] = 0;
    CHECK( clock_decode( bytes, 0, c ) && c.h == 0 && c.m == 0 && c.s == 0 );
    CHECK( bus_mv( 800 ) == 1000 );
    CHECK( bus_mv( 0 ) == 0 );
    CHECK( bus_mv( 65535 ) == 81919 );
    CHECK( shunt_uv( 2 ) == 5 );
    CHECK( shunt_uv( 0xfffe ) == -5 );
    CHECK( shunt_uv( 0x8000 ) == -81920 );
    CHECK( capacity_mib( 2097152, 512 ) == 1024 );
    CHECK( capacity_mib( 1, 0 ) == 0 );
    CHECK( capacity_mib( UINT64_MAX, 512 ) == 0 );
    CHECK( capacity_mib( UINT64_MAX, 1 ) == UINT32_MAX );
}

static void storage() {
    char path[80];
    CHECK( storage_path( "/sdcard/pocketos", "/apps/a.bin", path, sizeof( path ) ) );
    CHECK( strcmp( path, "/sdcard/pocketos/apps/a.bin" ) == 0 );
    CHECK( storage_path( "/sdcard/pocketos", "a.txt", path, sizeof( path ) ) );

    for ( auto invalid : { "", "/", "//x", "a/../b", "../a", "a/./b", "a//b", "a/", "a\\b", "a:b", "a*b",
              "a?b", "a\nb", "a|b", ".. /x", "a./b", "a /b" } )
        CHECK( !storage_path( "/sdcard/pocketos", invalid, path, sizeof( path ) ) );

    CHECK( !storage_path( "/sdcard/pocketos", "a", path, 3 ) );
    CHECK( !storage_path( nullptr, "a", path, sizeof( path ) ) );
    CHECK( !storage_path( "/sdcard/pocketos", nullptr, path, sizeof( path ) ) );
}

static void audio_shared() {
    Tone t{};
    CHECK( !tone_begin( t, 0, 50 ) );
    CHECK( !tone_begin( t, 8001, 50 ) );
    CHECK( !tone_begin( t, 440, 0 ) );
    CHECK( !tone_begin( t, 440, 5001 ) );
    CHECK( tone_begin( t, 440, 100 ) );
    CHECK( t.remaining == 1600 );

    std::vector<int16_t> samples( 1600 * 2 + 2, 1234 );
    CHECK( tone_pcm( t, samples.data(), 1000 ) == 1000 );
    CHECK( t.remaining == 600 );
    CHECK( tone_pcm( t, samples.data() + 2000, 1000 ) == 600 );
    CHECK( t.remaining == 0 );
    CHECK( tone_pcm( t, samples.data(), 64 ) == 0 );

    for ( size_t i = 0; i < 3200; i += 2 ) {
        CHECK( samples[i] == samples[i + 1] );
        CHECK( samples[i] >= -2048 && samples[i] <= 2048 );
    }

    CHECK( samples[3200] == 1234 && samples[3201] == 1234 );
    CHECK( peak( samples.data(), 3200 ) <= 0.0625f );

    int16_t min = -32768;
    CHECK( peak( &min, 1 ) == 1.f );
    CHECK( peak( nullptr, 100 ) == 0.f );

    SharedPort p = SharedPort::Idle;
    CHECK( !claim( p, SharedPort::Idle ) );
    CHECK( claim( p, SharedPort::UsbHost ) );
    CHECK( !claim( p, SharedPort::Rs485 ) );
    p = SharedPort::Idle;
    CHECK( claim( p, SharedPort::Rs485 ) );
    CHECK( !claim( p, SharedPort::UsbHost ) );

    Readiness idle{};
    CHECK( !idle.video && !idle.touch && !idle.imu && !idle.rtc && !idle.power && !idle.sd && !idle.speaker &&
        !idle.mic && !idle.wifi && !idle.camera && !idle.usb && !idle.rs485 );
}

static void radio_gate() {
    RadioGate offline;
    CHECK( !offline.ready( false ) );
    CHECK( offline.ready( true ) );
    offline.fail();
    CHECK( offline.failed() );
    CHECK( !offline.ready( false ) );
    CHECK( !offline.ready( true ) );
    offline.fail();
    CHECK( !offline.ready( true ) );

    RadioGate next_boot;
    CHECK( !next_boot.failed() );
    CHECK( next_boot.ready( true ) );

    Readiness local{};
    local.video = local.touch = local.sd = local.mic = true;
    CHECK( local.video && local.touch && local.sd && local.mic && !offline.ready( true ) );
}

static void board_orientation() {
    CHECK( panel_rotation( 0 ) == 0 && panel_rotation( 180 ) == 180 );
    CHECK( panel_rotation( 90 ) == 270 && panel_rotation( 270 ) == 90 );

    std::vector<uint16_t> logical_frame( Pixels );

    for ( size_t i = 0; i < Pixels; ++i )
        logical_frame[i] = uint16_t( i );

    Rect band{};
    const auto* direct = portrait_band( logical_frame.data(), Pixels, 0, { 23, 11, 45, 17 }, band );

    CHECK( direct == logical_frame.data() + 11 * PW );
    CHECK( band.x == 0 && band.y == 11 && band.w == PW && band.h == 17 );

    for ( int y = 0; y < 17; ++y )
        for ( int x = 0; x < PW; ++x )
            CHECK( direct[y * PW + x] == uint16_t( ( 11 + y ) * PW + x ) );

    CHECK( portrait_band( logical_frame.data(), Pixels, 0, { 0, 0, PW, PH }, band ) == logical_frame.data() );
    CHECK( !portrait_band( logical_frame.data(), Pixels, 90, { 0, 0, 1, 1 }, band ) );
    CHECK( !portrait_band( logical_frame.data(), Pixels - 1, 0, { 0, 0, 1, 1 }, band ) );
    CHECK( !portrait_band( logical_frame.data(), Pixels, 0, { 0, PH, 1, 1 }, band ) );

    // Manually specified raw panel corners for all user-facing orientations.
    const Point top_left[] = { { 0, 0 }, { 0, 1279 }, { 719, 1279 }, { 719, 0 } };
    const int rotations[] = { 0, 90, 180, 270 };

    for ( int i = 0; i < 4; ++i ) {
        int r = panel_rotation( rotations[i] );
        Point p = physical( r, { 0, 0 } ), q{};

        CHECK( p.x == top_left[i].x && p.y == top_left[i].y );
        CHECK( touch( r, top_left[i], q ) && q.x == 0 && q.y == 0 );
        CHECK( width( r ) == width( rotations[i] ) && height( r ) == height( rotations[i] ) );

        // Independent, asymmetric RGB565 damage oracle. Raw panel rectangle
        // origin and all four colors are authored for each orientation.
        constexpr uint16_t rgb[] = { 0xf800, 0x07e0, 0x001f, 0xffff };
        constexpr uint16_t expected[][4] = {
            { 0xf800, 0x07e0, 0x001f, 0xffff }, // portrait up
            { 0x07e0, 0xffff, 0xf800, 0x001f }, // logical right => panel 270
            { 0xffff, 0x001f, 0x07e0, 0xf800 }, // portrait down
            { 0x001f, 0xf800, 0xffff, 0x07e0 } // logical left => panel 90
        };
        constexpr Point starts[] = { { 0, 0 }, { 0, 1278 }, { 718, 1278 }, { 718, 0 } };
        std::vector<uint16_t> dst( Pixels + 2, 0xa55a );
        Rect damage{};

        CHECK( copy_damage( dst.data() + 1, Pixels, r, { 0, 0, 2, 2 }, rgb, 4, 2, damage ) );
        CHECK( damage.x == starts[i].x && damage.y == starts[i].y && damage.w == 2 && damage.h == 2 );

        for ( int y = 0; y < PH; ++y )
            for ( int x = 0; x < PW; ++x ) {
                int dx = x - starts[i].x, dy = y - starts[i].y;
                const uint16_t wanted =
                    dx >= 0 && dx < 2 && dy >= 0 && dy < 2 ? expected[i][dy * 2 + dx] : 0xa55a;

                if ( dst[1 + size_t( y ) * PW + x] != wanted )
                    std::fprintf( stderr, "rotation %d pixel (%d,%d) actual=%04x expected=%04x\n",
                        rotations[i], x, y, unsigned( dst[1 + size_t( y ) * PW + x] ), unsigned( wanted ) );

                CHECK( dst[1 + size_t( y ) * PW + x] == wanted );
            }

        CHECK( dst.front() == 0xa55a && dst.back() == 0xa55a );
    }
}

int main() {
    touch_poll_policy();
    rotations();
    tiled_partial_rotation();
    present_telemetry();
    acceleration();
    rotation_cost_policy();
    disjoint_damage_scanout();
    direct_damage_scanout();
    rtc_power();
    storage();
    audio_shared();
    radio_gate();
    board_orientation();
    printf( "Tab5 host logic: PASS (%d assertions)\n", checks );

    // Host-only CPU copy estimate. No ESP32-P4 performance claim.
    std::vector<uint16_t> src( Pixels, 123 ), dst( Pixels );
    Rect out{};

    for ( int r : { 0, 90, 180, 270 } ) {
        auto start = std::chrono::steady_clock::now();

        for ( int i = 0; i < 30; ++i ) {
            src[i] = uint16_t( i );
            CHECK( copy_damage( dst.data(), Pixels, r, { 0, 0, width( r ), height( r ) }, src.data(), Pixels,
                width( r ), out ) );
        }

        double elapsed =
            std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - start ).count() /
            30;
        printf( "HOST ONLY rotation=%d RGB565 %.3f ms/frame\n", r, elapsed );
    }
}
