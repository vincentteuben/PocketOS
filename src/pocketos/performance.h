//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - performance
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// PocketOS performance benchmark contract
// ============================================================================
// One fixed manifest is shared by the on-device PERF app and the hosted
// performance target. Each call to run_next() executes one complete case, so
// embedded UIs can remain responsive between cases without using threads or
// dynamic benchmark metadata.
//
//   clock_us -> benchmark case -> fixed result table -> app / console report
//
// Rates count API calls, not pixels touched. Memory alloc/free cases time only
// the named allocator operation; cleanup/preparation happens outside the timed
// interval. The suite's only intentional heap use is the allocator benchmark.
// ============================================================================

using PocketOSPerformanceClock = uint32_t ( * )( void* user );

struct PocketOSPerformanceResult {
    const char* category = nullptr;
    const char* name = nullptr;
    uint32_t operations = 0;
    uint32_t elapsed_us = 0;
    float per_second = 0.0f;
};

class PocketOSPerformanceSuite {
public:
    static constexpr size_t MAX_RESULTS = 40;
    static constexpr size_t WORKSPACE_PIXELS = 64u * 64u;

    void reset();
    bool run_next( PocketOSPerformanceClock clock, void* user = nullptr );

    bool finished() const;
    size_t total_count() const;

    size_t result_count() const { return result_count_; }

    const PocketOSPerformanceResult* result( size_t index ) const;

private:
    PocketOSPerformanceResult results_[MAX_RESULTS] = {};
    uint16_t workspace_[WORKSPACE_PIXELS] = {};
    size_t next_case_ = 0;
    size_t result_count_ = 0;
};

// Produces the report row shared by serial/CONSOLE and the hosted target:
//       draw_pixel                     12345.678 / sec.
void pocket_os_performance_format( const PocketOSPerformanceResult& result, char* output, size_t capacity );
