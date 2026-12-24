//
//   ###   ####  #### ##### #     ##### ####   ###  #   # ##### ##### ##### ####
//  #   # #     #     #     #     #     #   # #   # ## ## #       #   #     #   #
//  ##### #     #     ####  #     ####  ####  #   # # # # ####    #   ####  ####
//  #   # #     #     #     #     #     #  #  #   # #   # #       #   #     #  #
//  #   #  ####  #### ##### ##### ##### #   #  ###  #   # #####   #   ##### #   #
//
//  PocketOS - accelerometer contract
//
//  Measure linear acceleration, including gravity.
//
//             +Y
//              ^
//              |
//        +-----+-----+
//        |     o-----> +X
//        |           |
//        +-----------+
//          +Z points out of the screen.
//
//      Moving or standing still? Gravity is still there ;-)
//

#pragma once

// Includes
#include <stdint.h>

class Accelerometer {
public:
    // Destroy the accelerometer.
    virtual ~Accelerometer() = default;

    // Device axes: +X right, +Y up, +Z out of the screen.
    // Acceleration including gravity, in m/s^2; false if unavailable.
    // Read the acceleration along all three device axes.
    virtual bool get( float& x, float& y, float& z ) const = 0;
};
