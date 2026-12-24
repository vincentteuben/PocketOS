//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - performance
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/performance.h"

#if defined( POCKET_OS_FREESTANDING )
extern "C" void* malloc( size_t );
extern "C" void free( void* );
#else
#include <stdlib.h>
#endif

namespace {

enum BenchmarkCase : uint8_t {
    MemoryAlloc,
    MemoryFree,
    MemoryCopy,
    MemorySet,
    CoreRGB565,
    CoreMix565,
    CoreRegistryHash,
    CoreRegistrySet,
    CoreRegistryGet,
    GfxAttach,
    GfxBeginFrame,
    GfxClear,
    GfxPixel,
    GfxLine,
    GfxRect,
    GfxFillRect,
    GfxRoundRect,
    GfxFillRoundRect,
    GfxCircle,
    GfxFillCircle,
    GfxTriangle,
    GfxFillTriangle,
    GfxTextSmall,
    GfxTextNormal,
    GfxTextBig,
    GfxTextWidth,
    GfxTextHeight,
    GfxIcon1Bpp,
    GfxImageRGB565,
    GfxImageScaled,
    GfxFadeTo,
    BenchmarkCaseCount
};

struct Descriptor {
    const char* category;
    const char* name;
    uint32_t operations;
};

constexpr Descriptor DESCRIPTORS[] = {
    { "Memory", "alloc", 2048 },
    { "Memory", "free", 2048 },
    { "Memory", "memcpy_256b", 12000 },
    { "Memory", "memset_256b", 12000 },
    { "Core", "rgb565", 100000 },
    { "Core", "mix565", 100000 },
    { "Core", "registry_hash", 50000 },
    { "Core", "registry_set", 8000 },
    { "Core", "registry_get", 12000 },
    { "Gfx", "attach", 50000 },
    { "Gfx", "begin_frame", 100000 },
    { "Gfx", "clear", 500 },
    { "Gfx", "draw_pixel", 100000 },
    { "Gfx", "draw_line", 4000 },
    { "Gfx", "draw_rect", 3000 },
    { "Gfx", "fill_rect", 1500 },
    { "Gfx", "draw_round_rect", 400 },
    { "Gfx", "fill_round_rect", 500 },
    { "Gfx", "draw_circle", 2000 },
    { "Gfx", "fill_circle", 500 },
    { "Gfx", "draw_triangle", 2000 },
    { "Gfx", "fill_triangle", 500 },
    { "Gfx", "draw_text_small", 160 },
    { "Gfx", "draw_text_normal", 80 },
    { "Gfx", "draw_text_big", 40 },
    { "Gfx", "text_width", 12000 },
    { "Gfx", "text_height", 50000 },
    { "Gfx", "draw_icon_1bpp", 800 },
    { "Gfx", "draw_image_rgb565", 200 },
    { "Gfx", "draw_image_scaled", 300 },
    { "Gfx", "fade_to", 300 },
};

static_assert( sizeof( DESCRIPTORS ) / sizeof( DESCRIPTORS[0] ) == BenchmarkCaseCount,
    "performance descriptor mismatch" );

volatile uint32_t BENCHMARK_SINK = 0;
pocketos::FixedRegistry<32> BENCHMARK_REGISTRY;

uint32_t elapsed( uint32_t start, uint32_t end ) {
    const uint32_t duration = end - start;
    return duration ? duration : 1;
}

template <typename Operation>
uint32_t run_timed( PocketOSPerformanceClock clock, void* user, uint32_t operations, Operation operation ) {
    const uint32_t start = clock( user );

    for ( uint32_t index = 0; index < operations; ++index )
        operation( index );

    return elapsed( start, clock( user ) );
}

PocketOSValue integer_value( int value ) {
    PocketOSValue result;
    result.type = PocketOSValueType::Int;
    result.i = value;
    return result;
}

void prepare_registry() {
    BENCHMARK_REGISTRY = pocketos::FixedRegistry<32>();

    static const char* PATHS[] = { "/BENCH/item0", "/BENCH/item1", "/BENCH/item2", "/BENCH/item3",
        "/BENCH/item4", "/BENCH/item5", "/BENCH/item6", "/BENCH/item7" };

    for ( int index = 0; index < 8; ++index ) {
        BENCHMARK_REGISTRY.set( PATHS[index], integer_value( index ), 0 );
    }
}

uint32_t run_alloc( PocketOSPerformanceClock clock, void* user, uint32_t requested, uint32_t& completed ) {
    constexpr uint32_t BATCH = 128;
    void* pointers[BATCH] = {};
    uint32_t duration = 0;
    uint32_t attempted = 0;

    completed = 0;

    while ( attempted < requested ) {
        const uint32_t count = requested - attempted < BATCH ? requested - attempted : BATCH;
        const uint32_t start = clock( user );

        for ( uint32_t index = 0; index < count; ++index ) {
            pointers[index] = malloc( 32 );
        }

        duration += elapsed( start, clock( user ) );

        for ( uint32_t index = 0; index < count; ++index ) {
            if ( pointers[index] ) ++completed;
            free( pointers[index] );
            pointers[index] = nullptr;
        }

        attempted += count;
    }

    return duration ? duration : 1;
}

uint32_t run_free( PocketOSPerformanceClock clock, void* user, uint32_t requested, uint32_t& completed ) {
    constexpr uint32_t BATCH = 128;
    void* pointers[BATCH] = {};
    uint32_t duration = 0;

    completed = 0;

    while ( completed < requested ) {
        const uint32_t count = requested - completed < BATCH ? requested - completed : BATCH;
        uint32_t allocated = 0;

        for ( ; allocated < count; ++allocated ) {
            pointers[allocated] = malloc( 32 );
            if ( !pointers[allocated] ) break;
        }

        const uint32_t start = clock( user );

        for ( uint32_t index = 0; index < allocated; ++index ) {
            free( pointers[index] );
            pointers[index] = nullptr;
        }

        duration += elapsed( start, clock( user ) );
        completed += allocated;
        if ( allocated < count ) break;
    }

    return duration ? duration : 1;
}

} // namespace


