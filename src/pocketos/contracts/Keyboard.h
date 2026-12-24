//
//  #   # ##### #   # ####   ###   ###  ####  ####
//  #  #  #      # #  #   # #   # #   # #   # #   #
//  ###   ####    #   ####  #   # ##### ####  #   #
//  #  #  #       #   #   # #   # #   # #  #  #   #
//  #   # #####   #   ####   ###  #   # #   # ####
//
//  PocketOS - keyboard contract
//
//  Read physical key state and queued key events.
//
//       +-----------------------------+
//       | Q W E R T Y U I O P         |
//       |  A S D F G H J K L          |
//       |   Z X C V B N M             |
//       |       [  SPACE  ]           |
//       +--------------+--------------+
//                      |
//         +------------+------------+
//         |                         |
//         v                         v
//      is_down()                  read()
//      key state             ordered events
//
//      A key is not necessarily a character.
//

#pragma once

// Includes
#include <stdint.h>

class Keyboard {
public:
    // USB HID keyboard usage IDs; independent of the active text layout.
    // One key press or release.
    struct Event {
        uint16_t key; // USB HID usage ID.
        bool pressed; // True for a press, false for a release.
    };

    // Destroy the keyboard.
    virtual ~Keyboard() = default;

    // Check whether the requested key is currently down.
    virtual bool is_down( uint16_t key ) const = 0;

    // The event queue consumes events in order. A false result means empty.
    // Consume the next event from the queue.
    virtual bool read( Event& event ) = 0;
};
