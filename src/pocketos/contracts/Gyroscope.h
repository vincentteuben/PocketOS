//
//   ###  #   # ####   ###   ####  ####  ###  ####  #####
//  #      # #  #   # #   # #     #     #   # #   # #
//  # ###   #   ####  #   #  ###  #     #   # ####  ####
//  #   #   #   #  #  #   #     # #     #   # #     #
//   ####   #   #   #  ###  ####   ####  ###  #     #####
//
//  PocketOS - gyroscope contract
//
//  Measure angular velocity around the device axes.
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
//      Rotation follows the right-hand rule around each axis.
//

#pragma once

// Includes
#include <stdint.h>

class Gyroscope {
public:
    // Destroy the gyroscope.
    virtual ~Gyroscope() = default;

    // Device axes: +X right, +Y up, +Z out of the screen.
    // Right-hand angular velocity in degrees/s; false if unavailable.
    // Read the angular velocity about all three device axes.
    virtual bool get( float& x, float& y, float& z ) const = 0;
};
