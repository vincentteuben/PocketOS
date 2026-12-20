#include "pocketos/internal.h"
#include "examples/01_hello_world/hello_world.h"

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#ifndef POCKET_OS_SOURCE_ROOT
#define POCKET_OS_SOURCE_ROOT "."
#endif
#ifndef POCKET_OS_ACCEPTANCE_BUILD
#define POCKET_OS_ACCEPTANCE_BUILD "."
#endif

namespace {

struct Profile {
    const char* name;
    uint16_t width;
    uint16_t height;
    PocketOSPixelFormat format;
    uint8_t buttons;
    bool full_hardware;
};

constexpr Profile PROFILES[] = {
    {"mono_128x64_2btn", 128, 64, PocketOSPixelFormat::Mono1, 2, false},
    {"epaper_250x122_4btn", 250, 122, PocketOSPixelFormat::Gray2, 4, false},
    {"rgb565_448x368_2btn", 448, 368, PocketOSPixelFormat::RGB565, 2, true},
    {"rgb565_800x480_8btn", 800, 480, PocketOSPixelFormat::RGB565, 8, true},
    {"rgb888_1280x800_32btn", 1280, 800, PocketOSPixelFormat::RGB888, 32, true},
};

struct Harness {
    Profile profile = {};
    std::vector<uint16_t> framebuffer;
    std::vector<uint8_t> native;
    uint32_t now_ms = 0;
    uint32_t micro_tick = 0;
    int blits = 0;
    int tones = 0;
    int serial_lines = 0;
};

size_t native_stride(const Profile& profile) {
    switch (profile.format) {
        case PocketOSPixelFormat::Mono1: return (profile.width + 7u) / 8u;
        case PocketOSPixelFormat::Gray2: return (profile.width + 3u) / 4u;
        case PocketOSPixelFormat::RGB565: return profile.width * 2u;
        case PocketOSPixelFormat::RGB888: return profile.width * 3u;
        case PocketOSPixelFormat::None: return 0;
    }
    return 0;
}

void channels(uint16_t pixel, uint8_t& red, uint8_t& green, uint8_t& blue) {
    red = static_cast<uint8_t>(((pixel >> 11) & 31u) * 255u / 31u);
    green = static_cast<uint8_t>(((pixel >> 5) & 63u) * 255u / 63u);
    blue = static_cast<uint8_t>((pixel & 31u) * 255u / 31u);
}

uint8_t luma(uint16_t pixel) {
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    channels(pixel, red, green, blue);
    return static_cast<uint8_t>((red * 77u + green * 150u + blue * 29u) >> 8);
}

bool init(void* user, PocketOSPlatformState* state) {
    auto& harness = *static_cast<Harness*>(user);
    state->video_ready = true;
    state->buttons_ready = true;
    state->serial_ready = true;
    state->button_press_count[harness.profile.buttons - 1] = 1;
    if (harness.profile.full_hardware) {
        state->touch_ready = true;
        state->imu_ready = true;
        state->rtc_ready = true;
        state->power_ready = true;
        state->storage_ready = true;
        state->audio_ready = true;
        state->network_ready = true;
        state->accel_x = 0.12f;
        state->accel_y = -0.24f;
        state->accel_z = 0.96f;
        state->gyro_x = 2.0f;
        state->gyro_y = -3.0f;
        state->gyro_z = 1.0f;
        state->rtc_hour = 12;
        state->rtc_minute = 34;
        state->battery_mv = 3890;
        state->battery_percent = 76;
        state->storage_mb = 512;
        state->microphone_level = 0.25f;
        state->wifi_count = 1;
        state->wifi_rssi = -48;
        snprintf(state->wifi_ssid, sizeof(state->wifi_ssid), "Acceptance");
    }
    return true;
}

void update(void*, PocketOSPlatformState*) {}

uint32_t millis(void* user) {
    return static_cast<Harness*>(user)->now_ms;
}

uint32_t micros(void* user) {
    auto& harness = *static_cast<Harness*>(user);
    return harness.now_ms * 1000u + harness.micro_tick++;
}

uint16_t* framebuffer(void* user, size_t* capacity) {
    auto& harness = *static_cast<Harness*>(user);
    if (capacity) *capacity = harness.framebuffer.size();
    return harness.framebuffer.data();
}

void set_native_pixel(Harness& harness, int x, int y, uint16_t pixel) {
    const size_t stride = native_stride(harness.profile);
    const size_t row = static_cast<size_t>(y) * stride;
    if (harness.profile.format == PocketOSPixelFormat::Mono1) {
        const uint8_t mask = static_cast<uint8_t>(0x80u >> (x & 7));
        uint8_t& output = harness.native[row + static_cast<size_t>(x / 8)];
        if (luma(pixel) >= 128) output |= mask;
        else output &= static_cast<uint8_t>(~mask);
    } else if (harness.profile.format == PocketOSPixelFormat::Gray2) {
        const int shift = 6 - (x & 3) * 2;
        const uint8_t level = static_cast<uint8_t>((luma(pixel) * 3u + 127u) / 255u);
        uint8_t& output = harness.native[row + static_cast<size_t>(x / 4)];
        output = static_cast<uint8_t>((output & ~(3u << shift)) |
                                      (level << shift));
    } else if (harness.profile.format == PocketOSPixelFormat::RGB565) {
        const size_t offset = row + static_cast<size_t>(x) * 2u;
        harness.native[offset] = static_cast<uint8_t>(pixel);
        harness.native[offset + 1] = static_cast<uint8_t>(pixel >> 8);
    } else if (harness.profile.format == PocketOSPixelFormat::RGB888) {
        const size_t offset = row + static_cast<size_t>(x) * 3u;
        channels(pixel, harness.native[offset], harness.native[offset + 1],
                 harness.native[offset + 2]);
    }
}

void blit(void* user, int x, int y, int width, int height,
          const uint16_t* pixels, int stride) {
    auto& harness = *static_cast<Harness*>(user);
    ++harness.blits;
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            set_native_pixel(harness, x + column, y + row,
                             pixels[row * stride + column]);
        }
    }
}

