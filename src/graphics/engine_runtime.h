//
//   #### ####   ###  ####  #   # #####  ####  ####
//  #     #   # #   # #   # #   #   #   #     #
//  #  ## ####  ##### ####  #####   #   #      ###
//  #   # #  #  #   # #     #   #   #   #         #
//   #### #   # #   # #     #   # #####  #### ####
//
//  PocketOS - graphics - engine runtime
//

#pragma once
// Includes
#include <stddef.h>
#include <stdint.h>
#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
extern "C" void* malloc( size_t );
extern "C" void free( void* );
extern "C" void* calloc( size_t, size_t );
extern "C" void* realloc( void*, size_t );
extern "C" void qsort( void*, size_t, size_t, int ( * )( const void*, const void* ) );

static inline double fabs( double v ) {
    return __builtin_fabs( v );
}

static inline double floor( double v ) {
    return __builtin_floor( v );
}

static inline float ceilf( float v ) {
    return __builtin_ceilf( v );
}

static inline bool isfinite( float v ) {
    return __builtin_isfinite( v );
}

static inline float acosf( float v ) {
    return atan2f( __builtin_sqrtf( fmaxf( 0.f, 1.f - v * v ) ), v );
}
#else
#include <math.h>
#include <stdlib.h>
#include <string.h>
#endif
