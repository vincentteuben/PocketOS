//
//   ###  ####  #####  ###
//  #     #   #   #   #   #
//  # ### ####    #   #   #
//  #   # #       #   #   #
//   #### #     #####  ###
//
//  PocketOS - gpio contract
//
//  Read and write platform-defined input and output pins.
//
//                         +-----------+
//           digital in -->|           |--> digital out
//            analog in -->|   GPIO    |
//                         +-----------+
//
//      Digital levels: false / true
//      Analog input: millivolts
//
//      Let the platform worry about the registers.
//

#pragma once

// Includes
#include <stdint.h>

class GPIO {
public:
    // Configure the direction and optional input pull resistor.
    enum class Mode : uint8_t { Input, Output, InputPullUp, InputPullDown };

    // Destroy the gpio.
    virtual ~GPIO() = default;

    // Pin numbers are defined by the platform; false if unsupported.
    // Configure the mode of a pin.
    virtual bool set_mode( uint32_t pin, Mode mode ) = 0;

    // Read the digital level of a pin.
    virtual bool digital_read( uint32_t pin, bool& value ) const = 0;

    // Write a digital level to a pin.
    virtual bool digital_write( uint32_t pin, bool value ) = 0;

    // Analog input voltage in millivolts.
    // Read the analog input voltage.
    virtual bool analog_read( uint32_t pin, uint32_t& millivolts ) const = 0;
};
