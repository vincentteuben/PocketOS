//
//  ####  ##### ####  #####  ###  ####  #   #  ###  #   #  #### #####
//  #   # #     #   # #     #   # #   # ## ## #   # ##  # #     #
//  ####  ####  ####  ####  #   # ####  # # # ##### # # # #     ####
//  #     #     #  #  #     #   # #  #  #   # #   # #  ## #     #
//  #     ##### #   # #      ###  #   # #   # #   # #   #  #### #####
//
//  PocketOS - performance
//

// Includes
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
static PocketOSPerformanceSuite PERF_SUITE;
static PocketOSListViewState PERF_LIST;
static bool PERF_REPORTED = false;

static uint32_t perf_clock( void* user ) {
    return static_cast<PocketOSAppContext*>( user )->micros();
}

static void perf_print( PocketOSAppContext& c ) {
    c.console_write( "PocketOS performance results:" );

    const char* category = nullptr;

    for ( size_t index = 0; index < PERF_SUITE.result_count(); ++index ) {
        const PocketOSPerformanceResult* result = PERF_SUITE.result( index );
        if ( !result ) continue;

        if ( !category || strcmp( category, result->category ) != 0 ) {
            category = result->category;

            char heading[32];
            snprintf( heading, sizeof( heading ), "%s:", category );
            c.console_write( heading );
        }

        char line[80];
        pocket_os_performance_format( *result, line, sizeof( line ) );
        c.console_write( line );
    }

    char summary[40];
    snprintf( summary, sizeof( summary ), "Benchmarks: %u / %u",
        static_cast<unsigned>( PERF_SUITE.result_count() ),
        static_cast<unsigned>( PERF_SUITE.total_count() ) );
    c.console_write( summary );
    PERF_REPORTED = true;
}

static void perf_reset( PocketOSAppContext& c ) {
    PERF_SUITE.reset();
    PERF_LIST = {};
    PERF_REPORTED = false;
    c.invalidate();
}

static void perf_print_action( PocketOSAppContext& c ) {
    perf_print( c );
}

static PocketOSQuickAction PERF_Q[] = {
    { "RUN", "RUN BENCHMARKS", pocket_os_icon( PocketOSIcon::Performance ), perf_reset },
    { "PRINT", "PRINT RESULTS", pocket_os_icon( PocketOSIcon::Log ), perf_print_action } };

static void perf_init( PocketOSAppContext& c ) {
    perf_reset( c );
}

static void perf_update( PocketOSAppContext& c ) {
    if ( !PERF_SUITE.finished() ) {
        PERF_SUITE.run_next( perf_clock, &c );
        c.invalidate();
    }

    if ( PERF_SUITE.finished() && !PERF_REPORTED ) perf_print( c );

    char status[24];
    snprintf( status, sizeof( status ), PERF_SUITE.finished() ? "COMPLETE %u / %u" : "RUNNING %u / %u",
        static_cast<unsigned>( PERF_SUITE.result_count() ),
        static_cast<unsigned>( PERF_SUITE.total_count() ) );

    const int count = static_cast<int>( PERF_SUITE.result_count() );
    auto view = c.gui_list_begin( PERF_LIST, "PERF", status, count, 70 );

    for ( int index = view.first; index <= view.last; ++index ) {
        const PocketOSPerformanceResult* result = PERF_SUITE.result( static_cast<size_t>( index ) );
        if ( !result ) continue;

        char rate[24];
        snprintf( rate, sizeof( rate ), "%.0f /s", result->per_second );
        c.gui_list_item( view, index, result->name, result->category, rate, false );
    }

    c.gui_list_end( view, PERF_LIST );
}

static bool perf_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    return c.gui_list_event( PERF_LIST, event, static_cast<int>( PERF_SUITE.result_count() ) );
}

} // namespace


PocketOSApp pocket_os_performance_app() {
    return pocketos_app::make_descriptor( "PERF", "On-target benchmark suite", pocket_os_app_icon( "PERF" ),
        perf_init, perf_update, nullptr, perf_event, PERF_Q, 2, nullptr, 0, PERF_ACCENT, false );
}
#endif
