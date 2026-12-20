#include "pocketos/performance.h"

#include <chrono>
#include <stdio.h>
#include <string.h>

namespace {

uint32_t clock_us(void*) {
    using Clock = std::chrono::steady_clock;
    static const Clock::time_point started = Clock::now();
    return static_cast<uint32_t>(std::chrono::duration_cast<
        std::chrono::microseconds>(Clock::now() - started).count());
}

} // namespace

int main() {
    PocketOSPerformanceSuite suite;
    suite.reset();
    while (suite.run_next(clock_us)) {}

    printf("PocketOS performance results\n");
    const char* category = nullptr;
    for (size_t index = 0; index < suite.result_count(); ++index) {
        const PocketOSPerformanceResult* result = suite.result(index);
        if (!result) continue;
        if (!category || strcmp(category, result->category) != 0) {
            category = result->category;
            printf("\n%s:\n", category);
        }
        char line[80];
        pocket_os_performance_format(*result, line, sizeof(line));
        printf("%s\n", line);
    }
    printf("\nBenchmarks: %zu\n", suite.result_count());
    return suite.finished() && suite.result_count() == suite.total_count()
        ? 0 : 1;
}
