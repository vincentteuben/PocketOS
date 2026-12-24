//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - toggle model
//

#pragma once

// Includes
#include <stdint.h>

namespace pocketos {

// A value and its visual transition are independent. No clock service,
// scheduler registration, allocation or external storage is needed.
class ToggleModel {
public:
    static constexpr uint32_t duration_ms = 180;

    explicit constexpr ToggleModel( bool value = false )
        : value_( value ), from_( value ? 1.0f : 0.0f ), progress_( from_ ) {}

    bool value() const { return value_; }

    bool moving() const { return moving_; }

    float progress() const { return progress_; }

    float visual() const { return progress_ * progress_ * ( 3.0f - 2.0f * progress_ ); }

    void update( uint32_t now, bool animations_enabled ) {
        if ( !moving_ ) return;

        const uint32_t elapsed = now - started_ms_;
        const float target = value_ ? 1.0f : 0.0f;

        if ( !animations_enabled || elapsed >= duration_ms ) {
            progress_ = target;
            moving_ = false;
        } else {
            progress_ = from_ + ( target - from_ ) * float( elapsed ) / float( duration_ms );
        }
    }

    void set_value( bool value, uint32_t now, bool animate = true ) {
        update( now, animate );

        if ( !animate ) {
            value_ = value;
            progress_ = from_ = value ? 1.0f : 0.0f;
            moving_ = false;
            return;
        }

        if ( value == value_ ) return; // identical target never restarts motion
        value_ = value;
        from_ = progress_;
        started_ms_ = now;
        moving_ = progress_ != ( value ? 1.0f : 0.0f );
    }

private:
    bool value_ = false, moving_ = false;
    float from_ = 0.0f, progress_ = 0.0f;
    uint32_t started_ms_ = 0;
};

struct ToggleGeometry {
    int x, y, w, h, radius, thumb_radius;

    constexpr int left() const { return x + radius; }

    constexpr int right() const { return x + w - 1 - radius; }

    constexpr int center_y() const { return y + radius; }

    constexpr int center_x() const { return x + w / 2; }
};

constexpr ToggleGeometry toggle_geometry( int x, int y, int w, int h ) {
    // The full component rect is the hit target; the artwork is an inset
    // 7:4 capsule. The odd height aligns capsule and thumb pixel centers.
    if ( w < 17 || h < 11 ) return { x, y, 0, 0, 0, 0 };

    const int width_limit = int( int64_t( w - 4 ) * 4 / 7 );
    const int limit = h - 4 < width_limit ? h - 4 : width_limit;
    const int ideal = int( int64_t( h ) * 26 / 100 );
    int height = ideal < 15 ? 15 : ideal;

    if ( height > limit ) height = limit;
    if ( height < 7 ) return { x, y, 0, 0, 0, 0 };
    if ( height % 2 == 0 ) --height;

    const int width = int( ( int64_t( height ) * 7 + 2 ) / 4 );
    const int radius = height / 2;
    const int thumb = int( int64_t( height ) * 4 / 5 ) / 2;

    return { x + ( w - width ) / 2, y + ( h - height ) / 2, width, height, radius,
        thumb < radius - 1 ? thumb : radius - 1 };
}

} // namespace pocketos