void PocketOSPerformanceSuite::reset() {
    for ( PocketOSPerformanceResult& result : results_ )
        result = {};

    memset( workspace_, 0, sizeof( workspace_ ) );
    next_case_ = 0;
    result_count_ = 0;
    prepare_registry();
}

bool PocketOSPerformanceSuite::finished() const {
    return next_case_ >= static_cast<size_t>( BenchmarkCaseCount );
}

size_t PocketOSPerformanceSuite::total_count() const {
    return static_cast<size_t>( BenchmarkCaseCount );
}

const PocketOSPerformanceResult* PocketOSPerformanceSuite::result( size_t index ) const {
    return index < result_count_ ? &results_[index] : nullptr;
}

bool PocketOSPerformanceSuite::run_next( PocketOSPerformanceClock clock, void* user ) {
    if ( !clock || finished() || result_count_ >= MAX_RESULTS ) return false;

    const BenchmarkCase benchmark = static_cast<BenchmarkCase>( next_case_ );
    const Descriptor& descriptor = DESCRIPTORS[next_case_];
    pocketos::Graphics graphics;

    graphics.attach( workspace_, WORKSPACE_PIXELS, 64, 64 );
    graphics.clear( 0x0000 );

    uint32_t operations = descriptor.operations;
    uint32_t duration = 1;
    uint32_t total_operations = 0;
    uint32_t total_duration = 0;
    uint16_t rounds = 0;
    static uint8_t source[256] = {};
    static const char* PATHS[] = { "/BENCH/item0", "/BENCH/item1", "/BENCH/item2", "/BENCH/item3",
        "/BENCH/item4", "/BENCH/item5", "/BENCH/item6", "/BENCH/item7" };

    do {
        operations = descriptor.operations;
        duration = 1;

        switch ( benchmark ) {
        case MemoryAlloc:
            duration = run_alloc( clock, user, operations, operations );
            break;
        case MemoryFree:
            duration = run_free( clock, user, operations, operations );
            break;
        case MemoryCopy:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                source[index & 255u] = static_cast<uint8_t>( index );
                memcpy( workspace_, source, sizeof( source ) );
                BENCHMARK_SINK ^= workspace_[index & 127u];
            } );
            break;
        case MemorySet:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                memset( workspace_, static_cast<int>( index ), sizeof( source ) );
                BENCHMARK_SINK ^= workspace_[index & 127u];
            } );
            break;
        case CoreRGB565:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                BENCHMARK_SINK ^= pocketos::rgb565( static_cast<uint8_t>( index ),
                    static_cast<uint8_t>( index >> 3 ), static_cast<uint8_t>( index >> 7 ) );
            } );
            break;
        case CoreMix565:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                BENCHMARK_SINK ^= pocketos::mix565( static_cast<uint16_t>( index ),
                    static_cast<uint16_t>( ~index ), static_cast<uint8_t>( index ) );
            } );
            break;
        case CoreRegistryHash:
            duration = run_timed( clock, user, operations,
                [&]( uint32_t index ) { BENCHMARK_SINK ^= pocketos::registry_hash( PATHS[index & 7u] ); } );
            break;
        case CoreRegistrySet:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                BENCHMARK_REGISTRY.set(
                    PATHS[index & 7u], integer_value( static_cast<int>( index ) ), index );
            } );
            break;
        case CoreRegistryGet:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                PocketOSValue value;
                if ( BENCHMARK_REGISTRY.get( PATHS[index & 7u], value ) )
                    BENCHMARK_SINK ^= static_cast<uint32_t>( value.i );
            } );
            break;
        case GfxAttach:
            duration = run_timed( clock, user, operations,
                [&]( uint32_t ) { graphics.attach( workspace_, WORKSPACE_PIXELS, 64, 64 ); } );
            break;
        case GfxBeginFrame:
            duration = run_timed( clock, user, operations, [&]( uint32_t ) { graphics.begin_frame(); } );
            break;
        case GfxClear:
            duration = run_timed( clock, user, operations,
                [&]( uint32_t index ) { graphics.clear( static_cast<uint16_t>( index ) ); } );
            break;
        case GfxPixel:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.pixel( index & 63u, ( index >> 6 ) & 63u, static_cast<uint16_t>( index ) );
            } );
            break;
        case GfxLine:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.line( 0, index & 63u, 63, ( index * 7u ) & 63u, 0xFFFF );
            } );
            break;
        case GfxRect:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.rect( index & 15u, ( index >> 4 ) & 15u, 40, 32, 0xFFFF );
            } );
            break;
        case GfxFillRect:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.fill_rect(
                    index & 15u, ( index >> 4 ) & 15u, 40, 32, static_cast<uint16_t>( index ) );
            } );
            break;
        case GfxRoundRect:
        case GfxFillRoundRect:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.round_rect(
                    6, 7, 52, 48, 9, static_cast<uint16_t>( index ), benchmark == GfxFillRoundRect );
            } );
            break;
        case GfxCircle:
            duration = run_timed( clock, user, operations,
                [&]( uint32_t index ) { graphics.circle( 32, 32, 24, static_cast<uint16_t>( index ) ); } );
            break;
        case GfxFillCircle:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.fill_circle( 32, 32, 24, static_cast<uint16_t>( index ) );
            } );
            break;
        case GfxTriangle:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.triangle( 3, 58, 32, 4, 60, 58, static_cast<uint16_t>( index ) );
            } );
            break;
        case GfxFillTriangle:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                graphics.fill_triangle( 3, 58, 32, 4, 60, 58, static_cast<uint16_t>( index ) );
            } );
            break;
        case GfxTextSmall:
        case GfxTextNormal:
        case GfxTextBig: {
            const PocketOSTextSize size = benchmark == GfxTextSmall
                ? PocketOSTextSize::Small
                : ( benchmark == GfxTextNormal ? PocketOSTextSize::Normal : PocketOSTextSize::Big );
            duration = run_timed( clock, user, operations,
                [&]( uint32_t ) { graphics.text( 0, 0, size, 0xFFFF, "PocketOS" ); } );
            break;
        }
        case GfxTextWidth:
            duration = run_timed( clock, user, operations, [&]( uint32_t ) {
                BENCHMARK_SINK ^=
                    static_cast<uint32_t>( graphics.text_width( "PocketOS", PocketOSTextSize::Normal ) );
            } );
            break;
        case GfxTextHeight:
            duration = run_timed( clock, user, operations, [&]( uint32_t index ) {
                BENCHMARK_SINK ^= static_cast<uint32_t>(
                    graphics.text_height( static_cast<PocketOSTextSize>( index % 3u ) ) );
            } );
            break;
        case GfxIcon1Bpp:
            duration = run_timed( clock, user, operations, [&]( uint32_t ) {
                graphics.image( pocket_os_icon( PocketOSIcon::Performance ), 16, 16, 1, 0xFFFF );
            } );
            break;
        case GfxImageRGB565:
            duration = run_timed( clock, user, operations,
                [&]( uint32_t ) { graphics.image( pocket_os_crown_image(), 0, 0, 1, 0xFFFF ); } );
            break;
        case GfxImageScaled:
            duration = run_timed( clock, user, operations,
                [&]( uint32_t ) { graphics.image_scaled( pocket_os_crown_image(), 8, 8, 48, 48, 0xFFFF ); } );
            break;
        case GfxFadeTo:
            duration = run_timed( clock, user, operations,
                [&]( uint32_t index ) { graphics.fade_to( static_cast<uint16_t>( index ), 32 ); } );
            break;
        case BenchmarkCaseCount:
            return false;
        }

        total_operations += operations;
        total_duration += duration;
        ++rounds;
        // Hosted cases get a stable multi-millisecond sample. A non-advancing
        // test clock returns one microsecond and deliberately skips calibration.
    } while ( duration > 1 && total_duration < 2000 && rounds < 128 );

    operations = total_operations;
    duration = total_duration ? total_duration : 1;

    PocketOSPerformanceResult& result = results_[result_count_++];
    result.category = descriptor.category;
    result.name = descriptor.name;
    result.operations = operations;
    result.elapsed_us = duration;
    result.per_second = operations ? operations * 1000000.0f / static_cast<float>( duration ) : 0.0f;
    ++next_case_;
    BENCHMARK_SINK ^= workspace_[next_case_ & ( WORKSPACE_PIXELS - 1u )];
    return true;
}

void pocket_os_performance_format( const PocketOSPerformanceResult& result, char* output, size_t capacity ) {
    if ( !output || !capacity ) return;
    snprintf(
        output, capacity, "      %-28s %12.3f / sec.", result.name ? result.name : "-", result.per_second );
}
