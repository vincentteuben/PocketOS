#include "pocketos/freestanding_runtime.h"

// Clang 21 does not give main special linkage in freestanding mode.
extern "C" int main() {
    char formatted[48] = {};
    if (snprintf(formatted, sizeof(formatted), "%02d %.1f %s",
                 7, 3.25, "OK") != 9) return 1;
    if (strcmp(formatted, "07 3.3 OK") != 0) return 2;

    char overlap[] = "ABCDE";
    memmove(overlap + 1, overlap, 4);
    if (strcmp(overlap, "AABCD") != 0) return 3;

    if (static_cast<int>(sqrtf(81.0f) + 0.5f) != 9) return 4;
    if (fabsf(sinf(0.0f)) > 0.001f) return 5;
    if (roundf(-1.6f) != -2.0f) return 6;
    return 0;
}
