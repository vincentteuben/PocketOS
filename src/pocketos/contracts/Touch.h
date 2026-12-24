//
//  #####  ###  #   #  #### #   #
//    #   #   # #   # #     #   #
//    #   #   # #   # #     #####
//    #   #   # #   # #     #   #
//    #    ###   ###   #### #   #
//
//  PocketOS - touch contract
//
//  Read active contacts without depending on the touch controller.
//
//            +-----------------------+
//            |                       |
//            |     (1)               |
//            |          (2)          |
//            |                 (3)   |
//            +-----------+-----------+
//                        |
//                        v
//                +---------------+
//                | id, x, y      |
//                | id, x, y      |
//                | ...           |
//                +---------------+
//
//      A contact keeps its ID until release.
//

#pragma once

// Includes
#include <stdint.h>

class Touch {
public:
    // Active contacts in display pixels; IDs remain stable until release.
    // One active touch contact.
    struct Contact {
        uint32_t id; // The stable contact ID.
        int32_t x; // The horizontal position in pixels.
        int32_t y; // The vertical position in pixels.
    };

    // Destroy the touch.
    virtual ~Touch() = default;

    // Copies up to capacity active contacts; returns the number copied.
    // A null buffer or zero capacity copies no contacts.
    // Copy active contacts to the supplied array.
    virtual uint32_t get( Contact* contacts, uint32_t capacity ) const = 0;
};
