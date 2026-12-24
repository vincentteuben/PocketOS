//
//   #### ##### #     #   #
//  #       #   #     #  #
//   ###    #   #     ###
//      #   #   #     #  #
//  ####  ##### ##### #   #
//
//  PocketOS - silk - page slide
//

#pragma once
// Includes
#include <stdint.h>
#include "pocketos/app.h"
#include "silk/motion.h"

namespace pocketos {

// One time-based slide per Silk. The app supplies page identity and paints
// the two layers directly into the normal clipped graphics pipeline.
class PageSlide {
public:
    static constexpr uint32_t duration_ms = 240;

    void cancel() { direction_ = 0; }

    bool moving() const { return direction_ != 0; }

    void start( uint32_t now, bool enabled, int width, int height, int total, int from, int to,
        int source_focus, int direction ) {
        cancel();
        if ( !enabled || from == to || width <= 0 || height <= 0 || !direction ) return;
        started_ = now;
        width_ = width;
        height_ = height;
        total_ = total;
        from_ = from;
        to_ = to;
        source_focus_ = source_focus;
        direction_ = direction > 0 ? 1 : -1;
    }

    PocketOSPageSlide sample(
        uint32_t now, bool enabled, int width, int height, int total, int destination ) {
        if ( !direction_ ) return {};

        const uint32_t elapsed = now - started_;

        if ( !enabled || width != width_ || height != height_ || total != total_ || destination != to_ ||
            elapsed >= duration_ms ) {
            cancel();
            return {};
        }

        // Q10 smoothstep: monotonic ease in/out, no floats, allocation,
        // new framebuffer or animation scheduler slot.
        const int distance = motion_pixels( width, smoothstep_q10( elapsed, duration_ms ) );
        return { from_, source_focus_, -direction_ * distance, direction_ * ( width - distance ) };
    }

private:
    uint32_t started_ = 0;
    int width_ = 0, height_ = 0, total_ = 0, from_ = 0, to_ = 0, source_focus_ = -1, direction_ = 0;
};

} // namespace pocketos
