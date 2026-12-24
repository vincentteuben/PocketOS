//
//  ####  #####  ####  ###  #   # ####   #### #####
//  #   # #     #     #   # #   # #   # #     #
//  ####  ####   ###  #   # #   # ####  #     ####
//  #  #  #         # #   # #   # #  #  #     #
//  #   # ##### ####   ###   ###  #   #  #### #####
//
//  #   #  ###  #   #  ###   ###  ##### ####
//  ## ## #   # ##  # #   # #     #     #   #
//  # # # ##### # # # ##### # ### ####  ####
//  #   # #   # #  ## #   # #   # #     #  #
//  #   # #   # #   # #   #  #### ##### #   #
//
//  PocketOS - resource manager contract
//
//  Retrieve a resource descriptor by its ID.
//
//       Resource ID
//            |
//            v
//      +-----------------+
//      | ResourceManager |
//      +--------+--------+
//               |
//               v
//      +-----------------+        +-----------+
//      |    Resource     |------->|  Payload  |
//      +-----------------+        +-----------+
//
//      The manager owns the data. Borrow it, don't free it.
//

#pragma once

// Includes
#include "Resource.h"

class ResourceManager {
public:
    // Destroy the resource manager.
    virtual ~ResourceManager() = default;

    // Returns nullptr if the resource cannot be retrieved.
    // The manager owns the descriptor and payload.
    // Both remain valid and unchanged until the manager
    // is destroyed. Do not free them.
    // Retrieval may block. Callers must serialize retrieval
    // unless concurrent calls are explicitly supported.
    // Retrieve the resource with the requested ID.
    virtual const Resource* retrieve( uint32_t resource_id ) = 0;
};
