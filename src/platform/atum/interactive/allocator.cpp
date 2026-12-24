//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - interactive - allocator
//

// Includes
#include <stddef.h>
#include <stdint.h>

// Single-threaded bounded guest heap. 16-byte alignment, first-fit contiguous
// spans; metadata is separate from application bytes. No host allocation.
namespace {
constexpr size_t Block = 16, Count = 4096;
alignas( 16 ) unsigned char heap[Block * Count];
uint16_t spans[Count];
constexpr uint16_t Tail = 0xffff;
}


extern "C" void* malloc( size_t n ) {
    if ( !n ) n = 1;
    if ( n > sizeof( heap ) ) return nullptr;

    const size_t need = ( n + Block - 1 ) / Block;
    size_t run = 0;

    for ( size_t i = 0; i < Count; ++i ) {
        run = spans[i] ? 0 : run + 1;
        if ( run == need ) {
            const size_t first = i + 1 - need;
            spans[first] = static_cast<uint16_t>( need );

            for ( size_t j = first + 1; j <= i; ++j )
                spans[j] = Tail;

            return heap + first * Block;
        }
    }

    return nullptr;
}

extern "C" void free( void* ptr ) {
    if ( !ptr ) return;

    const uintptr_t p = reinterpret_cast<uintptr_t>( ptr );
    const uintptr_t start = reinterpret_cast<uintptr_t>( heap );

    if ( p < start || p - start >= sizeof( heap ) || ( p - start ) % Block ) return;

    const size_t first = ( p - start ) / Block, n = spans[first];
    if ( !n || n == Tail || n > Count - first ) return;

    for ( size_t j = 0; j < n; ++j )
        spans[first + j] = 0;
}

extern "C" int pocket_heap_test() {
    void* a = malloc( 32 );
    void* b = malloc( 33 );

    if ( !a || !b || a == b || reinterpret_cast<uintptr_t>( a ) % Block ||
        reinterpret_cast<uintptr_t>( b ) % Block )
        return 0;

    free( a );

    void* c = malloc( 32 );
    if ( c != a ) return 0;
    free( b );
    free( c );

    void* all = malloc( sizeof( heap ) );
    if ( !all || malloc( 1 ) ) return 0;
    free( all );

    void* again = malloc( sizeof( heap ) );
    if ( again != all ) return 0;
    free( again );
    return 1;
}

// Bounded libc subset used by the native KEHMRA path kernel.
extern "C" void* memcpy( void*, const void*, size_t );
extern "C" void* memset( void*, int, size_t );

extern "C" void* calloc( size_t n, size_t size ) {
    if ( size && n > SIZE_MAX / size ) return nullptr;

    void* p = malloc( n * size );
    if ( p ) memset( p, 0, n * size );
    return p;
}

extern "C" void* realloc( void* p, size_t n ) {
    if ( !p ) return malloc( n );

    if ( !n ) {
        free( p );
        return nullptr;
    }

    const uintptr_t address = reinterpret_cast<uintptr_t>( p );
    const uintptr_t start = reinterpret_cast<uintptr_t>( heap );

    if ( address < start || address - start >= sizeof( heap ) || ( address - start ) % Block ) return nullptr;

    size_t old = spans[( address - start ) / Block];
    if ( !old || old == Tail || old > Count ) return nullptr;
    if ( n <= old * Block ) return p;

    void* next = malloc( n );
    if ( !next ) return nullptr;
    memcpy( next, p, old * Block );
    free( p );
    return next;
}

extern "C" void qsort( void* data, size_t n, size_t width, int ( *cmp )( const void*, const void* ) ) {
    // In-place nonrecursive heap sort, bounded O(n log n), no scratch allocation.
    if ( !data || !width || n < 2 || n > SIZE_MAX / width ) return;

    auto* a = static_cast<unsigned char*>( data );
    auto swap = [&]( size_t x, size_t y ) {
        for ( size_t i = 0; i < width; ++i ) {
            unsigned char t = a[x * width + i];
            a[x * width + i] = a[y * width + i];
            a[y * width + i] = t;
        }
    };
    auto sift = [&]( size_t root, size_t end ) {
        while ( root < end / 2 ) {
            size_t child = root * 2 + 1;
            if ( child + 1 < end && cmp( a + child * width, a + ( child + 1 ) * width ) < 0 ) ++child;
            if ( cmp( a + root * width, a + child * width ) >= 0 ) return;
            swap( root, child );
            root = child;
        }
    };

    for ( size_t i = n / 2; i > 0; --i )
        sift( i - 1, n );

    for ( size_t i = n; i > 1; --i ) {
        swap( 0, i - 1 );
        sift( 0, i - 1 );
    }
}
