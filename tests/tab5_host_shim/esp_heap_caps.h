//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - tab5 host shim - esp heap caps
//

#pragma once
// Host-only allocation shim. Tests lifecycle and rendering, not real PSRAM.
// Includes
#include <cstdlib>
#include <cstddef>
constexpr unsigned MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;

inline void* heap_caps_aligned_alloc( size_t alignment, size_t bytes, unsigned ) {
    return std::aligned_alloc( alignment, ( bytes + alignment - 1 ) / alignment * alignment );
}
