//
//  #     #####  ###  #   # #####      #### ##### #   #  ####  ###  ####
//  #       #   #     #   #   #       #     #     ##  # #     #   # #   #
//  #       #   # ### #####   #        ###  ####  # # #  ###  #   # ####
//  #       #   #   # #   #   #           # #     #  ##     # #   # #  #
//  ##### #####  #### #   #   #       ####  ##### #   # ####   ###  #   #
//
//  PocketOS - light sensor contract
//
//  Measure ambient illuminance independently of the sensor.
//
//          *          *          *
//            .        |        .
//              .      v      .
//                +--------+
//                | SENSOR |-----> lux
//                +--------+
//
//      Let there be light! ;-)
//

#pragma once

// Includes
#include <stdint.h>

class LightSensor {
public:
    // Destroy the light sensor.
    virtual ~LightSensor() = default;

    // Ambient illuminance in lux; false means unavailable.
    // Read the ambient illuminance in lux.
    virtual bool get( float& lux ) const = 0;
};
