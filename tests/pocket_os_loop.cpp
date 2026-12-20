#include "test.h"
#include "fixture.h"
TEST(CoreLoop_SchedulesAndPresents){TestPlatformState st;auto os=make_os(st);st.blits=0;for(int i=0;i<80;++i){st.ms+=20;st.us=st.ms*1000;os->loop();}EXPECT_TRUE(st.blits>0);EXPECT_TRUE(os->state_->fps>0);EXPECT_EQ(os->state_->service_registry.get_int("/APPMGR/count"),28);EXPECT_EQ(os->state_->service_registry.get_int("/SYSINFO/driver_count"),7);EXPECT_EQ(os->state_->service_registry.get_int("/SYSINFO/service_count"),10);EXPECT_TRUE(os->state_->service_registry.get_int("/SYSINFO/state_bytes")>0);}
