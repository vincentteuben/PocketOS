#include "test.h"
#include "fixture.h"

#include <stdio.h>

#ifndef POCKET_OS_SOURCE_ROOT
#define POCKET_OS_SOURCE_ROOT "."
#endif

namespace {

bool load_script(const char* name, char* output, size_t capacity) {
    char path[512];
    snprintf(path, sizeof(path), "%s/scripts/%s", POCKET_OS_SOURCE_ROOT, name);
    FILE* file = fopen(path, "rb");
    if (!file) return false;
    const size_t length = fread(output, 1, capacity - 1, file);
    const bool complete = feof(file) != 0;
    fclose(file);
    output[length] = 0;
    return complete;
}

} // namespace

TEST(Scripts_RunRepositoryFilesAndValidateVideoOutput) {
    TestPlatformState platform;
    auto os = make_os(platform);
    char script[4096] = {};

    EXPECT_TRUE(load_script("system_smoke.pos", script, sizeof(script)));
    EXPECT_TRUE(pocket_os_repl_execute_script(*os, script));
    EXPECT_EQ(os->target_fps(), 30);
    EXPECT_FALSE(os->animations_enabled());
    EXPECT_STREQ(os->state_->apps[os->state_->current_app].id, "CORE");

    EXPECT_TRUE(load_script("acceptance_video.pos", script, sizeof(script)));
    EXPECT_TRUE(pocket_os_repl_execute_script(*os, script));
    EXPECT_TRUE(os->state_->repl_canvas_enabled);
    EXPECT_EQ(os->state_->repl_draw_count, static_cast<size_t>(4));

    os->state_->graphics.begin_frame();
    pocketos::render_repl_overlay(*os);
    const uint16_t* pixels = os->state_->graphics.pixels();
    EXPECT_EQ(pixels[0], 0xFFFFu);
    EXPECT_EQ(pixels[12 * os->state_->graphics.width() + 8],
              pocketos::rgb565(43, 148, 235));
    EXPECT_TRUE(os->state_->graphics.damage().valid);

    EXPECT_TRUE(load_script("validation.pos", script, sizeof(script)));
    EXPECT_TRUE(pocket_os_repl_execute_script(*os, script));
    EXPECT_TRUE(os->state_->repl_draw_count > static_cast<size_t>(20));
    os->state_->graphics.begin_frame();
    pocketos::render_repl_overlay(*os);
    EXPECT_TRUE(os->state_->graphics.damage().valid);
}
