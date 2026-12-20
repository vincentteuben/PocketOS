#include "test.h"
#include "fixture.h"

namespace {

bool repl_has(const PocketOS& os, const char* expected) {
    for (size_t index = 0; index < pocket_os_repl_output_count(os); ++index) {
        const char* line = pocket_os_repl_output_line(os, index);
        if (line && strstr(line, expected)) return true;
    }
    return false;
}

} // namespace

TEST(REPL_StartsReadyAndGeneratesCompiledHelp) {
    TestPlatformState platform;
    auto os = make_booting_os(platform);
    EXPECT_EQ(pocket_os_repl_output_count(*os), static_cast<size_t>(1));
    EXPECT_STREQ(pocket_os_repl_output_line(*os, 0), "OK.");
    EXPECT_STREQ(pocket_os_version(), POCKETOS_VERSION_STRING);
    EXPECT_TRUE(pocket_os_repl_command_count() > 30);

    EXPECT_TRUE(pocket_os_repl_execute(*os, "?"));
    EXPECT_TRUE(repl_has(*os, "Core commands:"));
    EXPECT_TRUE(repl_has(*os, "reset - Resets PocketOS."));
    EXPECT_TRUE(repl_has(*os, "version - Shows PocketOS version"));
    EXPECT_TRUE(repl_has(*os, "video orientation"));
    EXPECT_TRUE(repl_has(*os, "motion get"));
    EXPECT_TRUE(repl_has(*os, "orientation lock"));
    EXPECT_TRUE(repl_has(*os, "gfx line"));
    EXPECT_TRUE(repl_has(*os, "gfx fill_round_rect"));
    EXPECT_TRUE(repl_has(*os, "gui panel"));
    EXPECT_TRUE(repl_has(*os, "core status"));
    EXPECT_TRUE(repl_has(*os, "service set"));
    EXPECT_TRUE(repl_has(*os, "input status"));
    EXPECT_TRUE(repl_has(*os, "audio volume"));
    EXPECT_TRUE(repl_has(*os, "log level"));
    EXPECT_TRUE(repl_has(*os, "Applications commands:"));
}

TEST(REPL_ParsesCommentsColorsAndQuotedLabels) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;

    EXPECT_TRUE(pocket_os_repl_execute(*os, "# this is a script comment"));
    EXPECT_TRUE(pocket_os_repl_execute(*os, "gfx clear #000000 # black"));
    EXPECT_TRUE(state->repl_canvas_enabled);
    EXPECT_EQ(state->repl_canvas_color, 0);
    EXPECT_TRUE(pocket_os_repl_execute(*os,
        "gfx line 1 2 30 40 #ffff"));
    EXPECT_EQ(state->repl_draw_count, static_cast<size_t>(1));
    EXPECT_TRUE(pocket_os_repl_execute(*os,
        "gui label \"Hello World!\""));
    EXPECT_EQ(state->repl_draw_count, static_cast<size_t>(2));
    EXPECT_STREQ(state->repl_draw_ops[1].text, "Hello World!");

    state->graphics.begin_frame();
    pocketos::render_repl_overlay(*os);
    EXPECT_TRUE(state->graphics.damage().valid);
}

TEST(REPL_ConsumesPlatformTextAndRendersAuxiliaryDisplay) {
    TestPlatformState platform;
    auto os = make_booting_os(platform);
    auto* state = os->state_;
    memcpy(state->hw.repl_text, "version", 7);
    state->hw.repl_text_length = 7;
    state->hw.repl_submit_count = 1;

    pocketos::update_repl(*os);
    EXPECT_STREQ(pocket_os_repl_input(*os), "");
    char expected[32];
    snprintf(expected, sizeof(expected), "PocketOS %s", POCKETOS_VERSION_STRING);
    EXPECT_TRUE(repl_has(*os, expected));
    EXPECT_TRUE(platform.repl_blits > 0);
    EXPECT_EQ(platform.repl_w, 720);
    EXPECT_EQ(platform.repl_h, 560);
    EXPECT_TRUE(platform.repl_writes > 0);
}

TEST(REPL_RoutesVideoAndApplicationControls) {
    TestPlatformState platform;
    auto os = make_os(platform);

    EXPECT_TRUE(pocket_os_repl_execute(*os, "video brightness 55"));
    EXPECT_TRUE(pocket_os_repl_execute(*os, "video orientation 90"));
    pocketos::ServiceContext video_service(os.get(), "VIDEO");
    pocketos::service_video_update(video_service);
    pocketos::DriverContext video_driver(os.get(), "VIDEO");
    pocketos::driver_video_update(video_driver);
    EXPECT_EQ(platform.brightness, 55);
    EXPECT_EQ(platform.orientation, 90);

    EXPECT_TRUE(pocket_os_repl_execute(*os, "audio mute on"));
    pocketos::ServiceContext audio_service(os.get(), "AUDIO");
    pocketos::service_audio_update(audio_service);
    EXPECT_TRUE(os->state_->audio_muted);
    EXPECT_TRUE(pocket_os_repl_execute(*os, "theme dark"));
    pocketos::ServiceContext theme_service(os.get(), "THEME");
    pocketos::service_theme_update(theme_service);
    EXPECT_TRUE(os->state_->theme_dark);

    EXPECT_TRUE(pocket_os_repl_execute(*os, "orientation lock on"));
    EXPECT_TRUE(os->state_->service_registry.get_bool("/ORIENT/locked"));
    EXPECT_TRUE(pocket_os_repl_execute(*os, "orientation get"));
    EXPECT_TRUE(repl_has(*os, "locked"));
    EXPECT_TRUE(pocket_os_repl_execute(*os, "motion get"));
    EXPECT_TRUE(repl_has(*os, "gyro"));
    EXPECT_TRUE(pocket_os_repl_execute(*os, "orientation lock off"));
    EXPECT_FALSE(os->state_->service_registry.get_bool("/ORIENT/locked"));

    EXPECT_TRUE(pocket_os_repl_execute(*os, "app quick LEVEL ZERO"));
    EXPECT_EQ(os->state_->service_registry.get_int("/AUDIO/command"), 1);
    EXPECT_TRUE(pocket_os_repl_execute(*os, "app settings REPL"));
    EXPECT_TRUE(repl_has(*os, "show_hint = on"));
    EXPECT_TRUE(pocket_os_repl_execute(*os,
        "app setting REPL show_hint off"));
    EXPECT_TRUE(repl_has(*os, "show_hint = off"));
    EXPECT_TRUE(pocket_os_repl_execute(*os, "app launch REPL"));
    EXPECT_STREQ(os->state_->apps[os->state_->current_app].id, "REPL");

    EXPECT_TRUE(pocket_os_repl_execute(*os, "core status"));
    EXPECT_TRUE(repl_has(*os, "drivers 7, services 10, apps 28"));
}
