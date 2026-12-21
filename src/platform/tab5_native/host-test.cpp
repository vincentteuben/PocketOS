#include "tab5_logic.h"
#include <vector>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <algorithm>
using namespace tab5;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::abort();}}while(0)
static void rotations(){
    for(int r:{0,90,180,270}){
        int w=width(r),h=height(r);CHECK(size_t(w)*h==Pixels);
        std::vector<uint16_t> src(Pixels),dst(Pixels+2,0xa55a);
        for(size_t i=0;i<Pixels;++i)src[i]=uint16_t(i*1237+77);
        Rect out{};
        CHECK(copy_damage(dst.data()+1,Pixels,r,{0,0,w,h},src.data(),Pixels,w,out));
        CHECK(out.x==0&&out.y==0&&out.w==PW&&out.h==PH);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            Point p=physical(r,{x,y}),q{};
            CHECK(p.x>=0&&p.x<PW&&p.y>=0&&p.y<PH);
            CHECK(touch(r,p,q)&&q.x==x&&q.y==y);
            CHECK(dst[1+size_t(p.y)*PW+p.x]==src[size_t(y)*w+x]);
        }
        CHECK(dst.front()==0xa55a&&dst.back()==0xa55a);
        // Strided partial damage, verify every touched and untouched pixel.
        std::fill(dst.begin(),dst.end(),0xa55a);Rect area{w-9,h-7,7,5};
        size_t off=size_t(area.y)*w+area.x;
        CHECK(copy_damage(dst.data()+1,Pixels,r,area,src.data()+off,Pixels-off,w,out));
        for(int y=0;y<PH;++y)for(int x=0;x<PW;++x){
            Point q=logical(r,{x,y});bool in=q.x>=area.x&&q.x<area.x+area.w&&q.y>=area.y&&q.y<area.y+area.h;
            CHECK(dst[1+size_t(y)*PW+x]==(in?src[size_t(q.y)*w+q.x]:0xa55a));
            CHECK(in==(x>=out.x&&x<out.x+out.w&&y>=out.y&&y<out.y+out.h));
        }
        auto before=dst;
        CHECK(!copy_damage(dst.data()+1,Pixels,r,{w-1,0,2,1},src.data(),Pixels,w,out));
        CHECK(!copy_damage(dst.data()+1,Pixels-1,r,{0,0,1,1},src.data(),Pixels,w,out));
        CHECK(!copy_damage(dst.data()+1,Pixels,r,{0,0,2,2},src.data(),1,w,out));
        CHECK(!copy_damage(dst.data()+1,Pixels,r,{0,0,2,2},src.data(),Pixels,1,out));
        CHECK(!copy_damage(dst.data()+1,Pixels,r,{0,0,0,2},src.data(),Pixels,w,out));
        CHECK(!copy_damage(dst.data()+1,Pixels,r,{-1,0,2,2},src.data(),Pixels,w,out));
        CHECK(!copy_damage(dst.data()+1,Pixels,45,{0,0,1,1},src.data(),Pixels,w,out));
        CHECK(!copy_damage(dst.data()+1,Pixels,r,{0,0,1,1},nullptr,Pixels,w,out));
        CHECK(dst==before);
        Point p{};CHECK(!touch(r,{-1,0},p));CHECK(!touch(r,{PW,0},p));CHECK(!touch(r,{0,PH},p));
    }
}
struct MockAccel { int calls=0;int mode=0; };
static bool mock_rotate(void* user,uint16_t* dst,const uint16_t* src,int r){
    auto& m=*static_cast<MockAccel*>(user);++m.calls;
    if(m.mode==1){dst[0]=0xffff;return false;}
    if(m.mode==2){std::fill(dst,dst+Pixels,0);return true;}
    Rect out{};return copy_damage(dst,Pixels,r,{0,0,width(r),height(r)},src,Pixels,width(r),out);
}
static void acceleration(){
    std::vector<uint16_t> src(Pixels),dst(Pixels),ref(Pixels);
    for(size_t i=0;i<Pixels;++i)src[i]=uint16_t(i*1237+17);
    for(int r:{90,180,270}){
        Rect a{0,0,width(r),height(r)},out{};
        CHECK(copy_damage(ref.data(),Pixels,r,a,src.data(),Pixels,a.w,out));
        for(int mode=0;mode<3;++mode){
            MockAccel m{0,mode};FrameAccelerator ac{&m,mock_rotate};
            CHECK(present(ac,dst.data(),Pixels,r,a,src.data(),Pixels,a.w,out)==
                  (mode==0?PresentPath::Accelerated:PresentPath::Software));
            CHECK(dst==ref);CHECK(m.calls==1);CHECK(ac.disabled==(mode!=0));
            CHECK(present(ac,dst.data(),Pixels,r,a,src.data(),Pixels,a.w,out)==
                  (mode==0?PresentPath::Accelerated:PresentPath::Software));
            CHECK(dst==ref);CHECK(m.calls==(mode==0?2:1));
        }
        FrameAccelerator none{};CHECK(present(none,dst.data(),Pixels,r,a,src.data(),Pixels,a.w,out)==PresentPath::Software);CHECK(dst==ref);
        MockAccel m{};FrameAccelerator ac{&m,mock_rotate};
        CHECK(present(ac,dst.data(),Pixels,r,{1,2,2,2},src.data(),Pixels,a.w,out)==PresentPath::Software);
        CHECK(m.calls==0);
        CHECK(present(ac,dst.data(),Pixels,r,a,src.data(),1,a.w,out)==PresentPath::Rejected);
        CHECK(m.calls==0);
    }
}
static void rtc_power(){
    Clock c{};
    uint8_t bytes[]={0x59,0x58,0x23};
    CHECK(clock_decode(bytes,0,c)&&c.h==23&&c.m==58&&c.s==59);
    CHECK(!clock_decode(bytes,2,c));CHECK(c.h==23&&c.m==58&&c.s==59);
    CHECK(!clock_decode(nullptr,0,c));
    bytes[0]=0x6a;CHECK(!clock_decode(bytes,0,c));bytes[0]=0x60;CHECK(!clock_decode(bytes,0,c));
    bytes[0]=0;bytes[2]=0x24;CHECK(!clock_decode(bytes,0,c));
    bytes[2]=0;bytes[1]=0;CHECK(clock_decode(bytes,0,c)&&c.h==0&&c.m==0&&c.s==0);
    CHECK(bus_mv(800)==1000);CHECK(bus_mv(0)==0);CHECK(bus_mv(65535)==81919);
    CHECK(shunt_uv(2)==5);CHECK(shunt_uv(0xfffe)==-5);CHECK(shunt_uv(0x8000)==-81920);
    CHECK(capacity_mib(2097152,512)==1024);CHECK(capacity_mib(1,0)==0);CHECK(capacity_mib(UINT64_MAX,512)==0);
    CHECK(capacity_mib(UINT64_MAX,1)==UINT32_MAX);
}
static void storage(){
    char path[80];CHECK(storage_path("/sdcard/pocketos","/apps/a.bin",path,sizeof(path)));
    CHECK(strcmp(path,"/sdcard/pocketos/apps/a.bin")==0);
    CHECK(storage_path("/sdcard/pocketos","a.txt",path,sizeof(path)));
    for(auto invalid:{"","/","//x","a/../b","../a","a/./b","a//b","a/","a\\b","a:b","a*b","a?b","a\nb","a|b",".. /x","a./b","a /b"})
        CHECK(!storage_path("/sdcard/pocketos",invalid,path,sizeof(path)));
    CHECK(!storage_path("/sdcard/pocketos","a",path,3));CHECK(!storage_path(nullptr,"a",path,sizeof(path)));
    CHECK(!storage_path("/sdcard/pocketos",nullptr,path,sizeof(path)));
}
static void audio_shared(){
    Tone t{};CHECK(!tone_begin(t,0,50));CHECK(!tone_begin(t,8001,50));CHECK(!tone_begin(t,440,0));CHECK(!tone_begin(t,440,5001));
    CHECK(tone_begin(t,440,100));CHECK(t.remaining==1600);
    std::vector<int16_t> samples(1600*2+2,1234);CHECK(tone_pcm(t,samples.data(),1000)==1000);
    CHECK(t.remaining==600);CHECK(tone_pcm(t,samples.data()+2000,1000)==600);CHECK(t.remaining==0);
    CHECK(tone_pcm(t,samples.data(),64)==0);
    for(size_t i=0;i<3200;i+=2){CHECK(samples[i]==samples[i+1]);CHECK(samples[i]>=-2048&&samples[i]<=2048);}
    CHECK(samples[3200]==1234&&samples[3201]==1234);CHECK(peak(samples.data(),3200)<=0.0625f);
    int16_t min=-32768;CHECK(peak(&min,1)==1.f);CHECK(peak(nullptr,100)==0.f);
    SharedPort p=SharedPort::Idle;CHECK(!claim(p,SharedPort::Idle));CHECK(claim(p,SharedPort::UsbHost));CHECK(!claim(p,SharedPort::Rs485));
    p=SharedPort::Idle;CHECK(claim(p,SharedPort::Rs485));CHECK(!claim(p,SharedPort::UsbHost));
    Readiness idle{};CHECK(!idle.video&&!idle.touch&&!idle.imu&&!idle.rtc&&!idle.power&&!idle.sd&&!idle.speaker&&!idle.mic&&!idle.wifi&&!idle.camera&&!idle.usb&&!idle.rs485);
}
static void radio_gate(){
    RadioGate offline;CHECK(!offline.ready(false));CHECK(offline.ready(true));
    offline.fail();CHECK(offline.failed());CHECK(!offline.ready(false));CHECK(!offline.ready(true));
    offline.fail();CHECK(!offline.ready(true));
    RadioGate next_boot;CHECK(!next_boot.failed());CHECK(next_boot.ready(true));
    Readiness local{};local.video=local.touch=local.sd=local.mic=true;
    CHECK(local.video&&local.touch&&local.sd&&local.mic&&!offline.ready(true));
}
static void board_orientation(){
    CHECK(panel_rotation(0)==0&&panel_rotation(180)==180);
    CHECK(panel_rotation(90)==270&&panel_rotation(270)==90);
    std::vector<uint16_t> logical_frame(Pixels);
    for(size_t i=0;i<Pixels;++i)logical_frame[i]=uint16_t(i);
    Rect band{};
    const auto* direct=portrait_band(logical_frame.data(),Pixels,0,{23,11,45,17},band);
    CHECK(direct==logical_frame.data()+11*PW);
    CHECK(band.x==0&&band.y==11&&band.w==PW&&band.h==17);
    for(int y=0;y<17;++y)for(int x=0;x<PW;++x)
        CHECK(direct[y*PW+x]==uint16_t((11+y)*PW+x));
    CHECK(portrait_band(logical_frame.data(),Pixels,0,{0,0,PW,PH},band)==logical_frame.data());
    CHECK(!portrait_band(logical_frame.data(),Pixels,90,{0,0,1,1},band));
    CHECK(!portrait_band(logical_frame.data(),Pixels-1,0,{0,0,1,1},band));
    CHECK(!portrait_band(logical_frame.data(),Pixels,0,{0,PH,1,1},band));
    // Manually specified raw panel corners for all user-facing orientations.
    const Point top_left[]={{0,0},{0,1279},{719,1279},{719,0}};
    const int rotations[]={0,90,180,270};
    for(int i=0;i<4;++i){
        int r=panel_rotation(rotations[i]);
        Point p=physical(r,{0,0}),q{};
        CHECK(p.x==top_left[i].x&&p.y==top_left[i].y);
        CHECK(touch(r,top_left[i],q)&&q.x==0&&q.y==0);
        CHECK(width(r)==width(rotations[i])&&height(r)==height(rotations[i]));
        // Independent, asymmetric RGB565 damage oracle. Raw panel rectangle
        // origin and all four colors are authored for each orientation.
        constexpr uint16_t rgb[]={0xf800,0x07e0,0x001f,0xffff};
        constexpr uint16_t expected[][4]={
            {0xf800,0x07e0,0x001f,0xffff}, // portrait up
            {0x07e0,0xffff,0xf800,0x001f}, // logical right => panel 270
            {0xffff,0x001f,0x07e0,0xf800}, // portrait down
            {0x001f,0xf800,0xffff,0x07e0}  // logical left => panel 90
        };
        constexpr Point starts[]={{0,0},{0,1278},{718,1278},{718,0}};
        std::vector<uint16_t> dst(Pixels+2,0xa55a);
        Rect damage{};
        CHECK(copy_damage(dst.data()+1,Pixels,r,{0,0,2,2},rgb,4,2,damage));
        CHECK(damage.x==starts[i].x&&damage.y==starts[i].y&&damage.w==2&&damage.h==2);
        for(int y=0;y<PH;++y)for(int x=0;x<PW;++x){
            int dx=x-starts[i].x,dy=y-starts[i].y;
            const uint16_t wanted=dx>=0&&dx<2&&dy>=0&&dy<2?expected[i][dy*2+dx]:0xa55a;
            if(dst[1+size_t(y)*PW+x]!=wanted)
                std::fprintf(stderr,"rotation %d pixel (%d,%d) actual=%04x expected=%04x\n",rotations[i],x,y,unsigned(dst[1+size_t(y)*PW+x]),unsigned(wanted));
            CHECK(dst[1+size_t(y)*PW+x]==wanted);
        }
        CHECK(dst.front()==0xa55a&&dst.back()==0xa55a);
    }
}
int main(){
    rotations();acceleration();rtc_power();storage();audio_shared();radio_gate();board_orientation();
    printf("Tab5 host logic: PASS (%d assertions)\n",checks);
    // Host-only CPU copy estimate. No ESP32-P4 performance claim.
    std::vector<uint16_t> src(Pixels,123),dst(Pixels);Rect out{};
    for(int r:{0,90,180,270}){
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<30;++i){src[i]=uint16_t(i);CHECK(copy_damage(dst.data(),Pixels,r,{0,0,width(r),height(r)},src.data(),Pixels,width(r),out));}
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/30;
        printf("HOST ONLY rotation=%d RGB565 %.3f ms/frame\n",r,elapsed);
    }
}
