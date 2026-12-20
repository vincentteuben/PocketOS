#include "test.h"
#include "fixture.h"

TEST(Release_CoreModesIdentityAndIPC) {
    TestPlatformState platform;auto os=make_os(platform);
    os->set_core_mode(PocketOSCoreMode::NoBrakes);
    EXPECT_TRUE(os->core_mode()==PocketOSCoreMode::NoBrakes);
    os->set_core_mode(PocketOSCoreMode::OneTick);
    EXPECT_TRUE(os->core_mode()==PocketOSCoreMode::OneTick);
    EXPECT_STREQ(os->state_->core_registry.get_string("/IDENTITY/owner"),
                 "unclaimed");
    EXPECT_STREQ(os->state_->service_registry.get_string("/IDENTITY/address"),
                 "a-shell_gtest-0001");

    PocketOSAppContext tx(os.get(), "EVENTTX");
    PocketOSAppContext rx(os.get(), "EVENTRX");
    EXPECT_TRUE(tx.private_memory() != nullptr);
    EXPECT_TRUE(rx.private_memory() != nullptr);
    EXPECT_TRUE(tx.private_memory() != rx.private_memory());
    EXPECT_EQ(tx.private_memory(257), nullptr);
    PocketOSAppContext sender(os.get(),"EVENTTX"),receiver(os.get(),"EVENTRX");
    EXPECT_TRUE(sender.publish("EVENTRX","hello","HelloEvent"));
    PocketOSIPCMessage message;
    EXPECT_TRUE(receiver.read_message(0,message));
    EXPECT_STREQ(message.sender,"EVENTTX");
    EXPECT_STREQ(message.payload,"HelloEvent");
    PocketOSAppContext untrusted(os.get(),"HELLO");
    EXPECT_FALSE(untrusted.publish("EVENTRX","hello","denied"));
}

TEST(Release_ColorKeySpriteAndHomeGesture) {
    TestPlatformState platform;auto os=make_os(platform);auto*s=os->state_;
    const uint16_t pixels[]={0xF81F,0xFFFF,0x0000,0x07E0};
    const PocketOSSurface surface={PocketOSSurfaceFormat::RGB565,2,2,
        sizeof(pixels),pixels};
    const PocketOSImage image={PocketOSImageType::RGB565,&surface};
    s->graphics.begin_frame();s->graphics.clear(0x1234);
    s->graphics.image_colorkey(image,10,10,8,8,0xF81F,false,false,20);
    EXPECT_EQ(s->graphics.pixels()[10*s->graphics.width()+10],0x1234);
    EXPECT_TRUE(pocketos::shell_launch_app(*os,"CORE"));
    PocketOSEvent home;home.type=PocketOSEventType::SwipeUp;
    home.y=100;home.dy=-340;
    pocketos::dispatch_shell_event(*os,home);
    EXPECT_STREQ(s->apps[s->current_app].id,"LAUNCHER");
}
