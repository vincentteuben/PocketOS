#include "test.h"
#include "fixture.h"
#include "pocketos/performance.h"

namespace {

uint32_t PERFORMANCE_CLOCK = 0;

uint32_t benchmark_clock(void*) {
    PERFORMANCE_CLOCK += 2500;
    return PERFORMANCE_CLOCK;
}

bool performance_output_has(const PocketOS& os, const char* expected) {
    for (size_t index = 0; index < pocket_os_repl_output_count(os); ++index) {
        const char* line = pocket_os_repl_output_line(os, index);
        if (line && strstr(line, expected)) return true;
    }
    return false;
}

} // namespace

TEST(PerformanceSuite_ProfilesCompleteManifestAndFormatsRates) {
    static PocketOSPerformanceSuite suite;
    PERFORMANCE_CLOCK = 0;
    suite.reset();
    EXPECT_EQ(suite.total_count(), static_cast<size_t>(31));
    while (suite.run_next(benchmark_clock)) {}

    EXPECT_TRUE(suite.finished());
    EXPECT_EQ(suite.result_count(), suite.total_count());
    EXPECT_STREQ(suite.result(0)->category, "Memory");
    EXPECT_STREQ(suite.result(0)->name, "alloc");
    EXPECT_STREQ(suite.result(1)->name, "free");
    EXPECT_STREQ(suite.result(12)->name, "draw_pixel");
    EXPECT_STREQ(suite.result(13)->name, "draw_line");
    for (size_t index = 0; index < suite.result_count(); ++index) {
        const PocketOSPerformanceResult* result = suite.result(index);
        EXPECT_TRUE(result != nullptr);
        EXPECT_TRUE(result->operations > 0);
        EXPECT_TRUE(result->elapsed_us > 0);
        EXPECT_TRUE(result->per_second > 0.0f);
    }

    char line[80];
    pocket_os_performance_format(*suite.result(12), line, sizeof(line));
    EXPECT_TRUE(strstr(line, "draw_pixel") != nullptr);
    EXPECT_TRUE(strstr(line, "/ sec.") != nullptr);
}

TEST(PerformanceApp_RunsOnTargetAndPrintsCompletedReport) {
    TestPlatformState platform;
    auto os = make_os(platform);
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "PERF"));
    PocketOSApp& app = os->state_->apps[os->state_->current_app];
    EXPECT_STREQ(app.id, "PERF");
    EXPECT_EQ(app.quick_action_count, 2);
    PocketOSAppContext context(os.get(), app.id);

    for (int index = 0; index < 31; ++index) {
        platform.us += 100;
        os->state_->graphics.begin_frame();
        app.update(context);
    }

    EXPECT_TRUE(performance_output_has(*os, "PocketOS performance results:"));
    EXPECT_TRUE(performance_output_has(*os, "Memory:"));
    EXPECT_TRUE(performance_output_has(*os, "Gfx:"));
    EXPECT_TRUE(performance_output_has(*os, "draw_pixel"));
    EXPECT_TRUE(performance_output_has(*os, "Benchmarks: 31 / 31"));
}
