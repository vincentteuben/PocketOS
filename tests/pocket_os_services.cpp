#include "test.h"
#include "fixture.h"
TEST(Services_DateTimeOrientationPower){TestPlatformState st;auto os=make_os(st);auto*s=os->state_;s->driver_registry.set("/SENSORS/hour",PocketOSValue::integer(12),0);s->driver_registry.set("/SENSORS/minute",PocketOSValue::integer(34),0);s->driver_registry.set("/SENSORS/second",PocketOSValue::integer(56),0);s->driver_registry.set("/SENSORS/ax",PocketOSValue::real(0),0);s->driver_registry.set("/SENSORS/ay",PocketOSValue::real(0),0);s->driver_registry.set("/SENSORS/az",PocketOSValue::real(1),0);s->driver_registry.set("/SENSORS/percent",PocketOSValue::integer(88),0);pocketos::ServiceContext dt(os.get(),"DATETIME");pocketos::service_datetime_update(dt);PocketOSValue v;EXPECT_TRUE(os->app_service_get("DATETIME","hhmm",v));EXPECT_STREQ(v.s,"12:34");pocketos::ServiceContext orc(os.get(),"ORIENT");pocketos::service_orientation_update(orc);EXPECT_TRUE(os->app_service_get("ORIENT","roll",v));EXPECT_EQ((int)v.f,0);pocketos::ServiceContext pw(os.get(),"POWER");pocketos::service_power_update(pw);EXPECT_TRUE(os->app_service_get("POWER","percent",v));EXPECT_EQ(v.i,88);}

TEST(InputService_PropagatesTouchAndGenericButtons) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    state->hw.touch_ready = true;
    state->hw.buttons_ready = true;
    state->hw.touching = true;
    state->hw.touch_x = 123;
    state->hw.touch_y = 234;
    state->hw.button_press_count[0] = 2;
    state->hw.button_press_count[3] = 5;
    os->platform_.button_count = 4;

    pocketos::DriverContext driver(os.get(), "INPUT");
    pocketos::driver_input_update(driver);
    pocketos::ServiceContext service(os.get(), "INPUT");
    pocketos::service_input_update(service);

    EXPECT_TRUE(state->service_registry.get_bool("/INPUT/touching"));
    EXPECT_EQ(state->service_registry.get_int("/INPUT/x"), 123);
    EXPECT_EQ(state->service_registry.get_int("/INPUT/y"), 234);
    EXPECT_EQ(state->service_registry.get_int("/INPUT/button_count"), 4);
    EXPECT_EQ(state->service_registry.get_int("/INPUT/total_presses"), 7);
}
