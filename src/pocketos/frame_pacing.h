//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - frame pacing
//

#pragma once
// Includes
#include <stdint.h>

namespace pocketos {

// Modular microsecond deadlines; all comparisons are within half a clock wrap.
// Keep fractional periods (30 Hz = 33333,33333,33334 us) without drift.
struct FramePacing {
    uint32_t next = 0, fraction = 0;
    unsigned hz = 0;

    void reset() {
        hz = 0;
        fraction = 0;
    }

    void configure( uint32_t now, unsigned rate ) {
        if ( hz == rate ) return;
        hz = rate;
        next = now;
        fraction = 0;
    }

    bool due( uint32_t now ) const { return hz && int32_t( now - next ) >= 0; }

    uint32_t remaining( uint32_t now ) const { return hz && !due( now ) ? next - now : 0; }

    void consume( uint32_t now ) {
        if ( !hz ) return;

        const uint32_t period = 1000000u / hz;

        // An early invalidation or a missed whole period starts a new epoch.
        // Never issue a burst of catch-up renders.
        if ( !due( now ) || now - next >= period ) {
            next = now;
            fraction = 0;
        }

        next += period;
        fraction += 1000000u % hz;

        if ( fraction >= hz ) {
            ++next;
            fraction -= hz;
        }
    }
};
}
