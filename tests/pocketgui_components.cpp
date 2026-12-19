#include "pocketos/gui.h"
#include "graphics_fixture.h"
#include <cassert>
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

using namespace pocketos;
static PocketOSEvent input(PocketOSEventType type,int x=0,int y=0){
    PocketOSEvent e{};e.type=type;e.x=int16_t(x);e.y=int16_t(y);return e;
}
struct NoteEvent {uint32_t token;unsigned note;bool pressed;};
static void note(void* user,uint32_t token,uint8_t n,bool pressed){
    static_cast<std::vector<NoteEvent>*>(user)->push_back({token,n,pressed});
}
static void trim_changed(void* user,WaveformRange r){*static_cast<WaveformRange*>(user)=r;}
struct GridLog {
    uint32_t rows=0,columns=0,cells=0,heads=0,selects=0,activates=0;
    DataGridCell last{};
};
static void grid_text(void* user,DataGridLabel kind,DataGridCell cell,char* text,size_t capacity){
    auto& l=*static_cast<GridLog*>(user);
    if(kind==DataGridLabel::Cell){assert(cell.row<l.rows&&cell.column<l.columns);++l.cells;}
    else if(kind==DataGridLabel::RowHeader){assert(cell.row<l.rows&&cell.column==UINT32_MAX);++l.heads;}
    else {assert(cell.column<l.columns&&cell.row==UINT32_MAX);++l.heads;}
    // Exercise bounded string fitting and caller that omits its terminator.
    std::memset(text,'A',capacity);
}
static DataGridStyle grid_style(void*,DataGridLabel kind,DataGridCell){
    return kind==DataGridLabel::ColumnHeader?DataGridStyle{true,true,0x07e0,0x0000}:DataGridStyle{};
}
static void grid_action(void* user,DataGridAction kind,DataGridCell cell){
    auto& l=*static_cast<GridLog*>(user);
    assert(cell.row<l.rows&&cell.column<l.columns);l.last=cell;
    if(kind==DataGridAction::Select)++l.selects;else ++l.activates;
}
static void test_waveform(PocketOSAppContext& c){
    WaveformPeak bins[]={{-32768,32767},{-200,400},{-10000,5000},{0,0}};
    WaveformModel m;
    assert(!m.available());assert(!m.set_trim({0,1}));WaveformPeak out{};
    assert(!m.peak_at(0,10,out));
    assert(!m.set_data(bins,5,4,8000)); // rejected before reading invalid count
    assert(m.set_data(bins,4,100,1000));assert(m.normalized(50)==0.5f);
    assert(m.peak_at(0,1,out)&&out.low==-32768&&out.high==32767);
    assert(m.peak_at(3,4,out)&&out.low==0&&out.high==0);
    assert(m.set_view({25,75}));assert(m.frame_at(0,11)==25&&m.frame_at(10,11)==75);
    assert(m.pixel_at(50,11)==5);
    assert(!m.set_view({75,25}));assert(m.view().start==25);
    assert(m.set_trim({10,90}));assert(m.move_marker(true,0)&&m.trim().end==11);
    assert(!m.move_marker(false,90));assert(m.trim().start==10);
    assert(m.move_marker(false,0));assert(m.move_marker(true,UINT32_MAX)&&m.trim().end==100);
    assert(m.set_playhead(100)&&!m.set_playhead(101));m.clear();assert(!m.available());
    for(const int width:{240,800,1280}){
        screen(width,135);
        PocketGUIWaveformView wave({0,0,width,135});
        wave.render(c);assert(draws>0);
        assert(wave.set_data(bins,4,100,1000));
        assert(wave.set_trim({20,80}));assert(wave.set_playhead(50));
        WaveformRange observed{};wave.set_callback(trim_changed,&observed);wave.render(c);
        assert(wave.event(c,input(PocketOSEventType::DragStart,width*8/10,20)));
        assert(wave.event(c,input(PocketOSEventType::Drag,0,20)));
        assert(wave.event(c,input(PocketOSEventType::DragEnd,0,20)));
        assert(observed.start==20&&observed.end==21);
        assert(wave.event(c,input(PocketOSEventType::KeyRight))&&observed.end==22);
        wave.set_focused(false);assert(!wave.event(c,input(PocketOSEventType::KeyRight)));
        assert(wave.set_view({60,100}));wave.render(c);
        wave.set_enabled(false);
        assert(!wave.event(c,input(PocketOSEventType::Tap,10,20)));wave.render(c);
        wave.set_enabled(true);wave.set_trim_enabled(false);
        assert(!wave.event(c,input(PocketOSEventType::KeyLeft)));wave.render(c);
    }
    screen(1,1);PocketGUIWaveformView tiny({0,0,1,1});tiny.render(c);
}
static void test_piano(PocketOSAppContext& c){
    PianoKeyboardModel m;PianoKeyRect r{};
    assert(m.set_range(60,71));assert(!m.set_range(61,61));assert(m.first()==60);
    assert(m.key_rect(61,70,100,r)&&r.x==7&&r.w==6&&r.h==60);
    assert(m.hit(9,10,70,100)==61&&m.hit(9,99,70,100)==60);
    assert(m.hit(70,0,70,100)==-1&&m.hit(-1,0,70,100)==-1);
    assert(m.set_range(61,62));assert(m.key_rect(61,40,50,r)&&r.x==0);
    assert(m.set_range(60,61));assert(m.key_rect(61,INT32_MAX,INT32_MAX,r)&&int64_t(r.x)+r.w==INT32_MAX);
    assert(m.set_range(0,127));assert(m.key_rect(127,1280,200,r));
    std::vector<NoteEvent> notes;
    m.set_callback(note,&notes);assert(m.set_range(48,72));
    assert(m.press(1,60)&&m.press(2,60)&&m.held(60));assert(m.release(1)&&m.held(60));
    assert(m.press(2,62)&&!m.held(60)&&m.held(62));m.cancel();assert(!m.held(62)&&notes.size()==6);
    notes.clear();
    for(unsigned i=1;i<=8;++i)assert(m.press(i,48+i));
    assert(!m.press(9,60));m.cancel();assert(notes.size()==16);
    for(const int width:{240,800,1280}){
        screen(width,135);PocketGUIPianoKeyboard p({0,0,width,135});
        assert(p.set_range(60,71));notes.clear();p.set_callback(note,&notes);p.render(c);
        assert(p.event(c,input(PocketOSEventType::DragStart,1,125)));
        assert(!p.set_range(61,61)); // invalid request must retain held touch and its release
        assert(p.event(c,input(PocketOSEventType::Tap,1,125)));
        p.event(c,input(PocketOSEventType::DragEnd,1,125));
        assert(notes.size()==2&&notes[0].pressed&&!notes[1].pressed&&notes[0].note==notes[1].note);
        p.set_focused(false);assert(!p.event(c,input(PocketOSEventType::KeyActivate)));
        assert(p.press(123,61)&&p.press(124,61));p.render(c);p.set_visible(false);
        assert(!p.model().held(61)&&notes.size()==6);
        p.set_visible(true);p.set_enabled(false);assert(!p.press(1,60));p.render(c);
    }
}
static void test_meters(PocketOSAppContext& c){
    LevelMeterModel m;
    assert(!m.available()&&!m.clipped());LevelMeterScale s{-9600,0,-1200,-300,200,1000,true};
    assert(m.configure(s));m.update(-1000,true,UINT32_MAX-99);
    m.update(-3000,false,20);assert(m.peak_at(100)==-1000&&m.clipped());
    assert(m.peak_at(1100)==-2000); // 1200 ms since peak, less 200 ms hold
    assert(m.peak_at(5000)==-3000);
    m.reset_peak(5000);assert(!m.clipped()&&m.peak_at(5000)==-3000);
    m.update(12345,false,5100);assert(m.level()==0&&!m.clipped());
    m.update(-99999,false,5200);assert(m.level()==-9600);
    assert(m.pixels(-4800,100)==50&&m.pixels(-100000,100)==0&&m.pixels(100,100)==100);
    assert(!m.configure({0,0,0,0,0,0,true}));assert(m.available());
    assert(m.configure({INT32_MIN,INT32_MAX,0,1,0,1,true}));assert(m.pixels(INT32_MAX,UINT32_MAX)==UINT32_MAX);
    for(const int width:{240,800,1280}){
        screen(width,135);PocketGUILevelMeter meter({0,0,width,135});
        assert(meter.configure(s,2));meter.set_labels("-96","0");meter.render(c);
        assert(meter.update(0,-1000,true,0));assert(meter.update(1,-5000,false,0));
        assert(!meter.update(2,0,false,0));meter.render(c);
        assert(meter.channel(0)->clipped()&&!meter.channel(1)->clipped());
        meter.update(0,-4000,false,100);assert(meter.tick(1200));
        meter.set_segmented(true);meter.set_orientation(PocketGUIOrientation::Horizontal);meter.render(c);
        meter.unavailable(1);meter.reset_peaks(1200);meter.render(c);assert(!meter.channel(1)->available());
    }
}
static void test_grid(PocketOSAppContext& c){
    DataGridModel m;m.dimensions(UINT32_MAX,UINT32_MAX);m.viewport(4,3);
    assert(m.select({UINT32_MAX-1,UINT32_MAX-1}));
    assert(m.top()==UINT32_MAX-4&&m.left()==UINT32_MAX-3);
    DataGridCell out{};assert(m.cell(3,2,out)&&out==m.selection());
    m.scroll_by(INT64_MIN,INT64_MIN);assert(m.top()==0&&m.left()==0);
    m.viewport(4,3);assert(m.top()==0&&m.left()==0); // same layout cannot undo user scroll
    m.scroll_by(INT64_MAX,INT64_MAX);assert(m.top()==UINT32_MAX-4);
    m.dimensions(1,1);assert(!m.valid(m.selection()));m.dimensions(0,0);assert(!m.cell(0,0,out));
    for(const int width:{240,800,1280}){
        screen(width,135);PocketGUIDataGrid grid({0,0,width,135});
        GridLog log{10000000,10000000};
        grid.model().dimensions(log.rows,log.columns);
        grid.set_geometry(60,26,30,26);grid.set_source(grid_text,grid_action,&log);grid.set_style(grid_style);
        grid.render(c);const unsigned rows=109/26,cols=unsigned(width-30)/60;
        assert(log.cells==rows*cols&&log.heads==rows+cols);
        assert(grid.event(c,input(PocketOSEventType::Tap,31,27)));
        assert(log.selects==1&&log.last.row==0&&log.last.column==0);
        assert(grid.event(c,input(PocketOSEventType::Tap,31,27)));assert(log.activates==1);
        assert(grid.event(c,input(PocketOSEventType::KeyDown)));assert(log.last.row==1);
        grid.set_read_only(true);assert(!grid.event(c,input(PocketOSEventType::KeyActivate)));
        assert(grid.event(c,input(PocketOSEventType::DragStart,100,90)));
        assert(grid.event(c,input(PocketOSEventType::Drag,31,27)));
        assert(grid.event(c,input(PocketOSEventType::Tap,31,27))); // no spurious edit while scrolling
        assert(grid.event(c,input(PocketOSEventType::DragEnd,31,27)));
        assert(grid.model().top()==2&&grid.model().left()==1&&log.activates==1);
        log.cells=0;grid.render(c);assert(log.cells==rows*cols&&grid.model().top()==2);
        grid.set_enabled(false);assert(!grid.event(c,input(PocketOSEventType::Tap,31,27)));grid.render(c);
    }
    screen(1,1);PocketGUIDataGrid tiny({0,0,1,1});tiny.model().dimensions(5,5);tiny.render(c);
}
// Exact whole-viewport expectations of the drawing recorder, not of the
// production rasterizer. Circles/text are recorded as boxes, and lines as
// endpoints. These cases isolate component primitive placement and paint order.
static void test_graphical_fixtures(PocketOSAppContext& c){
    constexpr uint16_t U=0xa55a, S=0xdefb, M=0x7bef, A=0x051f;
    // The waveform maps positive, near-zero and negative peaks to distinct
    // rows. The frame around the plot must remain completely untouched.
    screen(5,5);pixels.assign(25,U);
    PocketGUIWaveformView wave({1,1,3,3});
    wave.set_trim_enabled(false);wave.set_time_labels(false);
    const WaveformPeak bins[]={{32767,32767},{-1,-1},{-32768,-32768}};
    assert(wave.set_data(bins,3,3,8000));
    wave.render(c);
    const uint16_t expected_wave[]={
        U,U,U,U,U,
        U,A,S,S,U,
        U,M,A,M,U,
        U,S,S,A,U,
        U,U,U,U,U,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected_wave));

    // Two white keys, with the held black key overpainting both upper edges.
    // Small key heights intentionally avoid legend/border approximation.
    constexpr uint16_t W=0xffdf, K=0x2146;
    screen(10,4);pixels.assign(40,U);
    PocketGUIPianoKeyboard piano({1,1,8,2});
    assert(piano.set_range(60,62));piano.set_legends(false);
    assert(piano.press(1,61));piano.render(c);
    const uint16_t expected_held[]={
        U,U,U,U,U,U,U,U,U,U,
        U,W,W,W,A,A,W,W,W,U,
        U,W,W,W,W,W,W,W,W,U,
        U,U,U,U,U,U,U,U,U,U,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected_held));
    assert(piano.release(1));piano.render(c);
    const uint16_t expected_released[]={
        U,U,U,U,U,U,U,U,U,U,
        U,W,W,W,K,K,W,W,W,U,
        U,W,W,W,W,W,W,W,W,U,
        U,U,U,U,U,U,U,U,U,U,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected_released));

    // Six pixels of dynamic range: 2 green, 2 yellow, 1 red, 1 empty.
    // On clipping the trailing three pixels must all show danger.
    constexpr uint16_t G=0x07e0,Y=0xffe0,R=0xf800;
    screen(8,4);pixels.assign(32,U);
    PocketGUILevelMeter meter({1,1,6,2});
    meter.set_orientation(PocketGUIOrientation::Horizontal);
    meter.set_colors(G,Y,R);
    assert(meter.configure({-6,0,-4,-2,0,1,false}));
    assert(meter.update(0,-1,false,100));meter.render(c);
    const uint16_t expected_meter[]={
        U,U,U,U,U,U,U,U,
        U,G,G,Y,Y,R,S,U,
        U,G,G,Y,Y,R,S,U,
        U,U,U,U,U,U,U,U,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected_meter));
    assert(meter.update(0,-1,true,101));meter.render(c);
    const uint16_t expected_clipped[]={
        U,U,U,U,U,U,U,U,
        U,G,G,Y,R,R,R,U,
        U,G,G,Y,R,R,R,U,
        U,U,U,U,U,U,U,U,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected_clipped));

    // The smallest complete cell still leaves its bottom and right separator.
    screen(12,12);
    PocketGUIDataGrid grid({0,0,12,12});grid.set_geometry(12,12,0,0);
    grid.model().dimensions(1,1);assert(grid.model().select({0,0}));
    grid.set_focused(true);grid.render(c);
    const uint16_t expected_grid[]={
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        A,A,A,A,A,A,A,A,A,A,A,S,
        S,S,S,S,S,S,S,S,S,S,S,S,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected_grid));

    // Below the minimum knob size the fallback is a bounded surface rectangle.
    screen(5,5);pixels.assign(25,U);
    PocketGUIKnob knob({1,1,3,3});knob.render(c);
    const uint16_t expected_knob[]={
        U,U,U,U,U,
        U,S,S,S,U,
        U,S,S,S,U,
        U,S,S,S,U,
        U,U,U,U,U,
    };
    assert(graphics_test::matches_rgb565(pixels.data(),pixels.size(),sw,sh,sw,expected_knob));
}
static void test_existing_knob(PocketOSAppContext& c){
    screen(240,135);PocketGUIKnob k({0,0,100,100});k.set_label("GAIN","50%");k.set_value(0.5f);k.render(c);
    assert(k.event(c,input(PocketOSEventType::DragStart,20,20)));
    assert(k.event(c,input(PocketOSEventType::Tap,20,20)));
    assert(!k.event(c,input(PocketOSEventType::DragEnd,20,20)));
    assert(k.value()>0.59f&&k.value()<0.61f);
    assert(k.event(c,input(PocketOSEventType::DragStart,20,20)));
    assert(k.event(c,input(PocketOSEventType::Drag,30,20)));
    assert(k.event(c,input(PocketOSEventType::Tap,30,20)));
    assert(!k.event(c,input(PocketOSEventType::DragEnd,30,20)));
    assert(k.value()>0.69f&&k.value()<0.71f);
}
int main(){
    PocketOSAppContext c(nullptr,"TEST");
    test_graphical_fixtures(c);test_existing_knob(c);test_waveform(c);test_piano(c);test_meters(c);test_grid(c);
    assert(invalidations>0);
    std::puts("POCKETGUI WaveformView, PianoKeyboard, LevelMeter, DataGrid and RGB565 recorder fixtures PASS");
}
