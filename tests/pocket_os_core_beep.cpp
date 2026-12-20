#include "test.h"
#include "fixture.h"
TEST(CoreBeep_RoutesThroughAudioService){TestPlatformState st;auto os=make_os(st);os->app_beep(777,31);pocketos::ServiceContext c(os.get(),"AUDIO");pocketos::service_audio_update(c);EXPECT_EQ(st.tones,1);EXPECT_EQ(st.last_hz,777);EXPECT_EQ(st.last_ms,31);}
