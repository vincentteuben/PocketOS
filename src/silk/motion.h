//
//   #### ##### #     #   #
//  #       #   #     #  #
//   ###    #   #     ###
//      #   #   #     #  #
//  ####  ##### ##### #   #
//
//  PocketOS - silk - motion
//

#pragma once
// Includes
#include <stdint.h>

namespace pocketos {

// Shared fixed-point easing for Silk transitions. Time subtraction supports
// uint32_t clock wrap; endpoints are exact even after a missed frame.
constexpr uint32_t motion_one = 1024u;

inline uint32_t smoothstep_q10( uint32_t elapsed, uint32_t duration ) {
    if ( !duration || elapsed >= duration ) return motion_one;
    const uint32_t t = elapsed * motion_one / duration;
    return ( t * t * ( 3072u - 2u * t ) + 524288u ) / 1048576u;
}

inline int motion_pixels( int extent, uint32_t progress ) {
    return int( ( uint32_t( extent ) * progress + 512u ) / motion_one );
}

// Reversible overlay position, sampled before retargeting. The duration
// scales to the remaining distance so repeated toggles never queue motion.
class OverlaySlide {
public:
    static constexpr uint32_t duration_ms = 240;

    uint32_t sample( uint32_t now, bool enabled ) {
        if ( !enabled || now - started_ >= duration_ ) {
            position_ = target_;
            duration_ = 0;
            return position_;
        }

        const int eased = int( smoothstep_q10( now - started_, duration_ ) );
        position_ = uint32_t( int( from_ ) + ( int( target_ ) - int( from_ ) ) * eased / int( motion_one ) );
        return position_;
    }

    void set( uint32_t now, bool enabled, bool open ) {
        sample( now, enabled );

        const uint32_t target = open ? motion_one : 0;
        if ( target == target_ ) return;
        from_ = position_;
        target_ = target;
        started_ = now;

        const uint32_t distance = from_ > target_ ? from_ - target_ : target_ - from_;
        duration_ = ( duration_ms * distance + motion_one - 1 ) / motion_one;

        if ( !enabled || !duration_ ) {
            position_ = target_;
            duration_ = 0;
        }
    }

    void reset() { *this = OverlaySlide{}; }

    bool moving() const { return duration_ != 0; }

    uint32_t position() const { return position_; }

private:
    uint32_t started_ = 0, duration_ = 0, position_ = 0, from_ = 0, target_ = 0;
};

constexpr uint32_t app_reveal_ms = 240;
constexpr uint32_t theme_reveal_ms = 220;
constexpr uint32_t toast_enter_ms = 180;
// HOME keeps the last presented app frame intact while it slides out,
// then holds the bare launcher before revealing the icon grid.
constexpr uint32_t home_slide_ms = 240;
constexpr uint32_t home_empty_ms = 40;
constexpr uint32_t home_flight_ms = 280;
constexpr uint32_t home_reveal_ms = home_slide_ms + home_empty_ms + home_flight_ms;

inline int home_slide_offset( int height, uint32_t elapsed ) {
    return motion_pixels( height, smoothstep_q10( elapsed, home_slide_ms ) );
}

inline uint32_t home_icon_progress( uint32_t elapsed ) {
    constexpr uint32_t start = home_slide_ms + home_empty_ms;
    return elapsed <= start ? 0 : smoothstep_q10( elapsed - start, home_flight_ms );
}

// Launch is the inverse HOME choreography: the live launcher grid expands
// and fades out, holds empty, then the freshly rendered app descends.
constexpr uint32_t launch_flight_ms = home_flight_ms;
constexpr uint32_t launch_empty_ms = home_empty_ms;
constexpr uint32_t launch_slide_ms = home_slide_ms;
constexpr uint32_t launch_reveal_ms = launch_flight_ms + launch_empty_ms + launch_slide_ms;

inline uint32_t launch_icon_progress( uint32_t elapsed ) {
    return motion_one - smoothstep_q10( elapsed, launch_flight_ms );
}

inline int launch_slide_offset( int height, uint32_t elapsed ) {
    constexpr uint32_t start = launch_flight_ms + launch_empty_ms;
    return elapsed <= start
        ? height
        : height - motion_pixels( height, smoothstep_q10( elapsed - start, launch_slide_ms ) );
}

} // namespace pocketos
