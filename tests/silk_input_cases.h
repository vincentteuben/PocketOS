//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - silk input cases
//

#pragma once

// Includes
#include "silk/silk_input.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>

namespace silk_test {
using pocketos::SilkInput;
using E = PocketOSEventType;

#define SILK_CHECK( expr ) do { if (!(expr)) { \
    std::fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #expr); \
    std::abort(); \
} } while (false)

inline void check_event( const PocketOSEvent& event, E type, int16_t x, int16_t y, int16_t dx = 0,
    int16_t dy = 0, uint32_t duration = 0 ) {
    SILK_CHECK( event.type == type );
    SILK_CHECK( event.x == x && event.y == y );
    SILK_CHECK( event.dx == dx && event.dy == dy );
    SILK_CHECK( event.duration_ms == duration );
}

inline void check_start( const SilkInput::Batch& batch, int16_t x, int16_t y ) {
    SILK_CHECK( batch.count == 1 );
    check_event( batch.events[0], E::DragStart, x, y );
}

inline void check_drag( const SilkInput::Batch& batch, int16_t x, int16_t y, int16_t dx, int16_t dy ) {
    SILK_CHECK( batch.count == 1 );
    check_event( batch.events[0], E::Drag, x, y, dx, dy );
}

inline void check_release(
    const SilkInput::Batch& batch, E type, int16_t x, int16_t y, int16_t dx, int16_t dy, uint32_t duration ) {
    SILK_CHECK( batch.count == 2 );
    check_event( batch.events[0], type, x, y, dx, dy, duration );
    check_event( batch.events[1], E::DragEnd, x, y, dx, dy, duration );
}

inline void tap_and_idle() {
    SilkInput input;
    int x = 0, y = 0;

    SILK_CHECK( !input.tap_pending( x, y ) );
    SILK_CHECK( input.sample( false, 0, 0, 0, false ).count == 0 );
    SILK_CHECK( !input.tap_pending( x, y ) );
    check_start( input.sample( true, 320, 100, 10, false ), 320, 100 );
    SILK_CHECK( input.tap_pending( x, y ) && x == 320 && y == 100 );
    SILK_CHECK( input.sample( true, 320, 100, 20, false ).count == 0 );
    check_release( input.sample( false, 0, 0, 45, false ), E::Tap, 320, 100, 0, 0, 35 );
    SILK_CHECK( input.sample( false, 100, 100, 46, false ).count == 0 );
    check_start( input.sample( true, 12, 14, 50, false ), 12, 14 );
    check_release( input.sample( false, 320, 320, 50, false ), E::Tap, 12, 14, 0, 0, 0 );
}

inline void drag_jitter_and_last_sample() {
    SilkInput input;
    check_start( input.sample( true, 30, 40, 100, false ), 30, 40 );
    SILK_CHECK( input.sample( true, 31, 41, 101, false ).count == 0 );
    check_drag( input.sample( true, 32, 41, 102, false ), 32, 41, 2, 1 );
    SILK_CHECK( input.sample( true, 32, 40, 103, false ).count == 0 );
    check_drag( input.sample( true, 31, 39, 104, false ), 31, 39, -1, -2 );
    SILK_CHECK( input.sample( true, 30, 38, 105, false ).count == 0 );

    // Release uses the last sample, including sub-threshold drag movement.
    check_release( input.sample( false, 0, 0, 110, false ), E::Tap, 30, 38, 0, -2, 10 );
}

inline void check_displacement( int dx, int dy, E expected ) {
    SilkInput input;
    check_start( input.sample( true, 100, 100, 500, false ), 100, 100 );

    const uint16_t x = static_cast<uint16_t>( 100 + dx );
    const uint16_t y = static_cast<uint16_t>( 100 + dy );

    check_drag( input.sample( true, x, y, 501, false ), x, y, dx, dy );

    // What a control shows under the finger is what the release will do.
    int px = -1, py = -1;
    SILK_CHECK( input.tap_pending( px, py ) == ( expected == E::Tap ) );
    if ( expected == E::Tap ) SILK_CHECK( px == x && py == y );
    check_release( input.sample( false, 0, 0, 507, false ), expected, x, y, dx, dy, 7 );
    SILK_CHECK( !input.tap_pending( px, py ) );
}

