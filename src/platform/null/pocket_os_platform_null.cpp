#include "pocketos/platform.h"

#if !defined(ARDUINO_ARCH_ESP32) && !defined(POCKET_OS_PLATFORM_GTEST)
namespace {
static uint16_t FB[368u*448u]={};static uint32_t NOW_MS=0;
bool init(void*,PocketOSPlatformState*s){if(!s)return false;s->video_ready=true;s->serial_ready=true;return true;}void update(void*,PocketOSPlatformState*){++NOW_MS;}uint32_t ms(void*){return NOW_MS;}uint32_t us(void*){return NOW_MS*1000u;}void delay(void*,uint32_t n){NOW_MS+=n;}uint16_t*fb(void*,size_t*cap){if(cap)*cap=368u*448u;return FB;}void blit(void*,int,int,int w,int h,const uint16_t*,int){(void)w;(void)h;}void serial(void*,const char*){}
}
PocketOSPlatform pocket_os_platform_null(){PocketOSPlatform p;p.video_width=368;p.video_height=448;p.init=init;p.update=update;p.millis=ms;p.micros=us;p.delay_ms=delay;p.video_framebuffer=fb;p.video_blit_rgb565=blit;p.serial_write=serial;return p;}
PocketOSPlatform pocket_os_platform_default(){return pocket_os_platform_null();}
#endif
