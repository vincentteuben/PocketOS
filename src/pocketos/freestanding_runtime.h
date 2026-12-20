#pragma once

// Declarations for the small C/runtime surface supplied by freestanding
// targets. Hosted builds use their normal system headers instead.

#include <stdarg.h>
#include <stddef.h>

extern "C" {
void* memset(void* destination, int value, size_t count);
void* memcpy(void* destination, const void* source, size_t count);
void* memmove(void* destination, const void* source, size_t count);
size_t strlen(const char* text);
int strcmp(const char* left, const char* right);
char* strncat(char* destination, const char* source, size_t count);
int snprintf(char* buffer, size_t capacity, const char* format, ...);
int vsnprintf(char* buffer, size_t capacity, const char* format,
              va_list arguments);
int abs(int value);
float fabsf(float value);
float fminf(float left, float right);
float fmaxf(float left, float right);
float roundf(float value);
float sqrtf(float value);
float sinf(float value);
float cosf(float value);
}
