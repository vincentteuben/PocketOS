#include "pocketos/gui.h"
#include "graphics_fixture.h"
#include <cassert>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

// Real PocketGUI component code, linked against a deterministic drawing/input
// recorder rather than a device or audio backend. All draw primitives must
// stay inside the selected viewport. This is not a hardware/visual test.
namespace {
int sw=0,sh=0,draws=0,invalidations=0;
std::vector<uint16_t> pixels;
void point(int x,int y,uint16_t color){
    assert(x>=0&&y>=0&&x<sw&&y<sh);pixels[size_t(y)*sw+x]=color;
}
void box(int x,int y,int w,int h,uint16_t color){
    assert(w>=0&&h>=0);
    if(!w||!h)return;
    assert(x>=0&&y>=0&&x+w<=sw&&y+h<=sh);
    ++draws;
    for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)point(i,j,color);
}
void screen(int w,int h){sw=w;sh=h;pixels.assign(size_t(w)*h,0);draws=0;}
}
PocketOSAppContext::PocketOSAppContext(PocketOS* os,const char* id):os_(os),app_id_(id){}
uint16_t PocketOSAppContext::rgb565(uint8_t r,uint8_t g,uint8_t b)const{return uint16_t(((r&248)<<8)|((g&252)<<3)|(b>>3));}
uint16_t PocketOSAppContext::theme_color(PocketOSThemeColor slot)const{
    const uint16_t colors[]={0xffff,0xdefb,0x7bef,0x18e3,0x041f,0x051f};return colors[unsigned(slot)];
}
int PocketOSAppContext::text_width(const char* s,PocketOSTextSize)const{return s?int(std::strlen(s))*6:0;}
int PocketOSAppContext::text_height(PocketOSTextSize)const{return 8;}
void PocketOSAppContext::text(int x,int y,PocketOSTextSize z,uint16_t ink,const char* s){box(x,y,text_width(s,z),text_height(z),ink);}
void PocketOSAppContext::fill_rect(int x,int y,int w,int h,int,uint16_t ink){box(x,y,w,h,ink);}
void PocketOSAppContext::rect(int x,int y,int w,int h,uint16_t ink){if(w&&h){box(x,y,w,1,ink);box(x,y+h-1,w,1,ink);box(x,y,1,h,ink);box(x+w-1,y,1,h,ink);}}
void PocketOSAppContext::line(int x,int y,int x1,int y1,uint16_t color){++draws;point(x,y,color);point(x1,y1,color);}
void PocketOSAppContext::fill_circle(int x,int y,int r,uint16_t color){box(x-r,y-r,2*r+1,2*r+1,color);}
void PocketOSAppContext::gui_button(int x,int y,int w,int h,const char*,bool,bool){box(x,y,w,h,0x2222);}
void PocketOSAppContext::gui_toggle(int x,int y,int w,bool){box(x,y,w,1,0x1111);}
void PocketOSAppContext::invalidate(){++invalidations;}

#include "apps/riddim/v2/player.h"
#include "apps/riddim/v2/project_codec.h"
#include <new>
#include <cmath>

