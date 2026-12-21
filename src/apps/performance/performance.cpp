#include "apps/app_support.h"
#include "apps/performance/runtime.h"
#include "pocketos/performance.h"

// ----------------------------------------------------------------------------
// PERF
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_PERF
namespace {
using namespace pocketos_app;

constexpr uint16_t PERF_ACCENT = 0x07E0;
struct PerfState {
    PocketOSPerformanceSuite suite;
    PocketOSListViewState list;
    bool reported=false;
};
static PerfState* perf_state(PocketOSAppContext& c) {
    return c.private_object<PerfState>();
}

static uint32_t perf_clock(void* user) {
    return static_cast<PocketOSAppContext*>(user)->micros();
}

static void perf_print(PocketOSAppContext& c,PerfState& state) {
    c.console_write("PocketOS performance results:");
    const char* category = nullptr;
    for (size_t index = 0; index < state.suite.result_count(); ++index) {
        const PocketOSPerformanceResult* result = state.suite.result(index);
        if (!result) continue;
        if (!category || strcmp(category, result->category) != 0) {
            category = result->category;
            char heading[32];
            snprintf(heading, sizeof(heading), "%s:", category);
            c.console_write(heading);
        }
        char line[80];
        pocket_os_performance_format(*result, line, sizeof(line));
        c.console_write(line);
    }
    char summary[40];
    snprintf(summary, sizeof(summary), "Benchmarks: %u / %u",
             static_cast<unsigned>(state.suite.result_count()),
             static_cast<unsigned>(state.suite.total_count()));
    c.console_write(summary);
    state.reported = true;
}

static void perf_reset(PocketOSAppContext& c) {
    auto* memory=perf_state(c);
    if(!memory) {c.console_write("PERF: memory unavailable");return;}
    auto& state=*memory;
    state.suite.reset();
    state.list = {};
    state.reported = false;
    c.invalidate();
}

static void perf_print_action(PocketOSAppContext& c) {
    if(auto* state=perf_state(c))perf_print(c,*state);
    else c.console_write("PERF: memory unavailable");
}

static PocketOSQuickAction PERF_Q[] = {
    {"RUN", "RUN BENCHMARKS", pocket_os_icon(PocketOSIcon::Performance),
     perf_reset},
    {"PRINT", "PRINT RESULTS", pocket_os_icon(PocketOSIcon::Log),
     perf_print_action}
};

static void perf_init(PocketOSAppContext& c) {
    perf_reset(c);
}

static void perf_update(PocketOSAppContext& c) {
    auto* memory=perf_state(c);
    if(!memory) {c.gui_page("PERF","MEMORY UNAVAILABLE");return;}
    auto& state=*memory;
    if (!state.suite.finished()) {
        state.suite.run_next(perf_clock, &c);
        c.invalidate();
    }
    if (state.suite.finished() && !state.reported) perf_print(c,state);

    char status[24];
    snprintf(status, sizeof(status), state.suite.finished()
             ? "COMPLETE %u / %u" : "RUNNING %u / %u",
             static_cast<unsigned>(state.suite.result_count()),
             static_cast<unsigned>(state.suite.total_count()));
    const int count = static_cast<int>(state.suite.result_count());
    auto view = c.gui_list_begin(state.list, "PERF", status, count, 70);
    for (int index = view.first; index <= view.last; ++index) {
        const PocketOSPerformanceResult* result = state.suite.result(
            static_cast<size_t>(index));
        if (!result) continue;
        char rate[24];
        snprintf(rate, sizeof(rate), "%.0f /s", result->per_second);
        c.gui_list_item(view, index, result->name, result->category, rate,
                        false);
    }
    c.gui_list_end(view, state.list);
}

static bool perf_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    auto* memory=perf_state(c);
    if(!memory)return false;
    auto& state=*memory;
    return c.gui_list_event(state.list, event,
                            static_cast<int>(state.suite.result_count()));
}

} // namespace

PocketOSApp pocket_os_performance_app() {
    return pocketos_app::make_descriptor("PERF", "On-target benchmark suite", pocket_os_app_icon("PERF"), perf_init,
     perf_update, nullptr, perf_event, PERF_Q, 2, nullptr, 0,
     PERF_ACCENT, false);
}
#endif
