#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr size_t POCKETOS_MAX_BUTTONS = 32;

// ============================================================================
// PocketOS platform ABI
// ============================================================================
// The platform layer owns hardware and memory backing for the framebuffer.
// It does *not* own drawing primitives. Video is deliberately just a blitter:
// PocketOS Core renders RGB565 pixels; the platform moves those pixels to the
// physical display as efficiently as the target allows. IMU values use g for
// acceleration and degrees/second for angular velocity on every platform.
// ============================================================================

enum class PocketOSPixelFormat : uint8_t {
    None = 0,
    Mono1 = 1,
    Gray2 = 2,
    RGB565 = 16,
    RGB888 = 24
};

struct PocketOSPlatformState {
    bool video_ready = false;
    bool touch_ready = false;
    bool buttons_ready = false;
    bool imu_ready = false;
    bool rtc_ready = false;
    bool power_ready = false;
    bool storage_ready = false;
    bool audio_ready = false;
    bool network_ready = false;
    bool serial_ready = false;

    bool touching = false;
    uint16_t touch_x = 0;
    uint16_t touch_y = 0;
    uint32_t button_left_count = 0;
    uint32_t button_right_count = 0;
    uint32_t button_press_count[POCKETOS_MAX_BUTTONS] = {};

    float accel_x = 0.0f;
    float accel_y = 0.0f;
    float accel_z = 1.0f;
    float gyro_x = 0.0f;
    float gyro_y = 0.0f;
    float gyro_z = 0.0f;

    int rtc_hour = 0;
    int rtc_minute = 0;
    int rtc_second = 0;

    bool charging = false;
    bool usb_power = false;
    int battery_mv = 0;
    int battery_percent = 0;
    uint32_t storage_mb = 0;
    float microphone_level = 0.0f;

    bool wifi_scanning = false;
    int wifi_count = 0;
    int wifi_rssi = 0;
    char wifi_ssid[32] = "-";

    // Video telemetry published by the platform blitter.
    uint32_t video_blit_us = 0;
    uint32_t video_bytes_last = 0;
    uint16_t video_regions_last = 0;

    // Transient REPL input produced by the platform during update(). Core
    // consumes and clears these fields once per loop. Text is UTF-8 transport;
    // the current system font renders its supported byte range.
    char repl_text[96] = {};
    uint8_t repl_text_length = 0;
    uint8_t repl_backspace_count = 0;
    uint8_t repl_submit_count = 0;
    int8_t repl_history_delta = 0;
    bool text_input_focus = false;

    uint32_t cpu_mhz = 0;
    uint8_t cpu_cores = 1;
    float cpu_load_percent = 0.0f;
};

struct PocketOSPlatform {
    void* user = nullptr;
    uint16_t video_width = 368;
    uint16_t video_height = 448;
    PocketOSPixelFormat video_format = PocketOSPixelFormat::RGB565;
    uint8_t button_count = 2;

    bool (*init)(void* user, PocketOSPlatformState* state) = nullptr;
    void (*shutdown)(void* user) = nullptr;
    void (*update)(void* user, PocketOSPlatformState* state) = nullptr;
    uint32_t (*millis)(void* user) = nullptr;
    uint32_t (*micros)(void* user) = nullptr;
    void (*delay_ms)(void* user, uint32_t ms) = nullptr;

    // Core always renders RGB565. The platform converts each blit to the
    // declared native format when the physical display is 1BPP, 2BPP or RGB888.
    uint16_t* (*video_framebuffer)(void* user, size_t* pixel_capacity) = nullptr;
    void (*video_blit_rgb565)(void* user,
                              int x, int y, int w, int h,
                              const uint16_t* pixels,
                              int stride_pixels) = nullptr;
    void (*video_brightness)(void* user, int percent) = nullptr;
    void (*video_orientation)(void* user, int degrees) = nullptr;

    // Optional auxiliary display used by hosted targets for the kernel REPL.
    // Core renders this framebuffer with the same graphics/font engine as the
    // device display. A platform only allocates and presents the RGB565 pixels.
    uint16_t repl_width = 0;
    uint16_t repl_height = 0;
    uint16_t* (*repl_framebuffer)(void* user,
                                  size_t* pixel_capacity) = nullptr;
    void (*repl_blit_rgb565)(void* user,
                             const uint16_t* pixels,
                             int width, int height) = nullptr;
    void (*repl_write)(void* user, const char* text) = nullptr;
    void (*virtual_keyboard)(void* user, bool visible) = nullptr;

    void (*audio_tone)(void* user, int hz, int duration_ms) = nullptr;
    void (*audio_volume)(void* user, int percent) = nullptr;
    void (*network_scan)(void* user) = nullptr;
    // Synchronous, bounded REST primitive. Implementations return the HTTP
    // status (or a negative transport error) and always NUL-terminate output.
    int (*network_http)(void* user,const char* method,const char* url,
                        const char* body,char* output,size_t capacity) = nullptr;
    bool (*storage_read)(void* user,const char* path,void* output,
                         size_t capacity,size_t* size) = nullptr;
    bool (*storage_write)(void* user,const char* path,const void* data,
                          size_t size) = nullptr;
    void (*serial_write)(void* user, const char* text) = nullptr;
    void (*restart)(void* user) = nullptr;

    // Process-lifecycle hint for hosted targets. Embedded targets leave this
    // null and keep running forever.
    bool (*should_quit)(void* user) = nullptr;
};

PocketOSPlatform pocket_os_platform_default();
PocketOSPlatform pocket_os_platform_null();

#if defined(POCKET_OS_PLATFORM_GTEST)
struct PocketOSGTestHooks {
    void* user = nullptr;
    uint32_t (*millis)(void*) = nullptr;
    uint32_t (*micros)(void*) = nullptr;
    void (*on_update)(void*, PocketOSPlatformState*) = nullptr;
    void (*on_blit)(void*, int x, int y, int w, int h,
                    const uint16_t* pixels, int stride) = nullptr;
    void (*on_serial)(void*, const char*) = nullptr;
    void (*on_tone)(void*, int hz, int duration_ms) = nullptr;
    void (*on_volume)(void*, int percent) = nullptr;
    void (*on_brightness)(void*, int percent) = nullptr;
    void (*on_orientation)(void*, int degrees) = nullptr;
    void (*on_repl_blit)(void*, const uint16_t* pixels,
                         int width, int height) = nullptr;
    void (*on_repl_write)(void*, const char*) = nullptr;
    void (*on_network_scan)(void*) = nullptr;
    void (*on_restart)(void*) = nullptr;
};

void pocket_os_platform_gtest_set_hooks(const PocketOSGTestHooks& hooks);
PocketOSPlatform pocket_os_platform_gtest();
#endif
