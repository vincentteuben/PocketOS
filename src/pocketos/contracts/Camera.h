//
//   ####  ###  #   # ##### ####   ###
//  #     #   # ## ## #     #   # #   #
//  #     ##### # # # ####  ####  #####
//  #     #   # #   # #     #  #  #   #
//   #### #   # #   # ##### #   # #   #
//
//  PocketOS - camera contract
//
//  Capture a complete image without knowing the camera hardware.
//
//        Scene         Camera           RGB888 frame
//      +-------+      +------+       +---------------+
//      |   *   |----->| ( O )|------>| R G B | R G B |
//      +-------+      +------+       | R G B | R G B |
//                                    +---------------+
//
//      The caller provides the frame buffer.
//

#pragma once

// Includes
#include <stdint.h>

class Camera {
public:
    // Destroy the camera.
    virtual ~Camera() = default;

    // Get the horizontal resolution in pixels.
    virtual uint32_t get_resolution_x() const = 0;

    // Get the vertical resolution in pixels.
    virtual uint32_t get_resolution_y() const = 0;

    // RGB888, tightly packed, row-major, top-left origin, R/G/B bytes.
    // Copies one complete frame, or returns false if none is ready or
    // capacity (in bytes) is insufficient. Does not block for a frame.
    // Try to copy one complete frame into the supplied buffer.
    virtual bool capture( uint8_t* pixels, uint32_t capacity ) = 0;
};
