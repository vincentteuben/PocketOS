//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - freestanding runtime
//

#pragma once

// Declarations for the small C/runtime surface supplied by freestanding
// targets. Hosted builds use their normal system headers instead.

// Includes
#include <stdarg.h>
#include <stddef.h>

extern "C" {
void* memset( void* destination, int value, size_t count );
void* memcpy( void* destination, const void* source, size_t count );
void* memmove( void* destination, const void* source, size_t count );
size_t strlen( const char* text );
int strcmp( const char* left, const char* right );
char* strncat( char* destination, const char* source, size_t count );
int snprintf( char* buffer, size_t capacity, const char* format, ... );
int vsnprintf( char* buffer, size_t capacity, const char* format, va_list arguments );
int abs( int value );
float fabsf( float value );
float fminf( float left, float right );
float fmaxf( float left, float right );
float roundf( float value );
float floorf( float value );
float atan2f( float y, float x );
float sqrtf( float value );
float sinf( float value );
float cosf( float value );
float powf( float base, float exponent );
float expf( float value );
float logf( float value );
float log10f( float value );
float tanf( float value );
float fmodf( float numerator, float denominator );
double fmod( double numerator, double denominator );
}