inline void swipe_boundaries() {
    check_displacement( 34, 34, E::Tap );
    check_displacement( -34, -34, E::Tap );
    check_displacement( 35, 34, E::SwipeRight );
    check_displacement( -35, 34, E::SwipeLeft );
    check_displacement( 34, -35, E::SwipeUp );
    check_displacement( 34, 35, E::SwipeDown );
    check_displacement( 35, 35, E::SwipeDown ); // equal axes: vertical
    check_displacement( -35, -35, E::SwipeUp );
    check_displacement( 60, -35, E::SwipeRight );
    check_displacement( -60, 35, E::SwipeLeft );
    check_displacement( 35, -60, E::SwipeUp );
    check_displacement( -35, 60, E::SwipeDown );
}

inline void boot_lifecycle() {
    SilkInput input;
    check_start( input.sample( true, 10, 10, 10, true ), 10, 10 );
    check_drag( input.sample( true, 90, 10, 20, true ), 90, 10, 80, 0 );
    SILK_CHECK( input.sample( false, 0, 0, 30, true ).count == 0 );
    SILK_CHECK( input.sample( false, 0, 0, 40, false ).count == 0 );
    check_start( input.sample( true, 20, 20, 50, true ), 20, 20 );

    // Preserve the existing lifecycle: if boot ends during a touch, release
    // is classified from the original down sample.
    check_release( input.sample( false, 0, 0, 70, false ), E::Tap, 20, 20, 0, 0, 20 );
    check_start( input.sample( true, 1, 1, 80, false ), 1, 1 );
    check_release( input.sample( false, 0, 0, 81, false ), E::Tap, 1, 1, 0, 0, 1 );
}

inline void wraparound_and_wide_coordinates() {
    SilkInput input;
    check_start( input.sample( true, 0, 1, UINT32_MAX - 10, false ), 0, 1 );
    check_drag( input.sample( true, 65535, 1, UINT32_MAX, false ), static_cast<int16_t>( 65535 ), 1,
        static_cast<int16_t>( 65535 ), 0 );
    check_release( input.sample( false, 0, 0, 4, false ), E::SwipeRight, static_cast<int16_t>( 65535 ), 1,
        static_cast<int16_t>( 65535 ), 0, 15 );
    check_start( input.sample( true, 65535, 65535, 5, false ), static_cast<int16_t>( 65535 ),
        static_cast<int16_t>( 65535 ) );
    check_drag( input.sample( true, 65535, 0, 6, false ), static_cast<int16_t>( 65535 ), 0, 0,
        static_cast<int16_t>( -65535 ) );
    check_release( input.sample( false, 0, 0, 7, false ), E::SwipeUp, static_cast<int16_t>( 65535 ), 0, 0,
        static_cast<int16_t>( -65535 ), 2 );
}

inline void routing_matrix() {
    using pocketos::SilkRoute;
    using pocketos::silk_route;
    constexpr E event_types[] = { E::Tap, E::SwipeLeft, E::SwipeRight, E::SwipeUp, E::SwipeDown, E::DragStart,
        E::Drag, E::DragEnd, E::KeyLeft, E::KeyRight, E::KeyUp, E::KeyDown, E::KeyActivate, E::KeyNextPage,
        E::KeyPreviousPage, E::KeyEscape, static_cast<E>( 255 ) };

    for ( const E type : event_types ) {
        for ( const bool home : { false, true } ) {
            for ( const bool owns_vertical : { false, true } ) {
                for ( const bool edge : { false, true } )
                    for ( int action = -2; action < 8; ++action ) {
                        const bool horizontal = type == E::SwipeLeft || type == E::SwipeRight;
                        const bool vertical = type == E::SwipeUp || type == E::SwipeDown;
                        const bool system_swipe =
                            ( vertical && !owns_vertical && edge ) || ( horizontal && !home );
                        const SilkRoute expected = !system_swipe ? SilkRoute::ActiveApp
                            : action == 1                        ? SilkRoute::Home
                            : action == 2                        ? SilkRoute::Pulse
                                                                 : SilkRoute::ActiveApp;

                        SILK_CHECK( silk_route( type, home, action, owns_vertical, edge ) == expected );
                    }
            }
        }
    }

    // Reject arbitrary large registry values without translating them to an
    // action, and preserve compile-time usability.
    static_assert( silk_route( E::SwipeUp, false, 1, false, true ) == SilkRoute::Home );
    static_assert( silk_route( E::SwipeDown, false, 2, false, true ) == SilkRoute::Pulse );
    SILK_CHECK( silk_route( E::SwipeRight, false, 1000000, false, false ) == SilkRoute::ActiveApp );
}

