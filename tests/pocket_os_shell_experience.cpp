#include "test.h"
#include "fixture.h"

namespace {

int color_count(const pocketos::Graphics& graphics, uint16_t color) {
    int count = 0;
    const size_t pixels = static_cast<size_t>(graphics.width()) *
                          graphics.height();
    for (size_t i = 0; i < pixels; ++i) {
        if (graphics.pixels()[i] == color) ++count;
    }
    return count;
}

void touch_swipe(TestPlatformState& platform, PocketOS& os,
                 int from_x, int from_y, int to_x, int to_y) {
    auto* state = os.state_;
    state->hw.touching = true;
    state->hw.touch_x = static_cast<uint16_t>(from_x);
    state->hw.touch_y = static_cast<uint16_t>(from_y);
    platform.ms += 20;
    platform.us = platform.ms * 1000;
    os.loop();

    state->hw.touch_x = static_cast<uint16_t>(to_x);
    state->hw.touch_y = static_cast<uint16_t>(to_y);
    platform.ms += 120;
    platform.us = platform.ms * 1000;
    os.loop();

    state->hw.touching = false;
    platform.ms += 20;
    platform.us = platform.ms * 1000;
    os.loop();
}

} // namespace

TEST(BootScreen_StagesResourcesAndFadesToLauncher) {
    TestPlatformState platform;
    auto os = make_booting_os(platform);
    auto* state = os->state_;
    EXPECT_TRUE(state->boot_active);
    EXPECT_EQ(state->driver_count, 7u);
    EXPECT_EQ(state->service_count, 10u);

    state->graphics.begin_frame();
    pocketos::render_boot(*os);
    const uint16_t starting = os->theme_color(pocketos::ThemeAccentHigh);
    const uint16_t faint = pocketos::mix565(
        os->theme_color(pocketos::ThemeBackgroundLow),
        os->theme_color(pocketos::ThemeStandardLow), 45);
    EXPECT_TRUE(color_count(state->graphics, starting) > 0);
    EXPECT_TRUE(color_count(state->graphics, faint) > 0);

    platform.ms += 100;
    platform.us = platform.ms * 1000;
    pocketos::update_boot(*os);
    state->graphics.begin_frame();
    pocketos::render_boot(*os);
    EXPECT_TRUE(color_count(state->graphics,
                            os->theme_color(pocketos::ThemeStandardHigh)) > 0);

    finish_boot(platform, *os);
    EXPECT_TRUE(state->boot_fade >= 0.999f);
    EXPECT_STREQ(state->apps[state->current_app].id, "LAUNCHER");
}

TEST(Animation_LerpsDelayedPropertiesAndHonoursDisableSetting) {
    TestPlatformState platform;
    auto os = make_os(platform);
    float value = 0.0f;
    pocketos::animate(*os, &value, 1.0f, 100, 40);

    platform.ms += 20;
    pocketos::update_animations(*os);
    EXPECT_EQ(static_cast<int>(value * 100.0f), 0);
    platform.ms += 70;
    pocketos::update_animations(*os);
    EXPECT_EQ(static_cast<int>(value * 100.0f), 50);
    platform.ms += 60;
    pocketos::update_animations(*os);
    EXPECT_EQ(static_cast<int>(value * 100.0f), 100);

    os->state_->animations = false;
    pocketos::animate(*os, &value, 0.25f, 1000);
    EXPECT_EQ(static_cast<int>(value * 100.0f), 25);
}

TEST(Shell_RecognisesTouchSwipesAsButtonsAndQuickActions) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;

    touch_swipe(platform, *os, 330, 220, 30, 220);
    EXPECT_STREQ(state->apps[state->current_app].id, "CORE");
    touch_swipe(platform, *os, 30, 220, 330, 220);
    EXPECT_STREQ(state->apps[state->current_app].id, "LAUNCHER");
    touch_swipe(platform, *os, 180, 12, 180, 280);
    EXPECT_TRUE(state->quick_actions_open);
    touch_swipe(platform, *os, 180, 340, 180, 80);
    EXPECT_FALSE(state->quick_actions_open);
}

TEST(Launcher_UsesThreeByThreeFlatBlueTilesAndLaunchesSelectedApplication) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    EXPECT_STREQ(state->apps[state->current_app].id, "LAUNCHER");

    state->graphics.begin_frame();
    PocketOSAppContext context(os.get(), "LAUNCHER");
    state->apps[state->current_app].update(context);
    EXPECT_TRUE(state->graphics.damage().valid);
    const uint16_t* pixels = state->graphics.pixels();
    EXPECT_EQ(pixels[70 * state->graphics.stride() + 20],
              os->theme_color(pocketos::ThemeAccentHigh));
    EXPECT_EQ(pixels[60 * state->graphics.stride() + 2],
              os->theme_color(pocketos::ThemeBackgroundLow));

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 98;
    tap.y = 110;
    pocketos::dispatch_shell_event(*os, tap);
    EXPECT_STREQ(state->apps[state->current_app].id, "CORE");
}

