#include "pocketos/platform.h"

namespace {

constexpr int WIDTH = 368;
constexpr int HEIGHT = 448;
uint16_t FRAMEBUFFER[static_cast<size_t>(WIDTH) * HEIGHT] = {};
uint32_t NOW_MS = 0;

bool init(void*, PocketOSPlatformState* state) {
    if (!state) return false;
    state->video_ready = true;
    return true;
}

void update(void*, PocketOSPlatformState*) { ++NOW_MS; }
uint32_t millis(void*) { return NOW_MS; }
uint32_t micros(void*) { return NOW_MS * 1000u; }
void delay_ms(void*, uint32_t amount) { NOW_MS += amount; }
uint16_t* framebuffer(void*, size_t* capacity) {
    if (capacity) *capacity = static_cast<size_t>(WIDTH) * HEIGHT;
    return FRAMEBUFFER;
}
void blit(void*, int, int, int, int, const uint16_t*, int) {}

} // namespace

PocketOSPlatform pocket_os_platform_default() {
    PocketOSPlatform platform;
    platform.video_width = WIDTH;
    platform.video_height = HEIGHT;
    platform.init = init;
    platform.update = update;
    platform.millis = millis;
    platform.micros = micros;
    platform.delay_ms = delay_ms;
    platform.video_framebuffer = framebuffer;
    platform.video_blit_rgb565 = blit;
    return platform;
}
