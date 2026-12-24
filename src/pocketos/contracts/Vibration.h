//
//  #   # ##### ####  ####   ###  ##### #####  ###  #   #
//  #   #   #   #   # #   # #   #   #     #   #   # ##  #
//  #   #   #   ####  ####  #####   #     #   #   # # # #
//   # #    #   #   # #  #  #   #   #     #   #   # #  ##
//    #   ##### ####  #   # #   #   #   #####  ###  #   #
//
//  PocketOS - vibration contract
//
//  Start or stop a timed vibration effect.
//
//       strength
//          ^
//          |        +-----------+
//          |        |  effect   |
//          |        |           |
//          +--------+-----------+------> time
//                   |< duration>|
//
//      One effect at a time. No need to shake forever ;-)
//

#pragma once

// Includes
#include <stdint.h>

class Vibration {
public:
    // Destroy the vibration.
    virtual ~Vibration() = default;

    // Nonblocking; strength 0..100 percent, duration in milliseconds.
    // Replaces the previous effect; zero strength or duration stops it.
    // Start or replace a timed vibration effect.
    virtual bool start( uint8_t strength, uint32_t duration_ms ) = 0;

    // Stop the current vibration effect.
    virtual void stop() = 0;
};
