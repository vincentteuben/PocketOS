#include "test.h"
#include "fixture.h"

TEST(VideoQuickActions_OpenRenderAndControlDriver) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "VIDEO"));
    PocketOSApp& app = state->apps[state->current_app];
    EXPECT_STREQ(app.id, "VIDEO");
    EXPECT_EQ(app.quick_action_count, 2);
    EXPECT_TRUE(app.quick_actions[0].kind == PocketOSQuickActionKind::Toggle);
    EXPECT_TRUE(app.quick_actions[1].kind == PocketOSQuickActionKind::Slider);

    PocketOSEvent event;
    event.type = PocketOSEventType::SwipeDown;
    event.y = 280;
    event.dy = 268;
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_TRUE(state->quick_actions_open);

    state->graphics.begin_frame();
    pocketos::render_shell_overlay(*os);
    EXPECT_TRUE(state->graphics.damage().valid);

    event.type = PocketOSEventType::Tap;
    event.x = 97;
    event.y = 230;
    pocketos::dispatch_shell_event(*os, event);
    pocketos::ServiceContext theme(os.get(), "THEME");
    pocketos::service_theme_update(theme);
    EXPECT_TRUE(state->theme_dark);

    platform.brightness = -1;
    event.x = 333;
    event.y = 353;
    pocketos::dispatch_shell_event(*os, event);
    pocketos::ServiceContext video_service(os.get(), "VIDEO");
    pocketos::service_video_update(video_service);
    pocketos::DriverContext video_driver(os.get(), "VIDEO");
    pocketos::driver_video_update(video_driver);
    EXPECT_EQ(state->display_brightness, 100);
    EXPECT_EQ(platform.brightness, 100);

    event.type = PocketOSEventType::SwipeUp;
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_FALSE(state->quick_actions_open);
}

TEST(LevelQuickAction_RendersAndInvokesButtonCard) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "LEVEL"));
    PocketOSEvent event;
    EXPECT_STREQ(state->apps[state->current_app].id, "LEVEL");

    event.type = PocketOSEventType::SwipeDown;
    event.y = 280;
    event.dy = 268;
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_TRUE(state->quick_actions_open);
    state->graphics.begin_frame();
    pocketos::render_shell_overlay(*os);
    EXPECT_TRUE(state->graphics.damage().valid);

    event.type = PocketOSEventType::Tap;
    event.x = 97;
    event.y = 230;
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_EQ(state->service_registry.get_int("/AUDIO/command"), 1);

    event.type = PocketOSEventType::SwipeUp;
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_FALSE(state->quick_actions_open);
}

TEST(OrientationQuickAction_TogglesServiceLock) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "ORIENTATION"));
    PocketOSApp& app = state->apps[state->current_app];
    EXPECT_STREQ(app.id, "ORIENTATION");
    EXPECT_EQ(app.quick_action_count, 1);
    EXPECT_TRUE(app.quick_actions[0].kind == PocketOSQuickActionKind::Toggle);

    PocketOSAppContext context(os.get(), app.id);
    EXPECT_EQ(static_cast<int>(app.quick_actions[0].value(context)), 0);
    app.quick_actions[0].set_value(context, 1.0f);
    EXPECT_TRUE(state->service_registry.get_bool("/ORIENT/locked"));
    EXPECT_EQ(static_cast<int>(app.quick_actions[0].value(context)), 1);
    app.quick_actions[0].set_value(context, 0.0f);
    EXPECT_FALSE(state->service_registry.get_bool("/ORIENT/locked"));
}

TEST(CoreQuickActions_ControlKernelTelemetrySettings) {
    TestPlatformState platform;
    auto os = make_os(platform);
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "CORE"));
    PocketOSApp& app = os->state_->apps[os->state_->current_app];
    EXPECT_EQ(app.quick_action_count, 3);
    PocketOSAppContext context(os.get(), app.id);

    app.quick_actions[0].invoke(context);
    EXPECT_EQ(platform.restarts, 1);
    app.quick_actions[1].set_value(context, 0.0f);
    EXPECT_FALSE(os->animations_enabled());
    app.quick_actions[2].set_value(context, 35.0f);
    EXPECT_EQ(os->target_fps(), 35);

    pocketos::publish_core_bridge(*os);
    os->state_->graphics.begin_frame();
    app.update(context);
    EXPECT_TRUE(os->state_->graphics.damage().valid);
    EXPECT_EQ(os->state_->service_registry.get_int("/SYSINFO/app_count"), 28);
}

TEST(AudioQuickActions_RouteMuteVolumeAndTone) {
    TestPlatformState platform;
    auto os = make_os(platform);
    EXPECT_TRUE(pocketos::shell_launch_app(*os, "AUDIO"));
    PocketOSApp& app = os->state_->apps[os->state_->current_app];
    EXPECT_EQ(app.quick_action_count, 3);
    PocketOSAppContext context(os.get(), app.id);

    app.quick_actions[0].set_value(context, 1.0f);
    pocketos::ServiceContext service(os.get(), "AUDIO");
    pocketos::service_audio_update(service);
    EXPECT_TRUE(os->state_->audio_muted);

    app.quick_actions[0].set_value(context, 0.0f);
    app.quick_actions[1].set_value(context, 45.0f);
    pocketos::service_audio_update(service);
    EXPECT_FALSE(os->state_->audio_muted);
    EXPECT_EQ(os->state_->audio_volume, 45);
    EXPECT_EQ(platform.volume, 45);

    app.quick_actions[2].invoke(context);
    pocketos::service_audio_update(service);
    EXPECT_EQ(platform.tones, 1);
    EXPECT_EQ(platform.last_hz, 880);
    EXPECT_EQ(platform.last_ms, 120);
}
