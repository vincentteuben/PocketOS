//
//  ####  #####  ####  ###  #   # ####   #### #####
//  #   # #     #     #   # #   # #   # #     #
//  ####  ####   ###  #   # #   # ####  #     ####
//  #  #  #         # #   # #   # #  #  #     #
//  #   # ##### ####   ###   ###  #   #  #### #####
//
//  PocketOS - resource contract
//
//  Describe a resource without owning its payload.
//
//      +------------+
//      | id         |    +-------------------+
//      | type       |    |                   |
//      | size       |    |   Resource data   |
//      | data ------+--->|                   |
//      +------------+    +-------------------+
//
//      A descriptor, not a copy of the resource.
//

#pragma once

// Includes
#include <stdint.h>

struct Resource {
    // The supported resource categories.
    enum class Type : uint8_t {
        Binary = 0,
        Image = 1,
        Texture = 2,
        Vector = 3,
        Font = 4,
        Audio = 5,
        Text = 6
    };

    uint32_t id; // The resource identifier.
    Type type; // The kind of resource.
    uint32_t size; // The size of the resource payload.
    const void* data; // Pointer to the read-only payload.
};