void tone(void* user, int, int) {
    ++static_cast<Harness*>(user)->tones;
}

void serial_write(void* user, const char*) {
    ++static_cast<Harness*>(user)->serial_lines;
}

bool load_script(const char* name, std::string& script) {
    const std::string path = std::string(POCKET_OS_SOURCE_ROOT) + "/scripts/" + name;
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) return false;
    char chunk[512];
    size_t count = 0;
    while ((count = fread(chunk, 1, sizeof(chunk), file)) > 0) {
        script.append(chunk, count);
    }
    const bool ok = feof(file) != 0;
    fclose(file);
    return ok;
}

bool write_artifact(const Harness& harness,const char* artifact_name=nullptr) {
    const bool gray = harness.profile.format == PocketOSPixelFormat::Mono1 ||
                      harness.profile.format == PocketOSPixelFormat::Gray2;
    const std::string path = std::string(POCKET_OS_ACCEPTANCE_BUILD) + "/" +
        (artifact_name?artifact_name:harness.profile.name) +
        (gray ? ".pgm" : ".ppm");
    FILE* file = fopen(path.c_str(), "wb");
    if (!file) return false;
    fprintf(file, gray ? "P5\n%d %d\n255\n" : "P6\n%d %d\n255\n",
            harness.profile.width, harness.profile.height);
    const size_t stride = native_stride(harness.profile);
    for (int y = 0; y < harness.profile.height; ++y) {
        for (int x = 0; x < harness.profile.width; ++x) {
            if (harness.profile.format == PocketOSPixelFormat::Mono1) {
                const uint8_t value = harness.native[y * stride + x / 8] &
                    (0x80u >> (x & 7)) ? 255 : 0;
                fputc(value, file);
            } else if (harness.profile.format == PocketOSPixelFormat::Gray2) {
                const int shift = 6 - (x & 3) * 2;
                const uint8_t level = static_cast<uint8_t>(
                    (harness.native[y * stride + x / 4] >> shift) & 3u);
                fputc(level * 85, file);
            } else if (harness.profile.format == PocketOSPixelFormat::RGB565) {
                const size_t offset = y * stride + x * 2u;
                const uint16_t pixel = static_cast<uint16_t>(
                    harness.native[offset] | (harness.native[offset + 1] << 8));
                uint8_t red = 0;
                uint8_t green = 0;
                uint8_t blue = 0;
                channels(pixel, red, green, blue);
                fputc(red, file);
                fputc(green, file);
                fputc(blue, file);
            } else {
                const size_t offset = y * stride + x * 3u;
                fwrite(&harness.native[offset], 1, 3, file);
            }
        }
    }
    return fclose(file) == 0;
}

bool check(bool condition, const char* message) {
    if (!condition) fprintf(stderr, "  FAIL: %s\n", message);
    return condition;
}

const Profile* find_profile(const char* name) {
    for (const auto& profile : PROFILES) {
        if (strcmp(profile.name, name) == 0) return &profile;
    }
    return nullptr;
}

