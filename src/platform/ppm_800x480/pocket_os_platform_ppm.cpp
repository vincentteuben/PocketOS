#include "pocketos/platform.h"

#include <stdio.h>

namespace {

constexpr int WIDTH = 800;
constexpr int HEIGHT = 480;
constexpr uint32_t CAPTURE_MS = 1400;
uint16_t FRAMEBUFFER[static_cast<size_t>(WIDTH) * HEIGHT] = {};
uint32_t NOW_MS = 0;

bool init(void*, PocketOSPlatformState* state) {
    if (!state) return false;
    state->video_ready = true;
    return true;
}

void update(void*, PocketOSPlatformState*) {
    NOW_MS += 20;
}

uint32_t millis(void*) { return NOW_MS; }
uint32_t micros(void*) { return NOW_MS * 1000u; }
void delay_ms(void*, uint32_t milliseconds) { NOW_MS += milliseconds; }

uint16_t* framebuffer(void*, size_t* capacity) {
    if (capacity) *capacity = static_cast<size_t>(WIDTH) * HEIGHT;
    return FRAMEBUFFER;
}

void blit(void*, int, int, int, int, const uint16_t*, int) {}

bool should_quit(void*) { return NOW_MS >= CAPTURE_MS; }

void shutdown(void*) {
    FILE* file = fopen("build/screenshot.ppm", "wb");
    if (!file) {
        fprintf(stderr, "Unable to write build/screenshot.ppm\n");
        return;
    }
    fprintf(file, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
    for (uint16_t pixel : FRAMEBUFFER) {
        const unsigned r5 = (pixel >> 11) & 0x1Fu;
        const unsigned g6 = (pixel >> 5) & 0x3Fu;
        const unsigned b5 = pixel & 0x1Fu;
        const unsigned char rgb[3] = {
            static_cast<unsigned char>((r5 << 3) | (r5 >> 2)),
            static_cast<unsigned char>((g6 << 2) | (g6 >> 4)),
            static_cast<unsigned char>((b5 << 3) | (b5 >> 2))
        };
        fwrite(rgb, sizeof(rgb), 1, file);
    }
    fclose(file);
}

} // namespace

PocketOSPlatform pocket_os_platform_default() {
    PocketOSPlatform platform;
    platform.video_width = WIDTH;
    platform.video_height = HEIGHT;
    platform.init = init;
    platform.shutdown = shutdown;
    platform.update = update;
    platform.millis = millis;
    platform.micros = micros;
    platform.delay_ms = delay_ms;
    platform.video_framebuffer = framebuffer;
    platform.video_blit_rgb565 = blit;
    platform.should_quit = should_quit;
    return platform;
}