namespace {
const int16_t* borrowed=nullptr;
size_t borrowed_frames=0;
bool stop_available=true,stream_available=false,queue_available=true;
std::vector<int16_t> queued;
void (*pull)(void*,int16_t*,size_t)=nullptr;void* pull_user=nullptr;
std::vector<uint8_t> saved_project;
bool capture_available=false;
void (*receive_pcm)(void*,const int16_t*,size_t,uint32_t)=nullptr;void* capture_user=nullptr;
}
uint16_t PocketOSAppContext::width()const{return uint16_t(sw);}
uint16_t PocketOSAppContext::height()const{return uint16_t(sh);}
uint32_t PocketOSAppContext::millis()const{return 1234;}
void PocketOSAppContext::clear(uint16_t color){box(0,0,sw,sh,color);}
bool PocketOSAppContext::loop_pcm(const int16_t* p,size_t n,uint32_t rate,uint8_t channels){
    assert(p&&n&&rate==16000&&channels==2&&p!=borrowed);
    borrowed=p;borrowed_frames=n;queued.clear();return true;
}
bool PocketOSAppContext::queue_pcm_loop(const int16_t* p,size_t n,uint32_t rate,uint8_t channels){
    assert(p&&p!=borrowed&&n==borrowed_frames&&rate==16000&&channels==2);
    if(!queue_available)return false;
    queued.assign(p,p+2*n);return true;
}
bool PocketOSAppContext::supports_stream_pcm()const{return stream_available;}
bool PocketOSAppContext::stream_pcm(void (*render)(void*,int16_t*,size_t),void* user){
    if(!stream_available||(!render&&!stop_available))return false;
    pull=render;pull_user=user;return true;
}
bool PocketOSAppContext::supports_capture_pcm()const{return capture_available;}
bool PocketOSAppContext::capture_pcm(void (*receive)(void*,const int16_t*,size_t,uint32_t),void* user){
    if(receive&&!capture_available)return false;
    receive_pcm=receive;capture_user=user;return true;
}
bool PocketOSAppContext::stop_pcm_loop(){if(!stop_available)return false;borrowed=nullptr;borrowed_frames=0;queued.clear();return true;}
bool PocketOSAppContext::write_file(const char* path,const void* bytes,size_t n){
    if(std::strcmp(path,"apps/riddim-v2.project"))return false;
    const auto* p=static_cast<const uint8_t*>(bytes);saved_project.assign(p,p+n);return true;
}
bool PocketOSAppContext::read_file(const char* path,void* out,size_t cap,size_t& n){
    if(!std::strcmp(path,"apps/riddim-v2.project")){
        if(saved_project.empty()||saved_project.size()>cap)return false;
        std::memcpy(out,saved_project.data(),saved_project.size());n=saved_project.size();return true;
    }
    const uint8_t wav[]={'R','I','F','F',40,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,0x80,0x3e,0,0,0,0x7d,0,0,2,0,16,0,'d','a','t','a',4,0,0,0,0,64,0,192};
    if(std::strcmp(path,"apps/riddim-sample.wav")||cap<sizeof wav)return false;
    std::memcpy(out,wav,sizeof wav);n=sizeof wav;return true;
}
namespace {
static int riddim_clamp(int value,int lo,int hi){return value<lo?lo:value>hi?hi:value;}
static void riddim_label(PocketOSAppContext& c,int x,int y,int w,int h,const char* s,uint16_t ink){
    const auto z=PocketOSTextSize::Small;
    const int tw=c.text_width(s,z),th=c.text_height(z);
    if(tw<=w-2&&th<=h)c.text(x+(w-tw)/2,y+(h-th)/2,z,ink,s);
}
#include "apps/riddim/v2/workspace.inc"
using namespace riddim_workspace;
using namespace riddim::v2;
static void tap(PocketOSAppContext& c,int x,int y){
    auto& w=*workspace;w.render(c);
    auto r=w.rect(x,y,1,1);PocketOSEvent e{};e.type=PocketOSEventType::Tap;e.x=int16_t(r.x);e.y=int16_t(r.y);
    assert(w.event(c,e));w.render(c);
}
// Isolate the actual workspace primitive composition in a tiny recorder
// viewport at a fixed 1:1 design scale. Deliberately too small for text; the
// fixture tests button/panel color, placement, overlap and action hit geometry,
// not rounded corners or real glyph rasterization.
static void test_button_fixture(PocketOSAppContext& c,Workspace& w){
    constexpr uint16_t U=0xa55a,P=0xe75d,B=0x047f;
    screen(8,5);pixels.assign(40,U);
    w.button_count=0;
    w.panel(c,1,1,6,3);
    w.button(c,3,2,3,2,"PLAY",Play,B,0xffff);
    const uint16_t expected[]={
        U,U,U,U,U,U,U,U,
        U,P,P,P,P,P,P,U,
        U,P,P,B,B,B,P,U,
        U,P,P,B,B,B,P,U,
        U,U,U,U,U,U,U,U,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected));
    assert(w.button_count==1&&w.buttons[0].action==Play);
    assert(w.buttons[0].r.contains(3,2)&&w.buttons[0].r.contains(5,3));
    assert(!w.buttons[0].r.contains(6,3)&&!w.buttons[0].r.contains(3,4));
}
static unsigned nonzero(){unsigned sum=0;for(size_t i=0;i<borrowed_frames*2;++i)sum+=borrowed[i]!=0;return sum;}
}
int main(){
    PocketOSAppContext c(nullptr,"RIDDIM");
    screen(799,480);assert(!open(c));screen(800,480);assert(open(c));auto& w=*workspace;
    assert(validateSong(w.song)==Result::Ok&&w.song.channelCount()==3);
    test_button_fixture(c,w);
    screen(800,480);w.render(c);
    tap(c,716,25);assert(w.playing&&borrowed_frames==25600&&nonzero()>100);
    const auto n=nonzero();tap(c,772,84);assert(w.song.bpm()==150&&nonzero()==n);
    stop_available=false;tap(c,716,25);assert(w.playing&&borrowed&&nonzero()==n);
    stop_available=true;tap(c,716,25);assert(!w.playing&&!borrowed);
    tap(c,216,83);assert(w.screen==SynthScreen);tap(c,330,88);assert(w.draft.synth.waveform==Waveform::Triangle);
    tap(c,710,25);assert(w.playing&&nonzero()>0);
    const auto* original=borrowed;
    const std::vector<int16_t> initial(borrowed,borrowed+2*borrowed_frames);
    const auto cutoff=w.draft.synth.cutoff_hz;
    tap(c,210,190);assert(w.draft.synth.cutoff_hz!=cutoff&&w.playing&&borrowed==original);
    assert(!queued.empty()&&queued!=initial&&std::equal(initial.begin(),initial.end(),borrowed));
    // All remaining knobs respond while the loop is running.
    const auto beforePatch=w.draft.synth;
    tap(c,360,190);tap(c,190,325);tap(c,350,325);tap(c,510,325);tap(c,680,325);
    assert(w.playing&&w.draft.synth.resonance_permille!=beforePatch.resonance_permille);
    assert(w.draft.synth.envelope.attack_ms!=beforePatch.envelope.attack_ms);
    assert(w.draft.synth.envelope.decay_ms!=beforePatch.envelope.decay_ms);
    assert(w.draft.synth.envelope.sustain_permille!=beforePatch.envelope.sustain_permille);
    assert(w.draft.synth.envelope.release_ms!=beforePatch.envelope.release_ms);
    assert(std::equal(initial.begin(),initial.end(),borrowed));
    const auto latest=queued;
    tap(c,460,88);assert(w.draft.synth.waveform==Waveform::Saw&&w.playing&&queued!=latest);
    assert(std::equal(initial.begin(),initial.end(),borrowed));
    // No queue support: safely replace with the other immutable slot.
    queue_available=false;tap(c,210,190);assert(w.playing&&borrowed!=original);
    queue_available=true;const auto* replacement=borrowed;
    const std::vector<int16_t> replaced(borrowed,borrowed+2*borrowed_frames);
    tap(c,210,190);assert(w.playing&&borrowed==replacement&&queued!=replaced);
    assert(std::equal(replaced.begin(),replaced.end(),borrowed));
    stop_available=false;tap(c,400,423);assert(w.playing&&w.screen==SynthScreen);
    stop_available=true; // Apply stops the audition before returning to the tracker.
    tap(c,400,423);assert(w.screen==Tracker&&w.song.channelCount()==4&&!w.playing&&!borrowed);
    tap(c,370,83);assert(w.screen==BankScreen);tap(c,590,125);assert(w.draft.bank.program==1);
    for(int i=0;i<15;++i){tap(c,752,70);}
    tap(c,590,345);assert(w.draft.bank.program==127);
    tap(c,120,70);assert(bankCount(w.draft.bank)==8);tap(c,120,70);assert(bankCount(w.draft.bank)==128);
    tap(c,400,423);assert(w.song.channelCount()==5);
    tap(c,530,83);assert(w.screen==SampleScreen&&w.waveform.model().available());
    tap(c,710,25);assert(w.playing&&nonzero()>0);
    const auto* sampleOriginal=borrowed;
    const std::vector<int16_t> sampleInitial(borrowed,borrowed+2*borrowed_frames);
    const auto sampleBefore=w.draft.sample;
    // Test a drag of the pitch knob during playback, not just taps.
    for(const auto type:{PocketOSEventType::DragStart,PocketOSEventType::Drag,PocketOSEventType::DragEnd}){
        PocketOSEvent e{};e.type=type;e.x=type==PocketOSEventType::DragStart?140:205;e.y=350;
        assert(w.event(c,e));w.render(c);
    }
    assert(w.playing&&w.draft.sample.pitch_semitones!=sampleBefore.pitch_semitones&&queued!=sampleInitial&&!queued.empty());
    const auto pitched=queued;
    tap(c,400,350);assert(w.playing&&w.draft.sample.gain_centidb!=sampleBefore.gain_centidb&&queued!=pitched);
    tap(c,400,280);assert(w.playing&&w.draft.sample.mode==SampleMode::Loop);
    const auto beforeRelease=queued;
    tap(c,660,350);assert(w.playing&&w.draft.sample.release_ms!=sampleBefore.release_ms&&queued!=beforeRelease);
    const auto beforeTrim=queued;
    tap(c,80,170);assert(w.playing&&w.draft.sample.start_frame>0&&queued!=beforeTrim);
    assert(borrowed==sampleOriginal&&std::equal(sampleInitial.begin(),sampleInitial.end(),borrowed));
    // Import remains blocked during playback; SELECT must detach before commit.
    tap(c,520,75);assert(!w.import_id&&w.playing);
    stop_available=false;tap(c,400,423);assert(w.screen==SampleScreen&&w.playing);
    stop_available=true;tap(c,48,25);assert(w.screen==Tracker&&!w.playing&&!borrowed);
    tap(c,530,83);assert(w.screen==SampleScreen);
    tap(c,520,75);assert(w.import_id&&w.draft.sample.end_frame==2);
    tap(c,400,280);assert(w.draft.sample.mode==SampleMode::Loop);
    tap(c,400,423);assert(w.song.channelCount()==6);
    tap(c,660,420);assert(w.screen==Keyboard);
    auto cell=w.grid.model().selection();tap(c,28,345);assert(w.grid.model().selection().row==cell.row+1);
    tap(c,710,404);assert(w.screen==Tracker);
    tap(c,386,420);assert(w.screen==Mixer);tap(c,90,302);assert(w.channel().mix.mute);
    tap(c,48,25);tap(c,214,420);assert(w.song.patternCount()==2);
    tap(c,482,420);assert(w.screen==Arrangement);tap(c,68,370);assert(w.song.orderCount()==2);
    tap(c,310,370);OrderEntry o{};assert(w.song.orderAt(0,o)==Result::Ok&&o.pattern==w.pattern_id);
    tap(c,700,370);assert(w.song.orderAt(0,o)==Result::Ok&&o.repeats==2);
    tap(c,48,25);tap(c,68,83);assert(w.screen==Project);
    tap(c,160,300);assert(!saved_project.empty());
    const auto saved_bpm=w.song.bpm();w.song.setBpm(199);tap(c,600,300);assert(w.song.bpm()==saved_bpm&&w.import_id);
    saved_project[5]^=1;w.song.setBpm(201);tap(c,600,300);assert(w.song.bpm()==201);w.song.setBpm(saved_bpm);
    screen(1280,720);w.render(c);tap(c,48,25);tap(c,216,83);w.render(c);tap(c,48,25);
    assert(validateSong(w.song)==Result::Ok);
    stream_available=true;screen(800,480);w.render(c);
    // New pattern has no events; choose earlier seeded pattern.
    tap(c,35,420);tap(c,716,25);assert(w.streaming&&w.playing&&pull);
    int16_t block[512]{};bool sound=false;
    for(unsigned i=0;i<20;++i){pull(pull_user,block,256);for(auto x:block)sound|=x!=0;}
    assert(sound&&w.player.state().mode==riddim::v2::TransportMode::Pattern);
    tap(c,386,420);assert(w.screen==Mixer);tap(c,90,302);
    pull(pull_user,block,256);w.render(c);
    assert(w.player.level(w.channel().id,w.report.master)==riddim::v2::Result::Ok);
    tap(c,48,25);tap(c,572,25);tap(c,660,420);assert(w.screen==Keyboard);
    tap(c,28,345);for(unsigned i=0;i<10;++i){pull(pull_user,block,256);w.render(c);}
    assert(w.player.state().recording);tap(c,710,25);assert(!w.playing&&!w.streaming&&!pull);
    exit(c);assert(!active&&!borrowed);
    // Hosted test owns the state and can release it; device retains buffers.
    delete workspace;workspace=nullptr;
    capture_available=true;assert(open(c));auto& rec=*workspace;
    tap(c,530,83);tap(c,705,75);assert(rec.capturing&&receive_pcm);
    int16_t captured[512];for(unsigned j=0;j<512;++j)captured[j]=int16_t(j-256);
    receive_pcm(capture_user,captured,512,16000);
    tap(c,705,75);assert(!rec.capturing&&!receive_pcm&&rec.import_id&&rec.import_asset.frames==512);
    assert(rec.import_asset.samples[0]==-256&&rec.import_asset.samples[511]==255&&rec.waveform.model().available());
    tap(c,400,423);tap(c,68,83);tap(c,160,300);assert(!saved_project.empty());
    tap(c,600,300);assert(rec.import_asset.frames==512&&rec.import_asset.samples[511]==255);
    exit(c);delete workspace;workspace=nullptr;
    assert(open(c));tap(c,530,83);tap(c,705,75);assert(receive_pcm);
    for(unsigned j=0;j<64;++j)receive_pcm(capture_user,captured,512,16000);
    workspace->render(c);assert(!receive_pcm&&workspace->import_asset.frames==32768);
    exit(c);delete workspace;workspace=nullptr;
    puts("RIDDIM V2 NATIVE WORKSPACE PASS");
}