int run(const Profile& profile) {
    Harness harness;
    harness.profile = profile;
    harness.framebuffer.resize(static_cast<size_t>(profile.width) * profile.height);
    harness.native.resize(native_stride(profile) * profile.height);

    PocketOSPlatform platform;
    platform.user = &harness;
    platform.video_width = profile.width;
    platform.video_height = profile.height;
    platform.video_format = profile.format;
    platform.button_count = profile.buttons;
    platform.init = init;
    platform.update = update;
    platform.millis = millis;
    platform.micros = micros;
    platform.video_framebuffer = framebuffer;
    platform.video_blit_rgb565 = blit;
    platform.audio_tone = tone;
    platform.serial_write = serial_write;

    PocketOS os(platform);
    bool ok = check(os.init(), "PocketOS init");
    for (int loop = 0; loop < 220 && os.state_->boot_active; ++loop) {
        harness.now_ms += 20;
        os.loop();
    }
    ok &= check(!os.state_->boot_active, "boot completes");

    os.state_->graphics.begin_frame();
    PocketOSAppContext example_context(&os, "HELLO");
    pocket_os_example_hello_world(example_context);
    ok &= check(os.state_->graphics.damage().valid,
                "examples/01_hello_world renders");
    pocketos::driver_video_present(os);

    std::string script;
    ok &= check(load_script("acceptance_video.pos", script), "load video script");
    ok &= check(pocket_os_repl_execute_script(os, script.c_str()), "execute video script");
    harness.now_ms += 40;
    os.loop();

    ok &= check(harness.blits > 0, "video blit occurs");
    ok &= check(os.state_->driver_count == 7, "all drivers registered");
    ok &= check(os.state_->service_count == 10, "all services registered");
    ok &= check(os.state_->app_count == 27, "all apps registered");
    ok &= check(os.state_->driver_registry.get_int("/VIDEO/format") ==
                static_cast<int>(profile.format), "native pixel format published");
    ok &= check(os.state_->service_registry.get_int("/INPUT/button_count") ==
                profile.buttons, "button count reaches INPUT service");
    ok &= check(os.state_->hw.buttons_ready, "button hardware ready");
    if (profile.full_hardware) {
        ok &= check(os.state_->hw.touch_ready && os.state_->hw.imu_ready &&
                    os.state_->hw.rtc_ready && os.state_->hw.power_ready &&
                    os.state_->hw.storage_ready && os.state_->hw.audio_ready &&
                    os.state_->hw.network_ready && os.state_->hw.serial_ready,
                    "full hardware capability set ready");
    }
    ok &= check(harness.native.size() == native_stride(profile) * profile.height,
                "native buffer size");
    ok &= check(harness.framebuffer[0] == 0xFFFFu, "scripted white pixel rendered");
    if (profile.format == PocketOSPixelFormat::Mono1) {
        ok &= check((harness.native[0] & 0x80u) != 0, "1BPP conversion");
    } else if (profile.format == PocketOSPixelFormat::Gray2) {
        ok &= check((harness.native[0] & 0xC0u) == 0xC0u, "2BPP conversion");
    } else if (profile.format == PocketOSPixelFormat::RGB565) {
        ok &= check(harness.native[0] == 0xFFu && harness.native[1] == 0xFFu,
                    "RGB565 conversion");
    } else {
        ok &= check(harness.native[0] == 0xFFu && harness.native[1] == 0xFFu &&
                    harness.native[2] == 0xFFu, "RGB888 conversion");
    }
    ok &= check(write_artifact(harness), "write video artifact");
    if (strcmp(profile.name,"rgb565_800x480_8btn")==0) {
        std::string validation;
        ok &= check(load_script("validation.pos",validation),
                    "load validation documentation");
        ok &= check(pocket_os_repl_execute_script(os,validation.c_str()),
                    "execute validation documentation");
        os.state_->app_transition=1.0f;
        os.state_->quick_actions_progress=0.0f;
        os.state_->control_feedback=1.0f;
        harness.now_ms += 40;
        os.state_->graphics.begin_frame();
        pocketos::render_repl_overlay(os);
        pocketos::driver_video_present(os);
        ok &= check(write_artifact(harness,"validation"),
                    "write validation.ppm documentation");
    }
    printf("%-28s %s (%dx%d, %zu native bytes)\n", profile.name,
           ok ? "PASS" : "FAIL", profile.width, profile.height,
           harness.native.size());
    return ok ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: display_acceptance <profile>\n");
        return 2;
    }
    const Profile* profile = find_profile(argv[1]);
    if (!profile) {
        fprintf(stderr, "unknown profile: %s\n", argv[1]);
        return 2;
    }
    return run(*profile);
}
