#include "pocketos/internal.h"

#include <stdio.h>

#include <string>

#ifndef POCKET_OS_SOURCE_ROOT
#define POCKET_OS_SOURCE_ROOT "."
#endif

namespace {

struct Harness {
    uint32_t now_ms = 0;
    uint32_t tick = 0;
    int serial_lines = 0;
    std::string repl_output;
};

bool init(void*, PocketOSPlatformState* state) {
    state->serial_ready = true;
    return true;
}

uint32_t millis(void* user) {
    return static_cast<Harness*>(user)->now_ms;
}

uint32_t micros(void* user) {
    auto& harness = *static_cast<Harness*>(user);
    return harness.now_ms * 1000u + harness.tick++;
}

void serial_write(void* user, const char*) {
    ++static_cast<Harness*>(user)->serial_lines;
}

void repl_write(void* user, const char* text) {
    auto& output = static_cast<Harness*>(user)->repl_output;
    output += text;
    output += '\n';
}

bool load_script(std::string& script) {
    const std::string path = std::string(POCKET_OS_SOURCE_ROOT) +
        "/scripts/serial_smoke.pos";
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

bool check(bool condition, const char* message) {
    if (!condition) fprintf(stderr, "  FAIL: %s\n", message);
    return condition;
}

} // namespace

int main() {
    Harness harness;
    PocketOSPlatform platform;
    platform.user = &harness;
    platform.video_width = 0;
    platform.video_height = 0;
    platform.video_format = PocketOSPixelFormat::None;
    platform.button_count = 0;
    platform.init = init;
    platform.millis = millis;
    platform.micros = micros;
    platform.serial_write = serial_write;
    platform.repl_write = repl_write;

    PocketOS os(platform);
    bool ok = check(os.init(), "headless PocketOS init");
    ok &= check(!os.state_->graphics.ready(), "no framebuffer");
    ok &= check(os.state_->driver_count == 1, "one SERIAL driver");
    ok &= check(os.state_->service_count == 1, "one LOG service");
    ok &= check(os.state_->app_count == 0, "zero applications");
    bool has_graphics_command = false;
    for (size_t index = 0; index < pocket_os_repl_command_count(); ++index) {
        const PocketOSReplCommandInfo* command = pocket_os_repl_command(index);
        if (command && command->name && command->name[0] == 'g' &&
            command->name[1] == 'f' && command->name[2] == 'x') {
            has_graphics_command = true;
        }
    }
    ok &= check(!has_graphics_command, "headless help omits graphics commands");

    std::string script;
    ok &= check(load_script(script), "load serial script");
    ok &= check(pocket_os_repl_execute_script(os, script.c_str()),
                "execute serial script");
    for (int loop = 0; loop < 40; ++loop) {
        harness.now_ms += 10;
        os.loop();
    }
    ok &= check(os.target_fps() == 25, "Core setting updated");
    ok &= check(!os.animations_enabled(), "Core animation setting updated");
    ok &= check(harness.repl_output.find(std::string("PocketOS ") +
                    POCKETOS_VERSION_STRING) != std::string::npos,
                "version output");
    ok &= check(harness.repl_output.find("drivers 1, services 1, apps 0") !=
                std::string::npos, "headless Core telemetry");
    ok &= check(harness.serial_lines > 0, "kernel logs reach serial transport");
    printf("serial_only                 %s (%d serial log lines)\n",
           ok ? "PASS" : "FAIL", harness.serial_lines);
    return ok ? 0 : 1;
}
