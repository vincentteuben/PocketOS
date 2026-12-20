#include "test.h"
#include "fixture.h"
TEST(CoreAlert_IsSemanticShellState){TestPlatformState st;auto os=make_os(st);os->app_alert("AIR","WiFi","3 found",1500,0);EXPECT_TRUE(os->state_->alert_active);EXPECT_STREQ(os->state_->alert_source,"AIR");EXPECT_STREQ(os->state_->alert_title,"WiFi");EXPECT_STREQ(os->state_->alert_message,"3 found");EXPECT_EQ(os->state_->alert_duration,1500u);os->state_->graphics.begin_frame();pocketos::render_shell_overlay(*os);EXPECT_TRUE(os->state_->graphics.damage().valid);}
