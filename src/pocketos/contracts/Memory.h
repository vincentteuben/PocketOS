//
//  #   # ##### #   #  ###  ####  #   #
//  ## ## #     ## ## #   # #   #  # #
//  # # # ####  # # # #   # ####    #
//  #   # #     #   # #   # #  #    #
//  #   # ##### #   #  ###  #   #   #
//
//  PocketOS - memory contract
//
//  Report the amount of RAM available to the system.
//
//      |<------------ total RAM ------------>|
//      +----------------------+--------------+
//      |     Non-free RAM     |   Free RAM   |
//      +----------------------+--------------+
//
//      All sizes are bytes.
//      Every byte counts ;-)
//

#pragma once

// Includes
#include <stdint.h>

class Memory {
public:
    // Destroy the memory.
    virtual ~Memory() = default;

    // RAM available to the system, in bytes.
    // Get the total RAM available to the system.
    virtual uint64_t get_total() const = 0;

    // Get the amount of free RAM.
    virtual uint64_t get_free() const = 0;
};
