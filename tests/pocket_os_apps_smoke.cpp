#include "test.h"
#include "fixture.h"

TEST(DefaultApps_ContainsAndRendersCompleteCatalogue) {
    TestPlatformState platform;
    auto os = make_os(platform);
    size_t count = 0;
    PocketOSApp* apps = pocket_os_default_apps(count);
    constexpr const char* EXPECTED_IDS[] = {
        "LAUNCHER", "CORE", "VIDEO", "INPUT", "AUDIO", "STORAGE", "TIME",
        "LEVEL", "GYROACCEL", "ORIENTATION", "POWER", "AIR", "PERF",
        "REGISTRY", "LOG", "APPMGR", "THEME", "ANIMATION", "FOUNTAIN",
        "REPL", "HELLO", "RAM", "FULLSCREEN", "DOMOTICA", "APPSTORE",
        "FLAPPY", "EVENTTX", "EVENTRX"
    };

    EXPECT_EQ(count, sizeof(EXPECTED_IDS) / sizeof(EXPECTED_IDS[0]));
    EXPECT_EQ(os->state_->app_count, count);
    EXPECT_EQ(os->state_->current_app, 0);
    EXPECT_STREQ(os->state_->apps[0].id, "LAUNCHER");
    EXPECT_EQ(apps[1].quick_action_count, 3);
    EXPECT_EQ(apps[2].quick_action_count, 2);

    for (size_t i = 0; i < count; ++i) {
        EXPECT_STREQ(apps[i].id, EXPECTED_IDS[i]);
        EXPECT_TRUE(apps[i].description != nullptr);
        EXPECT_TRUE(apps[i].icon.surface ==
                    pocket_os_app_icon(apps[i].id).surface);
        EXPECT_TRUE(apps[i].icon.surface->format ==
                    PocketOSSurfaceFormat::Mask1Bpp);
        EXPECT_EQ(apps[i].icon.surface->width, 32);
        EXPECT_EQ(apps[i].icon.surface->height, 32);

        PocketOSAppContext context(os.get(), apps[i].id);
        os->state_->graphics.begin_frame();
        if (apps[i].init) apps[i].init(context);
        if (apps[i].update) apps[i].update(context);
        EXPECT_TRUE(os->state_->graphics.damage().valid);
        if (apps[i].exit) apps[i].exit(context);
    }

    PocketOSAppContext context(os.get(), "HELLO");
    EXPECT_EQ(context.text_width("Hello World!", PocketOSTextSize::Normal),
              157);
    EXPECT_EQ(context.text_height(), 33);

    for (size_t i = 0; i < os->state_->driver_count; ++i) {
        const auto& driver = os->state_->drivers[i];
        EXPECT_TRUE(driver.description != nullptr);
        EXPECT_TRUE(driver.icon.surface ==
                    pocket_os_driver_icon(driver.id).surface);
    }
    for (size_t i = 0; i < os->state_->service_count; ++i) {
        const auto& service = os->state_->services[i];
        EXPECT_TRUE(service.description != nullptr);
        EXPECT_TRUE(service.icon.surface ==
                    pocket_os_service_icon(service.id).surface);
    }
}

TEST(DefaultApps_ShellNavigationWrapsCompleteCatalogue) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    PocketOSEvent event;
    event.type = PocketOSEventType::SwipeLeft;

    for (size_t i = 1; i < state->app_count; ++i) {
        pocketos::dispatch_shell_event(*os, event);
        EXPECT_EQ(state->current_app, static_cast<int>(i));
    }
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_EQ(state->current_app, 0);

    event.type = PocketOSEventType::SwipeRight;
    pocketos::dispatch_shell_event(*os, event);
    EXPECT_EQ(state->current_app, static_cast<int>(state->app_count) - 1);
    EXPECT_STREQ(state->apps[state->current_app].id, "EVENTRX");
}

TEST(DefaultApps_HardwareButtonsNavigateCatalogue) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;

    ++state->hw.button_right_count;
    pocketos::update_shell(*os);
    EXPECT_EQ(state->current_app, 1);
    EXPECT_STREQ(state->apps[state->current_app].id, "CORE");

    ++state->hw.button_left_count;
    pocketos::update_shell(*os);
    EXPECT_EQ(state->current_app, 0);
    EXPECT_STREQ(state->apps[state->current_app].id, "LAUNCHER");
}
