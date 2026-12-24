//
//   #### ##### #     #   #
//  #       #   #     #  #
//   ###    #   #     ###
//      #   #   #     #  #
//  ####  ##### ##### #   #
//
//  PocketOS - silk - silk input
//

#pragma once

// Includes
#include "pocketos/app.h"

namespace pocketos {

// The route decision for an event when PULSE is closed and an app is
// available, after Escape has been handled. System-level Escape, PULSE
// interception and the boot guard live in Silk::dispatch.
enum class SilkRoute : uint8_t { ActiveApp, Home, Pulse };

// Vertical system actions are edge gestures, not content-scrolling gestures.
// The recognizer supplies the complete displacement; reconstruct the initial
// contact, never the release point. Round up to whole logical display pixels.
constexpr bool silk_vertical_edge( const PocketOSEvent& event, int height ) {
    if ( height <= 0 ) return false;

    const int32_t start = int32_t( event.y ) - int32_t( event.dy );
    if ( start < 0 || start >= height ) return false;

    const int32_t band = ( int32_t( height ) + 9 ) / 10;
    if ( event.type == PocketOSEventType::SwipeUp ) return event.dy < 0 && start >= height - band;
    if ( event.type == PocketOSEventType::SwipeDown ) return event.dy > 0 && start < band;
    return false;
}

constexpr SilkRoute silk_route( PocketOSEventType type, bool at_home, int configured_action,
    bool app_owns_vertical, bool vertical_edge ) {
    switch ( type ) {
    case PocketOSEventType::SwipeLeft:
    case PocketOSEventType::SwipeRight:
        // HOME owns horizontal page navigation regardless of configuration.
        if ( at_home ) return SilkRoute::ActiveApp;
        break;
    case PocketOSEventType::SwipeUp:
    case PocketOSEventType::SwipeDown:
        if ( app_owns_vertical || !vertical_edge ) return SilkRoute::ActiveApp;
        break;
    default:
        return SilkRoute::ActiveApp;
    }
    switch ( configured_action ) {
    case 1:
        return SilkRoute::Home;
    case 2:
        return SilkRoute::Pulse;

    // Zero disables the system action; legacy actions 3/4 and invalid
    // values deliberately fall through to the active app.
    default:
        return SilkRoute::ActiveApp;
    }
}


// A single touch stream, independent of PocketOS state, rendering and routing.
// This recognizer emits at most two events per hardware sample. The shell still
// decides which app/overlay receives them and whether boot suppresses dispatch.
class SilkInput final {
public:

    struct Batch {
        PocketOSEvent events[2]{};
        size_t count = 0;
    };

    Batch sample( bool down, uint16_t x, uint16_t y, uint32_t now, bool boot_active ) {
        Batch batch;

        if ( down ) {
            last_x_ = x;
            last_y_ = y;

            if ( !previous_touch_ ) {
                start_x_ = last_x_;
                start_y_ = last_y_;
                started_ms_ = now;
                drag_x_ = last_x_;
                drag_y_ = last_y_;

                auto& event = batch.events[batch.count++];
                event.type = PocketOSEventType::DragStart;
                event.x = static_cast<int16_t>( last_x_ );
                event.y = static_cast<int16_t>( last_y_ );
            } else {
                const int32_t dx = int32_t( last_x_ ) - drag_x_;
                const int32_t dy = int32_t( last_y_ ) - drag_y_;

                if ( magnitude( dx ) >= 2 || magnitude( dy ) >= 2 ) {
                    auto& event = batch.events[batch.count++];
                    event.type = PocketOSEventType::Drag;
                    event.x = static_cast<int16_t>( last_x_ );
                    event.y = static_cast<int16_t>( last_y_ );
                    event.dx = static_cast<int16_t>( dx );
                    event.dy = static_cast<int16_t>( dy );
                    drag_x_ = last_x_;
                    drag_y_ = last_y_;
                }
            }
        } else if ( previous_touch_ && !boot_active ) {
            // Release coordinates may be stale or zero; classify the last down
            // sample rather than treating release as a move.
            const int32_t dx = int32_t( last_x_ ) - start_x_;
            const int32_t dy = int32_t( last_y_ ) - start_y_;
            auto& event = batch.events[batch.count++];

            event.x = static_cast<int16_t>( last_x_ );
            event.y = static_cast<int16_t>( last_y_ );
            event.dx = static_cast<int16_t>( dx );
            event.dy = static_cast<int16_t>( dy );
            event.duration_ms = now - started_ms_;

            if ( near_start() ) {
                event.type = PocketOSEventType::Tap;
            } else if ( magnitude( dx ) > magnitude( dy ) ) {
                event.type = dx < 0 ? PocketOSEventType::SwipeLeft : PocketOSEventType::SwipeRight;
            } else {
                event.type = dy < 0 ? PocketOSEventType::SwipeUp : PocketOSEventType::SwipeDown;
            }

            auto& drag_end = batch.events[batch.count++];
            drag_end = event;
            drag_end.type = PocketOSEventType::DragEnd;
        }

        previous_touch_ = down;
        return batch;
    }

    // A finger is down, and lifting it now makes a Tap at x, y.
    bool tap_pending( int& x, int& y ) const {
        if ( !previous_touch_ || !near_start() ) return false;
        x = static_cast<int16_t>( last_x_ );
        y = static_cast<int16_t>( last_y_ );
        return true;
    }

private:

    // Differences of two uint16_t samples fit safely in int32_t even on
    // targets where int is only 16 bits.
    static constexpr int32_t magnitude( int32_t value ) { return value < 0 ? -value : value; }

    // Within the tap distance of the first contact.
    bool near_start() const {
        return magnitude( int32_t( last_x_ ) - start_x_ ) < 35 &&
            magnitude( int32_t( last_y_ ) - start_y_ ) < 35;
    }

    bool previous_touch_ = false;
    uint16_t start_x_ = 0;
    uint16_t start_y_ = 0;
    uint16_t last_x_ = 0;
    uint16_t last_y_ = 0;
    uint16_t drag_x_ = 0;
    uint16_t drag_y_ = 0;
    uint32_t started_ms_ = 0;
};

} // namespace pocketos
