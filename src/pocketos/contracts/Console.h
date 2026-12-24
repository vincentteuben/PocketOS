//
//   ####  ###  #   #  ####  ###  #     #####
//  #     #   # ##  # #     #   # #     #
//  #     #   # # # #  ###  #   # #     ####
//  #     #   # #  ##     # #   # #     #
//   ####  ###  #   # ####   ###  ##### #####
//
//  PocketOS - console contract
//
//  A portable byte-stream console for input and output.
//
//      +-------------+       read()       +-------------+
//      | Application |<-------------------|   Console   |
//      |             |------------------->|             |
//      +-------------+       write()      +-------------+
//
//      UTF-8 text is just a stream of bytes.
//

#pragma once

// Includes
#include <stdint.h>

class Console {
public:
    // Destroy the console.
    virtual ~Console() = default;

    // Byte-stream console; UTF-8 is the text convention.
    // Read/write are nonblocking and return the number of bytes transferred.
    // Get the number of bytes available to read.
    virtual uint32_t available() const = 0;

    // Copy incoming bytes into the caller's buffer.
    virtual uint32_t read( void* data, uint32_t capacity ) = 0;

    // Write bytes to the console.
    virtual uint32_t write( const void* data, uint32_t size ) = 0;
};
