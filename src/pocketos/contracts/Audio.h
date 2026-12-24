//
//   ###  #   # ####  #####  ###
//  #   # #   # #   #   #   #   #
//  ##### #   # #   #   #   #   #
//  #   # #   # #   #   #   #   #
//  #   #  ###  ####  #####  ###
//
//  PocketOS - audio contract
//
//  Feed stereo PCM frames to an audio device.
//
//      Application        PCM16 stereo          Audio
//      +---------+     +------+------+     +-----------+
//      | samples |---->|  L0  |  R0  |---->|   output  |
//      +---------+     +------+------+     +-----------+
//                      |  L1  |  R1  |
//                      +------+------+
//
//      Each frame contains two signed 16-bit samples.
//      Count frames, not bytes!
//

#pragma once

// Includes
#include <stdint.h>

class Audio {
public:
    // Signed PCM16, 44100 Hz, stereo, interleaved left/right.
    // All counts are stereo frames, not individual samples or bytes.
    // The fixed sample rate of the contract (Hz).
    static constexpr uint32_t SAMPLE_RATE = 44100;
    // The number of channels per frame.
    static constexpr uint8_t CHANNELS = 2;

    // Destroy the audio.
    virtual ~Audio() = default;

    // Get the available space in stereo frames.
    virtual uint32_t available() const = 0;

    // Nonblocking: returns the number of frames accepted.
    // Write stereo frames to the audio output.
    virtual uint32_t write( const int16_t* samples, uint32_t frames ) = 0;

    // Clear the audio buffer.
    virtual void clear() = 0;

    // Volume in percent (0..100).
    // Set the output volume.
    virtual void set_volume( uint8_t percent ) = 0;
};
