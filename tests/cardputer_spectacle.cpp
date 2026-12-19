// Host integration: real PocketOS lifecycle, same target settings and Show.
#include "pocketos/internal.h"
#include "raith_pixels.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <set>
#include <cassert>
namespace {
constexpr unsigned W=240,H=135,N=W*H;
std::array<uint16_t,N> fb{};
uint32_t now=0,left=0,right=0,presents=0;
bool init(void*,PocketOSPlatformState* s){s->video_ready=s->buttons_ready=s->serial_ready=true;return true;}
void update(void*,PocketOSPlatformState* s){init(nullptr,s);s->button_left_count=left;s->button_right_count=right;}
uint32_t ms(void*){return now;}
uint32_t us(void*){return now*1000;}
uint16_t* pixels(void*,size_t* n){*n=N;return fb.data();}
void blit(void*,int x,int y,int w,int h,const uint16_t* p,int stride){
    assert(x>=0&&y>=0&&x+w<=int(W)&&y+h<=int(H)&&stride==W&&p==fb.data()+y*W+x);++presents;
}
bool active(PocketOS& os,const char* id){auto* s=pocketos::S(&os);return !s->boot_active&&!std::strcmp(s->apps[s->current_app].id,id);}
void step(PocketOS& os,unsigned n){while(n--){now+=100;os.loop();}}
uint64_t hash(){uint64_t h=1469598103934665603ull;for(auto p:fb)h=(h^p)*1099511628211ull;return h;}
}
int main(){
    // Independently authored RGB565 wire bytes, both disjoint and in-place.
    std::array<uint16_t,5> words{0x1234,0xabcd,0,0xffff,0x07e0},alias=words;
    constexpr std::array<uint8_t,10> expected_wire{
        0x12,0x34, 0xab,0xcd, 0x00,0x00, 0xff,0xff, 0x07,0xe0
    };
    std::array<uint8_t,10> wire{};
    RaithPixels::write_span(wire.data(),words.data(),words.size());
    RaithPixels::write_span(reinterpret_cast<uint8_t*>(alias.data()),alias.data(),alias.size());
    auto* bytes=reinterpret_cast<uint8_t*>(alias.data());
    assert(wire==expected_wire);
    assert(!std::memcmp(bytes,expected_wire.data(),expected_wire.size()));
    for(unsigned i=0;i<alias.size();++i){uint16_t v=uint16_t(bytes[2*i])<<8|bytes[2*i+1];alias[i]=v;}
    assert(alias==words);
    PocketOSPlatform p{};p.video_width=W;p.video_height=H;p.init=init;p.update=update;
    p.millis=ms;p.micros=us;p.video_framebuffer=pixels;p.video_blit_rgb565=blit;
    PocketOS os(p);assert(os.init());
    step(os,90);assert(active(os,"LAUNCHER"));
    const char* expected[]={"LAUNCHER","SPECTACLE","CORE","VIDEO","INPUT",
        "FOUNTAIN","HELLO","RAM","FULLSCREEN"};
    auto* state=pocketos::S(&os);
    assert(state->app_count==sizeof(expected)/sizeof(expected[0]));
    for(size_t i=0;i<state->app_count;++i)
        assert(!std::strcmp(state->apps[i].id,expected[i]));
    PocketOSAppContext resource_context(&os,"FOUNTAIN");
    for(uint32_t i=0;i<static_cast<uint32_t>(PocketOSIcon::Count);++i) {
        const auto id=pocket_os_icon_resource_id(i);
        const auto* asset=resource_context.retrieve_resource(id);
        assert(asset && asset->type==Resource::Type::Image);
        assert(asset->data==&pocket_os_icon(static_cast<PocketOSIcon>(i)));
        assert(resource_context.retrieve_resource(id)==asset);
    }
    PocketOSEvent activate{};activate.type=PocketOSEventType::KeyActivate;
    pocketos::dispatch_shell_event(os,activate);step(os,5);assert(active(os,"SPECTACLE"));
    std::set<uint64_t> hashes;
    for(unsigned chapter=0;chapter<10;++chapter){
        if(chapter)now+=12000;
        const auto before=presents;step(os,1);assert(presents>before);
        bool varied=false;for(auto v:fb)if(v!=fb[0]){varied=true;break;}
        assert(varied);hashes.insert(hash());
    }
    assert(hashes.size()==10);
    PocketOSEvent home{};home.type=PocketOSEventType::SwipeUp;
    pocketos::dispatch_shell_event(os,home);step(os,5);assert(active(os,"LAUNCHER"));
    pocketos::dispatch_shell_event(os,activate);step(os,5);assert(active(os,"SPECTACLE"));
    pocketos::dispatch_shell_event(os,home);step(os,5);assert(active(os,"LAUNCHER"));
    assert(pocketos::shell_launch_app(os,"FOUNTAIN"));step(os,5);
    assert(active(os,"FOUNTAIN"));
    const auto before=presents;step(os,5);assert(presents>before);
    pocketos::dispatch_shell_event(os,home);step(os,5);assert(active(os,"LAUNCHER"));
    std::printf("PASS | nine apps | ten distinct chapters | return/relaunch | FOUNTAIN resources | RAITH alias | %u presents\n",presents);
}