inline void vertical_edge_boundaries() {
    using pocketos::silk_vertical_edge;

    // Independent exact boundaries: 135 rows => 14 reserved rows; 480 => 48.
    for ( const int height : { 135, 240, 480, 720, 1280, 1920 } ) {
        const int boundary = height == 135 ? 121 : height * 9 / 10;
        const int top = height - boundary;
        auto up = []( int start ) {
            return PocketOSEvent{ E::SwipeUp, 0, static_cast<int16_t>( start - 40 ), 0, -40 };
        };
        auto down = []( int start ) {
            return PocketOSEvent{ E::SwipeDown, 0, static_cast<int16_t>( start + 40 ), 0, 40 };
        };

        SILK_CHECK( silk_vertical_edge( up( boundary ), height ) );
        SILK_CHECK( silk_vertical_edge( up( height - 1 ), height ) );
        SILK_CHECK( !silk_vertical_edge( up( boundary - 1 ), height ) );
        SILK_CHECK( !silk_vertical_edge( up( height ), height ) );
        SILK_CHECK( silk_vertical_edge( down( 0 ), height ) );
        SILK_CHECK( silk_vertical_edge( down( top - 1 ), height ) );
        SILK_CHECK( !silk_vertical_edge( down( top ), height ) );
        SILK_CHECK( !silk_vertical_edge( down( -1 ), height ) );
        SILK_CHECK( !silk_vertical_edge( PocketOSEvent{ E::SwipeUp }, height ) );
        SILK_CHECK( !silk_vertical_edge( PocketOSEvent{ E::SwipeDown }, height ) );
    }

    SILK_CHECK( !silk_vertical_edge( PocketOSEvent{ E::SwipeUp, 0, 10, 0, -40 }, 0 ) );
}

inline void interleaved_instances_stress() {
    SilkInput a, b;
    uint32_t seed = 0x5EED1234;
    uint32_t tick = UINT32_MAX - 100;
    constexpr unsigned count = 100000;
    const E outcomes[] = { E::Tap, E::SwipeRight, E::SwipeLeft, E::SwipeDown, E::SwipeUp };
    const int dx[] = { 1, 35, -35, 0, 0 };
    const int dy[] = { -1, 0, 0, 35, -35 };

    for ( unsigned i = 0; i < count; ++i ) {
        // LCG provides reproducible variation in coordinates and cases.
        seed = seed * 1664525u + 1013904223u;

        const unsigned k = ( seed >> 17 ) % 5;
        const unsigned j = ( k + 2 ) % 5;
        const uint16_t x = static_cast<uint16_t>( 100 + ( seed % 1200 ) );
        const uint16_t y = static_cast<uint16_t>( 100 + ( ( seed >> 10 ) % 800 ) );
        const uint16_t x2 = static_cast<uint16_t>( x + 80 );
        const uint16_t y2 = static_cast<uint16_t>( y + 90 );

        check_start( a.sample( true, x, y, tick, false ), x, y );
        check_start( b.sample( true, x2, y2, tick + 1, false ), x2, y2 );

        const auto ax = static_cast<uint16_t>( x + dx[k] );
        const auto ay = static_cast<uint16_t>( y + dy[k] );
        const auto bx = static_cast<uint16_t>( x2 + dx[j] );
        const auto by = static_cast<uint16_t>( y2 + dy[j] );
        const auto am = a.sample( true, ax, ay, tick + 2, false );
        const auto bm = b.sample( true, bx, by, tick + 3, false );

        if ( k == 0 )
            SILK_CHECK( am.count == 0 );
        else
            check_drag( am, ax, ay, dx[k], dy[k] );

        if ( j == 0 )
            SILK_CHECK( bm.count == 0 );
        else
            check_drag( bm, bx, by, dx[j], dy[j] );

        int px = 0, py = 0;
        SILK_CHECK( a.tap_pending( px, py ) == ( k == 0 ) );
        SILK_CHECK( b.tap_pending( px, py ) == ( j == 0 ) );

        // Releases interleave in reverse order. Interaction state, gesture
        // classification and timestamps must remain isolated per instance.
        check_release( b.sample( false, 0, 0, tick + 4, false ), outcomes[j], bx, by, dx[j], dy[j], 3 );
        check_release( a.sample( false, 0, 0, tick + 6, false ), outcomes[k], ax, ay, dx[k], dy[k], 6 );
        tick += 7;
    }
}

inline void run() {
    tap_and_idle();
    drag_jitter_and_last_sample();
    swipe_boundaries();
    boot_lifecycle();
    wraparound_and_wide_coordinates();
    routing_matrix();
    vertical_edge_boundaries();
    interleaved_instances_stress();
    std::puts(
        "SILK input PASS: tap/drag/swipe thresholds, boot, clock wrap, wide coordinates, edge boundaries, route matrix (1360 cases), 200000 interleaved gestures (600000 samples)" );
}

#undef SILK_CHECK
} // namespace silk_test
