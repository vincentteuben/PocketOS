//
//  #   #  ###  #   #  #### #####
//  ## ## #   # #   # #     #
//  # # # #   # #   #  ###  ####
//  #   # #   # #   #     # #
//  #   #  ###   ###  ####  #####
//
//  PocketOS - mouse contract
//
//  Read the pointer position and mouse button state.
//
//           +-----------+
//           | L | M | R |
//           |---+---+---|
//           |           |       Display position
//           |           |-----> (x,y) in pixels
//           +-----------+       + button mask
//

#pragma once

// Includes
#include <stdint.h>

class Mouse {
public:
    // Each mouse button has its own bit.
    enum Button : uint8_t {
        Left = 1,
        Right = 2,
        Middle = 4
    };

    // Absolute coordinates in display pixels; buttons are a bit mask.
    // A snapshot of the mouse state.
    struct State {
        int32_t x; // The horizontal position in pixels.
        int32_t y; // The vertical position in pixels.
        uint8_t buttons; // The pressed button bits.
    };

    // Destroy the mouse.
    virtual ~Mouse() = default;

    // Returns false when no mouse is available.
    // Read the current mouse state.
    virtual bool get( State& state ) const = 0;
};
