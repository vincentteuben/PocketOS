#include "test.h"
#include "fixture.h"
TEST(DriverVideo_CoreGraphicsBlitsRGB565){TestPlatformState st;auto os=make_os(st);st.blits=0;auto&s=*os->state_;s.graphics.begin_frame();s.graphics.pixel(10,11,0xF800);pocketos::driver_video_present(*os);EXPECT_EQ(st.blits,1);EXPECT_EQ(st.last_x,10);EXPECT_EQ(st.last_y,11);EXPECT_EQ(st.last_w,1);EXPECT_EQ(st.last_h,1);EXPECT_EQ(st.last_stride,368);EXPECT_EQ(s.hw.video_bytes_last,2u);}
TEST(DriverVideo_PublishesFpsAndLastFrameTime){TestPlatformState st;auto os=make_os(st);for(int i=0;i<60;++i){st.ms+=20;st.us=st.ms*1000;os->loop();}auto*s=os->state_;EXPECT_EQ((int)(s->driver_registry.get_float("/VIDEO/fps")+0.5f),50);EXPECT_EQ((int)(s->driver_registry.get_float("/VIDEO/frame_ms")+0.5f),20);EXPECT_EQ((int)(s->service_registry.get_float("/VIDEO/fps")+0.5f),50);EXPECT_EQ((int)(s->service_registry.get_float("/VIDEO/frame_ms")+0.5f),20);}

TEST(DriverVideo_LandscapeReattachesFramebufferWithLogicalDimensions) {
    TestPlatformState platform;
    auto os = make_os(platform);
    auto* state = os->state_;
    pocketos::DriverContext video(os.get(), "VIDEO");

    state->driver_registry.set("/VIDEO/orientation",
                               PocketOSValue::integer(90), platform.ms);
    pocketos::driver_video_update(video);
    EXPECT_EQ(state->graphics.width(), 448);
    EXPECT_EQ(state->graphics.height(), 368);
    EXPECT_EQ(platform.orientation, 90);

    state->graphics.begin_frame();
    state->graphics.clear(0x1234);
    EXPECT_TRUE(pocketos::driver_video_present(*os));
    EXPECT_EQ(platform.last_w, 448);
    EXPECT_EQ(platform.last_h, 368);
    EXPECT_EQ(platform.last_stride, 448);

    state->driver_registry.set("/VIDEO/orientation",
                               PocketOSValue::integer(0), platform.ms);
    pocketos::driver_video_update(video);
    EXPECT_EQ(state->graphics.width(), 368);
    EXPECT_EQ(state->graphics.height(), 448);
    EXPECT_EQ(platform.orientation, 0);
}
