#include "pocketos/internal.h"
#include "apps/launcher/layout.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include <set>
#include <utility>
#include "graphics_fixture.h"
#include "copy_benchmark.h"
#include <raith/include/tab5_rotate.h>
namespace {
constexpr int W=1280,H=720;
struct Harness {
    std::vector<uint16_t> fb=std::vector<uint16_t>(size_t(W)*H);
    uint32_t ms=0;
    unsigned frames=0;
    bool valid=true;
    unsigned chapters=0;
    bool spectacle_init=false;
};
Harness& h(void* p){return *static_cast<Harness*>(p);}
bool init(void*,PocketOSPlatformState* s){s->video_ready=s->touch_ready=s->serial_ready=true;return true;}
uint16_t* fb(void* p,size_t* n){*n=h(p).fb.size();return h(p).fb.data();}
void blit(void* p,int x,int y,int w,int height,const uint16_t* src,int stride){
    auto& a=h(p);
    a.valid&=x>=0&&y>=0&&w>0&&height>0&&x+w<=W&&y+height<=H&&stride==W&&src==a.fb.data()+y*W+x;
    ++a.frames;
}
void print(void* p,const char* line){
    if(!line)return;
    auto& a=h(p);
    if(std::strstr(line,"SPECTACLE | app init"))a.spectacle_init=true;
    if(std::strstr(line,"SPECTACLE | chapter "))++a.chapters;
}
void tick(PocketOS& os,Harness& a,int count){for(int i=0;i<count;++i){a.ms+=20;os.loop();}}
}
int main(){
    // A non-square, uniquely colored full fixture fixes rotation direction,
    // transposed dimensions, and every destination pixel independently.
    {
        constexpr uint16_t A=0xf800,B=0x07e0,C=0x001f,D=0xffff,E=0x0000,F=0xffe0;
        constexpr uint16_t expected_source[]={A,B,C, D,E,F};
        constexpr uint16_t expected_rotated[]={
            D,A,
            E,B,
            F,C
        };
        uint16_t source[]={0xa55a,A,B,C,D,E,F,0xa55a};
        uint16_t dest[]={0xdead,0x1234,0x1234,0x1234,0x1234,0x1234,0x1234,0xdead};
        raith_tab5_rotate_rgb565(source+1,dest+1,3,2);
        if(!graphics_test::matches_rgb565(source+1,6,3,2,3,expected_source)||
           !graphics_test::matches_rgb565(dest+1,6,2,3,2,expected_rotated)||
           source[0]!=0xa55a||source[7]!=0xa55a||
           dest[0]!=0xdead||dest[7]!=0xdead)return 19;
    }
    // Exact direct-rotation parity against the physical DSI index mapping,
    // including odd dimensions and partial edge tiles. Guard both buffers.
    for(const auto dims: {std::pair<int,int>{1,1},{35,17},{63,65},{1280,720}}){
        const int w=dims.first,h=dims.second;
        std::vector<uint16_t> src(size_t(w)*h+2,0xa55a),dst(size_t(w)*h+2,0xdead);
        for(size_t i=0;i<size_t(w)*h;++i)src[i+1]=uint16_t(i*7919u+(i>>16));
        raith_tab5_rotate_rgb565(src.data()+1,dst.data()+1,w,h);
        if(src.front()!=0xa55a||src.back()!=0xa55a||dst.front()!=0xdead||dst.back()!=0xdead)return 16;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)
            if(dst[1+size_t(x)*h+h-1-y]!=src[1+size_t(y)*w+x])return 17;
    }
    std::puts("TAB5 | direct rotation exact RGB565 mapping PASS");
    // Compare equal workloads and reject a failed DMA path. No hardware
    // throughput claim: these are deterministic selection policy tests.
    for(int mode=0;mode<3;++mode){
        Tab5CopyBenchmark b;
        unsigned n=0;
        while(!b.done()&&n++<40){
            bool dma=b.use_dma();
            b.record(dma?(mode==1?20:70):40,dma&&mode!=2);
        }
        if(!b.done()||b.use_dma()!=(mode==1))return 14;
        if(mode!=2&&(b.samples(false)!=8||b.samples(true)!=8))return 15;
    }
    Harness a;PocketOSPlatform p{};
    p.user=&a;p.video_width=W;p.video_height=H;p.button_count=0;p.init=init;
    p.millis=[](void* u){return h(u).ms;};
    p.micros=[](void* u){return h(u).ms*1000u;};
    p.video_framebuffer=fb;p.video_blit_rgb565=blit;p.console_write=print;
    PocketOS os(p);if(!os.init())return 1;
    tick(os,a,240);
    auto* s=pocketos::S(&os);
    if(s->boot_active||s->app_count!=13||std::strcmp(s->apps[s->current_app].id,"LAUNCHER")||!a.valid||!a.frames)return 2;
    for(size_t i=1;i<s->app_count;++i){
        if(!pocketos::shell_launch_app(os,s->apps[i].id))return 3;
        if(!std::strcmp(s->apps[i].id,"SPECTACLE")){
            os.set_animations_enabled(false);
            std::set<uint64_t> hashes;
            for(int chapter=0;chapter<10;++chapter){
                a.ms+=chapter==0?1000:12000;
                os.invalidate();os.loop();
                uint64_t hash=1469598103934665603ull;
                for(uint16_t word:a.fb){hash^=word;hash*=1099511628211ull;}
                hashes.insert(hash);
                // Landscape SPECTACLE uses exact integer 2x scaling.
                for(int y=0;y<H;y+=2)for(int x=0;x<W;x+=2){
                    const auto p=a.fb[y*W+x];
                    if(a.fb[y*W+x+1]!=p||a.fb[(y+1)*W+x]!=p||a.fb[(y+1)*W+x+1]!=p)return 13;
                }
            }
            if(!a.spectacle_init||a.chapters!=10||hashes.size()!=10)return 10;
            if(!pocketos::shell_launch_app(os,"LAUNCHER")||
               !pocketos::shell_launch_app(os,"SPECTACLE"))return 11;
            a.ms+=1000;os.invalidate();os.loop();
            if(a.chapters!=11)return 12;
            os.set_animations_enabled(true);
            std::puts("TAB5 SPECTACLE | ten distinct chapters and exit/relaunch PASS");
        }else tick(os,a,15);
        if(s->current_app!=static_cast<int>(i)||!a.valid)return 4;
        std::printf("TAB5 APP PASS | %s\n",s->apps[i].id);
    }
    if(!pocketos::shell_launch_app(os,"LAUNCHER"))return 5;
    tick(os,a,15);
    // The touch-only Tab5 deliberately limits the launcher to five columns.
    // Verify that swiping exposes the second page and its actual first app.
    const pocketos_launcher::Layout layout(W,H,static_cast<int>(s->app_count));
    if(layout.columns!=5||layout.rows!=2||layout.page_count!=2)return 6;
    PocketOSEvent e{};e.type=PocketOSEventType::SwipeLeft;
    pocketos::dispatch_shell_event(os,e);tick(os,a,2);
    if(s->current_app!=0)return 7;
    e.type=PocketOSEventType::Tap;
    e.x=layout.x(0)+layout.tile_width/2;e.y=layout.y(0)+layout.tile_height/2;
    pocketos::dispatch_shell_event(os,e);tick(os,a,1);
    if(std::strcmp(s->apps[s->current_app].id,"HELLO"))return 18;
    if(!pocketos::shell_launch_app(os,"LAUNCHER"))return 5;
    tick(os,a,15);
    e.type=PocketOSEventType::SwipeRight;pocketos::dispatch_shell_event(os,e);tick(os,a,2);
    e.type=PocketOSEventType::SwipeLeft;pocketos::dispatch_shell_event(os,e);tick(os,a,2);
    e.type=PocketOSEventType::Tap;
    pocketos::dispatch_shell_event(os,e);tick(os,a,1);
    if(std::strcmp(s->apps[s->current_app].id,"SPECTACLE"))return 8;
    e.type=PocketOSEventType::SwipeUp;pocketos::dispatch_shell_event(os,e);tick(os,a,15);
    if(s->current_app!=0||!a.valid)return 9;
    std::printf("TAB5 | 13 apps | %u frames | lifecycle / touch / RGB565 regions PASS\n",a.frames);
}