TEST(HelloButton_PostsFiveSecondNotificationBelowQuickActions) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "HELLO"));

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 184;
    tap.y = 274;
    pocketos::dispatch_shell_event(*os, tap);
    EXPECT_TRUE(state->alert_active);
    EXPECT_EQ(state->alert_duration, 5000u);
    EXPECT_STREQ(state->alert_message, "Hello World!");

    PocketOSEvent down;
    down.type = PocketOSEventType::SwipeDown;
    down.y = 280;
    down.dy = 268;
    pocketos::dispatch_shell_event(*os, down);
    EXPECT_TRUE(state->quick_actions_open);
    state->graphics.begin_frame();
    pocketos::render_shell_overlay(*os);
    EXPECT_TRUE(state->graphics.damage().valid);

    platform.ms += 5001;
    state->graphics.begin_frame();
    pocketos::render_shell_overlay(*os);
    EXPECT_FALSE(state->alert_active);
}

TEST(CoreQuickAction_RestartsThroughPlatform) {
    TestPlatformState platform;
    auto os = make_os(platform);
    PocketOSEvent event;
    event.type = PocketOSEventType::SwipeDown;
    event.y = 280;
    event.dy = 268;
    pocketos::dispatch_shell_event(*os, event);
    event.type = PocketOSEventType::Tap;
    event.x = 271;
    event.y = 108;
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_EQ(platform.restarts, 1);
}

TEST(AnimationApp_OffersDirectSmoothAndNoneMotion) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "ANIMATION"));
    platform.ms += 240;
    pocketos::update_animations(*os);

    PocketOSEvent tap;
    tap.type = PocketOSEventType::Tap;
    tap.x = 184;
    tap.y = 362;
    pocketos::dispatch_shell_event(*os, tap);

    pocketos::Animation* motion = nullptr;
    for (auto& animation : state->animation_slots) {
        if (animation.active) motion = &animation;
    }
    EXPECT_TRUE(motion != nullptr);
    EXPECT_EQ(motion ? motion->duration_ms : 0u, 900u);

    platform.ms += 225;
    pocketos::update_animations(*os);
    EXPECT_EQ(motion ? static_cast<int>(*motion->property * 100.0f) : 0, 25);

    const auto& crown = pocket_os_crown_image();
    const auto* crown_pixels = static_cast<const uint16_t*>(
        crown.surface->data);
    const uint16_t crown_center = crown_pixels[32 * 64 + 32];
    PocketOSAppContext context(os.get(), "ANIMATION");
    state->graphics.begin_frame();
    state->apps[state->current_app].update(context);
    const int direct_x = 32 + static_cast<int>(240.0f * 0.25f);
    EXPECT_EQ(state->graphics.pixels()[140 * 368 + direct_x + 32],
              crown_center);

    tap.x = 184;
    tap.y = 274;
    pocketos::dispatch_shell_event(*os, tap);
    tap.y = 362;
    pocketos::dispatch_shell_event(*os, tap);
    motion = nullptr;
    for (auto& animation : state->animation_slots) {
        if (animation.active) motion = &animation;
    }
    platform.ms += 225;
    pocketos::update_animations(*os);
    state->graphics.begin_frame();
    state->apps[state->current_app].update(context);
    const float smooth_quarter = 0.25f * 0.25f * (3.0f - 0.5f);
    const int smooth_x = 32 + static_cast<int>(240.0f * smooth_quarter);
    EXPECT_EQ(state->graphics.pixels()[140 * 368 + smooth_x + 32],
              crown_center);
    EXPECT_TRUE(smooth_x < direct_x);

    tap.x = 290;
    tap.y = 274;
    pocketos::dispatch_shell_event(*os, tap);
    tap.x = 184;
    tap.y = 362;
    pocketos::dispatch_shell_event(*os, tap);
    for (const auto& animation : state->animation_slots) {
        EXPECT_FALSE(animation.active);
    }
    state->graphics.begin_frame();
    state->apps[state->current_app].update(context);
    const int right_x = 272;
    EXPECT_EQ(state->graphics.pixels()[140 * 368 + right_x + 32],
              crown_center);
}
