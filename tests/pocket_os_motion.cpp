#include "test.h"
#include "fixture.h"

TEST(Sensors_PublishesRawGyroscopeAndAccelerometer) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    state->hw.accel_x = 0.25f;
    state->hw.accel_y = -0.5f;
    state->hw.accel_z = 0.75f;
    state->hw.gyro_x = 12.5f;
    state->hw.gyro_y = -25.0f;
    state->hw.gyro_z = 50.0f;

    pocketos::DriverContext driver(os.get(), "SENSORS");
    pocketos::driver_sensors_update(driver);

    EXPECT_EQ(static_cast<int>(state->driver_registry.get_float(
                  "/SENSORS/ax") * 100.0f), 25);
    EXPECT_EQ(static_cast<int>(state->driver_registry.get_float(
                  "/SENSORS/gy") * 10.0f), -250);
    EXPECT_EQ(static_cast<int>(state->driver_registry.get_float(
                  "/SENSORS/gz")), 50);
}

TEST(Orientation_ExposesRawMotionAndLocksClassifiedMode) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    pocketos::ServiceContext orientation(os.get(), "ORIENT");

    state->driver_registry.set("/SENSORS/ax", PocketOSValue::real(0.9f), 0);
    state->driver_registry.set("/SENSORS/ay", PocketOSValue::real(0.1f), 0);
    state->driver_registry.set("/SENSORS/az", PocketOSValue::real(0.4f), 0);
    state->driver_registry.set("/SENSORS/gx", PocketOSValue::real(11.0f), 0);
    state->driver_registry.set("/SENSORS/gy", PocketOSValue::real(22.0f), 0);
    state->driver_registry.set("/SENSORS/gz", PocketOSValue::real(33.0f), 0);
    pocketos::service_orientation_update(orientation);
    EXPECT_TRUE(state->service_registry.get_bool("/ORIENT/landscape"));
    EXPECT_STREQ(state->service_registry.get_string("/ORIENT/mode"),
                 "LANDSCAPE");
    EXPECT_STREQ(state->service_registry.get_string("/ORIENT/detail"),
                 "LANDSCAPE RIGHT");
    EXPECT_EQ(state->service_registry.get_int("/ORIENT/rotation"), 90);
    EXPECT_EQ(state->service_registry.get_int("/VIDEO/orientation"), 90);
    EXPECT_EQ(static_cast<int>(state->service_registry.get_float(
                  "/ORIENT/gy")), 22);

    os->app_service_set("ORIENT", "locked", PocketOSValue::boolean(true));
    state->driver_registry.set("/SENSORS/ax", PocketOSValue::real(0.1f), 0);
    state->driver_registry.set("/SENSORS/ay", PocketOSValue::real(0.9f), 0);
    pocketos::service_orientation_update(orientation);
    EXPECT_TRUE(state->service_registry.get_bool("/ORIENT/locked"));
    EXPECT_TRUE(state->service_registry.get_bool("/ORIENT/landscape"));
    EXPECT_EQ(state->service_registry.get_int("/ORIENT/rotation"), 90);

    os->app_service_set("ORIENT", "locked", PocketOSValue::boolean(false));
    pocketos::service_orientation_update(orientation);
    EXPECT_FALSE(state->service_registry.get_bool("/ORIENT/landscape"));
    EXPECT_STREQ(state->service_registry.get_string("/ORIENT/mode"),
                 "PORTRAIT");
    EXPECT_STREQ(state->service_registry.get_string("/ORIENT/detail"),
                 "PORTRAIT UP");
    EXPECT_EQ(state->service_registry.get_int("/ORIENT/rotation"), 0);
    EXPECT_EQ(state->service_registry.get_int("/VIDEO/orientation"), 0);
}

TEST(Orientation_ClassifiesUpsideDownAndLeftLandscape) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    pocketos::ServiceContext orientation(os.get(), "ORIENT");

    state->driver_registry.set("/SENSORS/ax", PocketOSValue::real(-0.95f), 0);
    state->driver_registry.set("/SENSORS/ay", PocketOSValue::real(0.10f), 0);
    pocketos::service_orientation_update(orientation);
    EXPECT_TRUE(state->service_registry.get_bool("/ORIENT/landscape"));
    EXPECT_STREQ(state->service_registry.get_string("/ORIENT/detail"),
                 "LANDSCAPE LEFT");
    EXPECT_EQ(state->service_registry.get_int("/ORIENT/rotation"), 270);

    state->driver_registry.set("/SENSORS/ax", PocketOSValue::real(0.05f), 0);
    state->driver_registry.set("/SENSORS/ay", PocketOSValue::real(-0.92f), 0);
    pocketos::service_orientation_update(orientation);
    EXPECT_TRUE(state->service_registry.get_bool("/ORIENT/portrait"));
    EXPECT_STREQ(state->service_registry.get_string("/ORIENT/detail"),
                 "PORTRAIT DOWN");
    EXPECT_EQ(state->service_registry.get_int("/ORIENT/rotation"), 180);
}
