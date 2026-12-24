//
//  #   # #####  #### ####   ###  ####  #   #  ###  #   # #####
//  ## ##   #   #     #   # #   # #   # #   # #   # ##  # #
//  # # #   #   #     ####  #   # ####  ##### #   # # # # ####
//  #   #   #   #     #  #  #   # #     #   # #   # #  ## #
//  #   # #####  #### #   #  ###  #     #   #  ###  #   # #####
//
//  PocketOS - microphone contract
//
//  Read mono PCM samples from an audio input.
//
//      Sound          Microphone         PCM16 mono
//        )))        +------------+       +---+---+---+
//       ))) ------->|   input    |------>| S0| S1| S2|
//        )))        +------------+       +---+---+---+
//
//      One signed 16-bit sample at a time.
//

#pragma once

// Includes
#include <stdint.h>

class Microphone {
public:
    // Destroy the microphone.
    virtual ~Microphone() = default;

    // Signed PCM16, 44100 Hz, mono. Counts are samples, not bytes.
    // The fixed sample rate of the contract (Hz).
    static constexpr uint32_t SAMPLE_RATE = 44100;
    // Get the number of samples available to read.
    virtual uint32_t available() const = 0;

    // Nonblocking; returns the number of samples copied.
    // Copy samples into the caller's buffer.
    virtual uint32_t read( int16_t* samples, uint32_t capacity ) = 0;
};
