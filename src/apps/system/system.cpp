#include "apps/app_state.h"
#include "apps/system/runtime.h"
#include "apps/system/layout.h"
#include "apps/system/video_profile.h"
#include "apps/registry/editor.h"

#if POCKET_OS_APP_SYSTEM
namespace {
using namespace pocketos_app;
using namespace pocketos_system;

// +----------------------------------------------------------------------+
// |  P O C K E T O S   /   S Y S T E M                                   |
// |  One application, one local carousel, live snapshots from services.   |
// |  No hardware register access in the renderer.                        |
// +----------------------------------------------------------------------+
constexpr uint16_t POWER_GREEN=0x2488;
constexpr uint16_t WARNING_RED=0xB904;
struct State {
    Page page=Page::Core;
    uint32_t page_mask=0;
    int list_start=0;
    pocketos_registry_ui::Editor editor{};
    bool registry_settings=false;
    bool core_detail=false;
    VideoHistory video_history{};
    VideoView video_view=VideoView::Overview;
    VideoView previous_video_view=VideoView::Overview;
};

Capabilities available(PocketOSAppContext& c){
    constexpr uint32_t cap=pocket_os_target_capabilities();
    Capabilities a{};
    a.power=POCKET_OS_SERVICE_POWER ? (cap&PocketOSCapabilityPower)!=0 && c.service_bool("POWER","ready") : false;
    // Removable media is distinct from an absent driver: keep the Storage
    // page for an empty slot and show No media until a card is mounted.
    a.storage=POCKET_OS_SERVICE_STORAGE ? (cap&PocketOSCapabilityStorage)!=0 : false;
    a.video=POCKET_OS_SERVICE_VIDEO ? (cap&PocketOSCapabilityVideo)!=0 : false;
    a.audio=POCKET_OS_SERVICE_AUDIO ? (cap&(PocketOSCapabilityAudioOut|PocketOSCapabilityAudioIn))!=0 : false;
    a.input=POCKET_OS_SERVICE_INPUT ? (cap&(PocketOSCapabilityTouch|PocketOSCapabilityButtons))!=0 : false;
    a.orientation=POCKET_OS_SERVICE_ORIENTATION ? (cap&PocketOSCapabilityOrientation)!=0 && c.service_bool("ORIENT","ready") : false;
    a.network=POCKET_OS_SERVICE_NETWORK ? (cap&PocketOSCapabilityNetwork)!=0 : false;
    a.rtc=POCKET_OS_SERVICE_DATETIME ? (cap&PocketOSCapabilityRTC)!=0 && c.service_bool("DATETIME","ready") : false;
    a.hardware=POCKET_OS_APP_HARDWARE;
    a.performance=POCKET_OS_APP_PERF;
    a.registry=true;
    a.log=POCKET_OS_SERVICE_LOGGING;
    a.applications=POCKET_OS_APP_APPMGR;
    a.theme=POCKET_OS_SERVICE_THEME;
    return a;
}
Catalogue refresh(PocketOSAppContext& c,State& s){
    const Catalogue pages=catalogue(available(c));
    uint32_t mask=0;
    for(int i=0;i<pages.count;++i)mask|=uint32_t(1)<<static_cast<unsigned>(pages.at(i));
    if(mask!=s.page_mask){
        c.cancel_page_slide();
        s.page_mask=mask;
        if(pages.index(s.page)<0){s.page=Page::Core;s.list_start=0;}
    }
    return pages;
}
const char* title(Page page){
    constexpr const char* names[]={"Core","Memory","Power","Storage","Video","Audio","Input",
        "Orientation","Gyroscope","Accelerometer","Network","RTC","Hardware","Performance",
        "Registry","Log","Applications","Theme"};
    const unsigned i=static_cast<unsigned>(page);
    return i<sizeof(names)/sizeof(names[0])?names[i]:"Core";
}

uint16_t bg(PocketOSAppContext& c){return c.theme_color(BG0);}
uint16_t surface(PocketOSAppContext& c){return c.theme_color(BG1);}
uint16_t ink(PocketOSAppContext& c){return c.theme_color(STD1);}
uint16_t muted(PocketOSAppContext& c){return c.theme_color(STD0);}
uint16_t accent(PocketOSAppContext& c){return c.theme_color(ACC1);}
void paint(PocketOSAppContext& c,Rect r,int radius,uint16_t color){
    if(r.w<=0||r.h<=0)return;
    c.ui_round_rect(r.x,r.y,r.w,r.h,clamp(radius,0,smaller(r.w,r.h)/2),color);
}
void flat(PocketOSAppContext& c,Rect r,uint16_t color){
    if(r.w>0&&r.h>0)c.fill_rect(r.x,r.y,r.w,r.h,0,color);
}
// Height and width fit are local to the same layout on all target resolutions.
// A list row is left-aligned while the oversized instruments are centred.
void label(PocketOSAppContext& c,Rect box,const char* text,int height,uint16_t color,bool center=true,bool right=false){
    if(box.w<=0||box.h<=0)return;
    height=clamp(height,1,box.h);
    char fitted[96];snprintf(fitted,sizeof(fitted),"%s",text?text:"");
    // The dedicated clock outlines are not the PocketOS UI face. Normal
    // uses the canonical 32px atlas at every requested height.
    const auto size=PocketOSTextSize::Normal;
    size_t n=strlen(fitted);
    // Avoid tiny type on long values. Reduce moderately, then clip to width.
    const int min_height=larger(1,height/2);
    // Width at a scaled height is monotonic for the Normal atlas. The
    // binary search chooses exactly the same largest fitting height as the
    // old decrement loop, without a long walk on high-resolution screens.
    int width=c.text_width_at_height(fitted,size,height);
    if(width>box.w&&height>min_height){
        int low=min_height,high=height;
        while(low<high){
            const int mid=low+(high-low+1)/2;
            if(c.text_width_at_height(fitted,size,mid)<=box.w)low=mid;
            else high=mid-1;
        }
        height=low;width=c.text_width_at_height(fitted,size,height);
    }
    while(n&&width>box.w){fitted[--n]=0;width=c.text_width_at_height(fitted,size,height);}
    if(!n)return;
    const int spare=box.w-width;
    const int x=box.x+(center?spare/2:right?spare:0);
    c.text_at_height(x,box.y+(box.h-height)/2,size,height,color,fitted);
}
void button(PocketOSAppContext& c,Rect box,const char* text,int height,bool active){
    paint(c,box,larger(1,box.h/6),surface(c));
    label(c,box.inset(2),text,height,active?ink(c):muted(c));
}
Rect row(Rect b,int i,int count){
    const int a=b.h*i/count,d=b.h*(i+1)/count;
    return {b.x,b.y+a,b.w,d-a};
}
Rect column(Rect b,int i,int count){
    const int a=b.w*i/count,d=b.w*(i+1)/count;
    return {b.x+a,b.y,d-a,b.h};
}
void metric(PocketOSAppContext& c,Rect box,const char* label_text,const char* value,int font){
    label(c,row(box,0,3),label_text,font,muted(c));
    const Rect val{box.x,box.y+box.h/3,box.w,box.h-box.h/3};
    label(c,val,value,smaller(val.h*3/4,font*3),ink(c));
}
void hbar(PocketOSAppContext& c,Rect box,int pct,uint16_t color){
    paint(c,box,box.h/2,surface(c));
    if(pct<=0)return;
    const int fill=box.w*clamp(pct,0,100)/100;
    paint(c,{box.x,box.y,fill,box.h},smaller(box.h,fill)/2,color);
}
void meter(PocketOSAppContext& c,const Layout& l,MeterKind kind,int percent,const char* caption,uint16_t color){
    const MeterLayout m=meter_layout(l.body,kind);
    const Rect b=m.shell;
    if(b.w<4||b.h<4)return;
    const int r=larger(1,b.w/12);
    // V1.0 chip: side contacts; the battery and SD card use the same well.
    if(kind==MeterKind::Battery)paint(c,m.terminal,r,ink(c));
    if(kind==MeterKind::Chip){
        for(int i=0;i<7;++i){
            const int y=b.y+(2*i+1)*b.h/14;
            const int h=larger(1,b.h/18);
            flat(c,{b.x-r,y-h/2,b.w+2*r,h},muted(c));
        }
    }
    paint(c,b,r,ink(c));
    if(kind==MeterKind::SD){
        const int corner=b.w/4;
        // The SD card has a clipped outer corner, light/dark inner housing,
        // and five muted contacts above the separate free-space well.
        const Rect inside=b.inset(r);
        flat(c,inside,surface(c));
        for(int y=0;y<corner;++y){
            const int cut=corner-y;
            flat(c,{b.x+b.w-cut,b.y+y,cut,1},bg(c));
            if(y>=r&&cut+r<b.w)
                flat(c,{b.x+b.w-cut-r,b.y+y,r,1},ink(c));
        }
        const int span=larger(1,b.w-corner-r*2);
        for(int i=0;i<5;++i){
            const int x=inside.x+i*span/5;
            paint(c,{x,b.y+r,larger(1,span/9),larger(1,b.h/7)},larger(1,r/4),muted(c));
        }
    }
    flat(c,m.well,surface(c));
    if(percent>=0)flat(c,meter_fill(m.well,percent),color);
    char value[16];if(percent>=0)snprintf(value,sizeof(value),"%d%%",percent);else snprintf(value,sizeof(value),"--");
    // Neutral label background remains legible across both fill boundaries,
    // themes, custom accent colors, and low battery warning states.
    // Approved reference is a 66x29 plate within the 80px well, not
    // a square covering most of the instrument. Maintain its proportion
    // on narrow/portrait displays and centre on the shell (also for SD).
    const int number_h=smaller(m.well.h,l.scale(29));
    const int pad=larger(1,m.well.w*7/80);
    const Rect number{m.well.x+pad,
        clamp(b.y+(b.h-number_h)/2,m.well.y,m.well.y+m.well.h-number_h),
        larger(0,m.well.w-2*pad),number_h};
    paint(c,number,l.scale(4),bg(c));
    label(c,number,value,l.font(20),ink(c));
    label(c,m.label,caption,l.font(10),muted(c));
}

void metric_card(PocketOSAppContext& c,const Layout& l,Rect box,
                 const char* name,const char* value){
    paint(c,box,l.scale(5),surface(c));
    const Rect inside=box.inset(l.scale(7));
    label(c,row(inside,0,3),name,l.font(10),muted(c),false);
    Rect digits{inside.x,inside.y+inside.h/3,inside.w,inside.h-inside.h/3};
    label(c,digits,value,l.font(18),ink(c),false);
}
void core(PocketOSAppContext& c,const Layout& l){
    char value[24];
    const float workload=c.service_float("SYSINFO","workload_pct");
    snprintf(value,sizeof(value),"%.1f%%",workload);
    label(c,l.ref(18,42,324,25),"KERNEL WORKLOAD",l.font(12),muted(c));
    label(c,l.ref(18,67,324,54),value,l.font(46),ink(c));
    hbar(c,l.ref(22,126,316,18),static_cast<int>(workload),accent(c));
    const char* names[]={"Drivers","Services","Apps","Target FPS"};
    const int values[]={c.service_int("SYSINFO","driver_count"),c.service_int("SYSINFO","service_count"),
        c.service_int("SYSINFO","app_count"),c.service_int("SYSINFO","target_fps")};
    for(int i=0;i<4;++i){
        snprintf(value,sizeof(value),"%d",values[i]);
        metric_card(c,l,column(l.ref(18,149,324,54),i,4).inset(l.scale(2)),names[i],value);
    }

}
void core_details(PocketOSAppContext& c,const Layout& l){
    char values[7][80]={};
    snprintf(values[0],sizeof(values[0]),"PocketOS %s",c.service_string("SYSINFO","version","--"));
    snprintf(values[1],sizeof(values[1]),"Uptime %lu s | App %s",(unsigned long)(static_cast<uint32_t>(c.service_int("SYSINFO","uptime_ms"))/1000),c.service_string("SYSINFO","current_app","--"));
    const int mhz=c.service_int("SYSINFO","cpu_mhz");
    if(mhz>0)snprintf(values[2],sizeof(values[2]),"%d MHz | %d cores",mhz,c.service_int("SYSINFO","cpu_cores",1));
    else snprintf(values[2],sizeof(values[2]),"CPU clock unknown");
    const char* modes[]={"One tick","Sleepy core","No brakes"};
    const int mode=clamp(c.service_int("SYSINFO","core_mode"),0,2);
    snprintf(values[3],sizeof(values[3]),"%s | Animations %s",modes[mode],c.service_bool("SYSINFO","animations")?"ON":"OFF");
    snprintf(values[4],sizeof(values[4]),"Owner: %s",c.service_string("IDENTITY","owner","--"));
    snprintf(values[5],sizeof(values[5]),"Address: %s",c.service_string("IDENTITY","address","--"));
    snprintf(values[6],sizeof(values[6]),"Registry errors: %d",c.service_int("SYSINFO","registry_rejected"));
    for(int i=0;i<7;++i){
        Rect r=row(l.body,i,7).inset(1);paint(c,r,l.scale(4),surface(c));
        label(c,r.inset(l.scale(4)),values[i],l.font(11),ink(c),false);
    }
}
void memory(PocketOSAppContext& c,const Layout& l){
    const int used=c.service_int("SYSINFO","state_bytes",-1);
    const int capacity=c.service_int("SYSINFO","state_capacity",-1);
    const int framebuffer=c.service_int("SYSINFO","framebuffer_bytes",0);
    char text[64];
    if(used<0||capacity<=0)snprintf(text,sizeof(text),"PocketOS state unavailable");
    else snprintf(text,sizeof(text),"State %d/%d KiB | FB %d KiB",used/1024,capacity/1024,framebuffer/1024);
    meter(c,l,MeterKind::Chip,fraction_percent(used,capacity),text,accent(c));
    const int heap_total=c.service_int("SYSINFO","heap_total_bytes",-1),heap_free=c.service_int("SYSINFO","heap_free_bytes",-1);
    if(heap_total>0&&heap_free>=0&&heap_free<=heap_total){
        snprintf(text,sizeof(text),"Allocatable heap: %d/%d KiB free",heap_free/1024,heap_total/1024);
        label(c,l.ref(18,204,324,9),text,l.font(8),muted(c));
    }
}
void power(PocketOSAppContext& c,const Layout& l){
    int pct=c.service_int("POWER","percent",-1);
    if(pct<0||pct>100)pct=-1;
    const int mv=c.service_int("POWER","mv",-1);
    const char* source=c.service_bool("POWER","charging")?"Charging":c.service_string("POWER","source","Unknown");
    if(strcmp(source,"UNKNOWN")==0)source="Unknown power source";
    char text[48];
    if(mv<0)snprintf(text,sizeof(text),"%s",source);
    else snprintf(text,sizeof(text),"%d.%02d V | %s",mv/1000,(mv%1000)/10,source);
    meter(c,l,MeterKind::Battery,pct,text,pct>=0&&pct<20?WARNING_RED:POWER_GREEN);
}
void storage(PocketOSAppContext& c,const Layout& l){
    const bool ready=c.service_bool("STORAGE","ready");
    const int free=c.service_int("STORAGE","free_mb",-1),total=c.service_int("STORAGE","total_mb",-1);
    const int percent=ready?fraction_percent(free,total):-1;
    char text[64];
    if(!ready)snprintf(text,sizeof(text),"No media");
    else if(percent<0&&free>=0&&total<=0)snprintf(text,sizeof(text),"Free %d MiB | Total unknown",free);
    else if(percent<0)snprintf(text,sizeof(text),"Free space unavailable");
    else snprintf(text,sizeof(text),"Free %d / %d MiB",free,total);
    if(ready&&percent<0&&total>0)snprintf(text,sizeof(text),"%d MiB | Free space unknown",total);
    meter(c,l,MeterKind::SD,percent,text,accent(c));
}
// A retained scene key is a collision-free description of every visible
// value. No extra framebuffer, large app-local storage, or hardware dependency.
// Per-page retention already invalidates on overlapping SILK overlays,
// orientation changes, animation, and raw framebuffer access.
struct VideoScene {
    uint32_t fps=0,frame=0,scale=0;
    int brightness=0,width=0,height=0,orientation=0;
    uint16_t heights[VideoHistory::length]={};
    uint32_t key[24]={};
};

VideoScene video_scene(PocketOSAppContext& c,const Layout& l,const State& s,
                       int index,int count){
    VideoScene v{};
    v.fps=s.video_history.fps;v.frame=s.video_history.latest();
    v.scale=s.video_history.scale();
    v.brightness=c.service_int("VIDEO","brightness");
    v.width=c.service_int("VIDEO","width",c.width());
    v.height=c.service_int("VIDEO","height",c.height());
    v.orientation=c.service_int("VIDEO","orientation");
    const Rect plot=l.ref(18,136,324,67).inset(l.scale(6));
    const int thickness=smaller(l.scale(3),larger(1,plot.h/4));
    for(int i=0;i<VideoHistory::length;++i)
        v.heights[i]=static_cast<uint16_t>(s.video_history.offset(i,plot.h-thickness,v.scale));
    v.key[0]=0x5359564f; // "SYVO", distinct from other retained regions
    v.key[1]=uint32_t(bg(c))|(uint32_t(surface(c))<<16);
    v.key[2]=uint32_t(ink(c))|(uint32_t(muted(c))<<16);
    v.key[3]=uint32_t(accent(c))|(uint32_t(index)<<16)|(uint32_t(count)<<24);
    v.key[4]=v.fps;v.key[5]=v.frame;v.key[6]=v.scale;
    v.key[7]=static_cast<uint32_t>(v.brightness);
    v.key[8]=static_cast<uint32_t>(v.width);v.key[9]=static_cast<uint32_t>(v.height);
    v.key[10]=static_cast<uint32_t>(v.orientation);
    for(int i=0;i<VideoHistory::length;i+=2)
        v.key[11+i/2]=uint32_t(v.heights[i])|(uint32_t(v.heights[i+1])<<16);
    return v;
}

void video(PocketOSAppContext& c,const Layout& l,const VideoScene& v){
    char value[64];snprintf(value,sizeof(value),"%lu.%lu FPS",
        (unsigned long)(v.fps/10),(unsigned long)(v.fps%10));
    label(c,l.ref(18,42,324,57),value,l.font(42),ink(c));
    snprintf(value,sizeof(value),"%lu.%lu ms | %d%% brightness",
        (unsigned long)(v.frame/10),(unsigned long)(v.frame%10),v.brightness);
    label(c,l.ref(18,99,324,19),value,l.font(13),muted(c));
    snprintf(value,sizeof(value),"%dx%d | %d DEG | 0-%lu ms",v.width,v.height,
        v.orientation,(unsigned long)(v.scale/10));
    label(c,l.ref(18,118,324,14),value,l.font(10),muted(c));
    const Rect graph=l.ref(18,136,324,67);
    paint(c,graph,l.scale(6),surface(c));
    const Rect plot=graph.inset(l.scale(6));
    if(plot.w<4||plot.h<4)return;
    for(int line=1;line<=3;++line){
        const int y=plot.y+plot.h*line/4;
        c.line(plot.x,y,plot.x+plot.w-1,y,muted(c));
    }
    const int thickness=smaller(l.scale(3),larger(1,plot.h/4));
    const int span=plot.h-thickness;
    const auto point_y=[&](int i){return larger(plot.y,plot.y+span-1-v.heights[i]);};
    for(int i=1;i<VideoHistory::length;++i){
        const int x0=plot.x+(i-1)*(plot.w-1)/(VideoHistory::length-1);
        const int x1=plot.x+i*(plot.w-1)/(VideoHistory::length-1);
        for(int t=0;t<thickness;++t)c.ui_line(x0,point_y(i-1)+t,x1,point_y(i)+t,accent(c));
    }
}

struct TimingStage {const char* title;const char* key;};
struct TimingTable {const char* title;const TimingStage* stages;int count;};
constexpr TimingStage frame_stages[]={
    {"Total","total"},{"App draw/update","app"},{"SILK","silk"},{"Present","present"},{"Other","other"}};
constexpr TimingStage loop_stages[]={
    {"Platform","platform"},{"Console","console"},{"Drivers","driver"},{"Services","service"},{"Pre-draw","pre_draw"}};
constexpr TimingStage renderer_stages[]={
    {"RASTA","rasta"},{"KEHMRA","kehmra"},{"FENIX","fenix"},{"Clear/copy","clear_copy"},{"App other","app_other"}};
constexpr TimingStage present_stages[]={
    {"Rotate","rotate"},{"Copy","copy"},{"Cache","cache"},{"Submit","submit"},{"DMA wait","dma_wait"},{"Present other","present_other"}};
constexpr TimingStage workload_stages[]={
    {"P95 frame (ms)",""},{"P99 frame (ms)",""},{"Changed pixels",""},{"Rotated pixels",""},{"Diff (ms)",""},{"Shadow (ms)",""}};
constexpr TimingTable timing_table(VideoView view){
    switch(view){
    case VideoView::Frame:return {"Frame (ms)",frame_stages,5};
    case VideoView::Loop:return {"Loop (ms)",loop_stages,5};
    case VideoView::Renderer:return {"App (ms)",renderer_stages,5};
    case VideoView::Present:return {"Present (ms)",present_stages,6};
    case VideoView::Workload:return {"Workload",workload_stages,6};
    default:return {"",nullptr,0};
    }
}

// Read the single VIDEO-service snapshot; unsupported stages remain -1, not
// zero. Values are signed microseconds, formatted losslessly as milliseconds.
struct ProfileScene {
    uint32_t magic;
    uint16_t colors[5];
    uint8_t view,index,count,mode;
    int8_t path;
    int32_t samples,orientation;
    char app[24];
    int32_t values[6][3];
};
static_assert(sizeof(ProfileScene)<=128,"retained profiler scene key capacity");

ProfileScene profile_scene(PocketOSAppContext& c,VideoView view,int index,int count){
    ProfileScene scene;
    memset(&scene,0,sizeof(scene));
    scene.magic=0x53595650; // "SYVP"
    scene.view=static_cast<uint8_t>(view);
    scene.index=static_cast<uint8_t>(index);scene.count=static_cast<uint8_t>(count);
    scene.mode=static_cast<uint8_t>(clamp(c.service_int("VIDEO","profile_mode"),0,2));
    scene.samples=c.service_int("VIDEO","profile_samples",0);
    // A user mode write precedes the next VIDEO service update. Never label
    // an old mode's snapshot with the new mode during that short interval.
    const int snapshot_mode=c.service_int("VIDEO","profile_snapshot_mode",-1);
    if(snapshot_mode>=0&&snapshot_mode!=scene.mode)scene.samples=-1;
    scene.orientation=c.service_int("VIDEO","profile_orientation",-1);
    scene.path=static_cast<int8_t>(clamp(c.service_int("VIDEO","profile_rotate_path",-1),-1,2));
    snprintf(scene.app,sizeof(scene.app),"%s",c.service_string("VIDEO","profile_app","--"));
    scene.colors[0]=bg(c);scene.colors[1]=surface(c);scene.colors[2]=ink(c);
    scene.colors[3]=muted(c);scene.colors[4]=accent(c);
    const auto table=timing_table(view);
    if(view==VideoView::Workload){
        // Pacing history spans the last 128 attempts even across present routes.
        if(scene.samples>=0)scene.samples=c.service_int("VIDEO","profile_history_samples",0);
        const char* keys[]={"profile_p95_us","profile_p99_us","profile_changed_permille","profile_rotated_permille","profile_diff_us","profile_shadow_us"};
        for(int i=0;i<6;++i)scene.values[i][0]=scene.samples>0?c.service_int("VIDEO",keys[i],-1):-1;
        return scene;
    }
    constexpr const char* suffixes[]={"_us","_avg_us","_peak_us"};
    for(int i=0;i<table.count;++i)for(int j=0;j<3;++j){
        char key[40];snprintf(key,sizeof(key),"profile_%s%s",table.stages[i].key,suffixes[j]);
        scene.values[i][j]=scene.samples>0?c.service_int("VIDEO",key,-1):-1;
    }
    return scene;
}

Rect profile_column(Rect r,int index){
    // Left 40% for stage, remaining 60% split into three equal values.
    const int offsets[]={0,2,3,4,5};
    const int x0=r.w*offsets[index]/5,x1=r.w*offsets[index+1]/5;
    return {r.x+x0,r.y,x1-x0,r.h};
}
void profile_caption(PocketOSAppContext& c,const Layout& l,const ProfileScene& scene){
    const char* modes[]={"Live","Last app","Launcher"};
    char caption[80];
    if(scene.samples<0)snprintf(caption,sizeof(caption),"%s | Waiting",modes[scene.mode]);
    else if(scene.samples==0)snprintf(caption,sizeof(caption),"%s | No samples",modes[scene.mode]);
    else if(scene.orientation<0)snprintf(caption,sizeof(caption),"%s | %s | %ld samples",
        modes[scene.mode],scene.app,(long)scene.samples);
    else snprintf(caption,sizeof(caption),"%s | %s | %ld DEG | %ld samples",
        modes[scene.mode],scene.app,(long)scene.orientation,(long)scene.samples);
    flat(c,profile_source(l),bg(c)); // erase all previous label pixels
    button(c,profile_source(l),caption,l.font(11),true);
}
void profile_row(PocketOSAppContext& c,const Layout& l,const ProfileScene& scene,int i){
    const auto table=timing_table(static_cast<VideoView>(scene.view));
    const Rect r=row(l.ref(18,82,324,121),i,table.count).inset(1);
    flat(c,r,surface(c));
    const char* name=table.stages[i].title;
    if(scene.samples>0&&scene.view==static_cast<uint8_t>(VideoView::Present)&&i==0){
        if(scene.path==1)name="Rotate CPU";
        else if(scene.path==2)name="Rotate PPA";
        else if(scene.path==0)name="Rotate (none)";
    }
    label(c,profile_column(r,0).inset(1),name,l.font(11),ink(c),false);
    if(scene.view==static_cast<uint8_t>(VideoView::Workload)){
        char value[20];workload_value(value,sizeof(value),i,scene.values[i][0]);
        const int x=profile_column(r,1).x;
        label(c,Rect{x,r.y,r.x+r.w-x,r.h}.inset(1),value,l.font(11),scene.values[i][0]<0?muted(c):ink(c));
    }else for(int j=0;j<3;++j){
        char value[20];timing_value(value,sizeof(value),scene.values[i][j]);
        label(c,profile_column(r,j+1).inset(1),value,l.font(11),
            scene.values[i][j]<0?muted(c):ink(c));
    }
}
void video_profile(PocketOSAppContext& c,const Layout& l,const ProfileScene& scene){
    const auto table=timing_table(static_cast<VideoView>(scene.view));
    profile_caption(c,l,scene);
    const Rect head=l.ref(18,64,324,16);
    if(scene.view==static_cast<uint8_t>(VideoView::Workload)){
        label(c,profile_column(head,0).inset(1),table.title,l.font(11),muted(c),false);
        const int x=profile_column(head,1).x;
        label(c,Rect{x,head.y,head.x+head.w-x,head.h}.inset(1),"Value",l.font(11),muted(c));
    }else{
        const char* headings[]={table.title,"Last","Avg","Peak"};
        for(int i=0;i<4;++i)
            label(c,profile_column(head,i).inset(1),headings[i],l.font(11),muted(c),i!=0);
    }
    for(int i=0;i<table.count;++i)profile_row(c,l,scene,i);
}
void update_profile_rows(PocketOSAppContext& c,const Layout& l,const ProfileScene& old,const ProfileScene& scene){
    if(old.samples!=scene.samples||old.orientation!=scene.orientation||strcmp(old.app,scene.app))
        profile_caption(c,l,scene);
    const auto table=timing_table(static_cast<VideoView>(scene.view));
    for(int i=0;i<table.count;++i)
        if((old.values[i][0]!=scene.values[i][0]||old.values[i][1]!=scene.values[i][1]||old.values[i][2]!=scene.values[i][2])||
            (i==0&&scene.view==static_cast<uint8_t>(VideoView::Present)&&((old.samples>0)!=(scene.samples>0))))
            profile_row(c,l,scene,i);
}

const char* video_action(VideoView view){
    switch(view){
    case VideoView::Overview:return "Profiler >";
    case VideoView::Frame:return "Loop >";
    case VideoView::Loop:return "Renderer >";
    case VideoView::Renderer:return "Present >";
    case VideoView::Present:return "Workload >";
    case VideoView::Workload:return "Overview";
    default:return "Profiler >";
    }
}
Rect audio_volume_bar(const Layout& l){return l.ref(36,86,288,18);}
void audio(PocketOSAppContext& c,const Layout& l){
    const int volume=c.service_int("AUDIO","volume",0);
    const int mic=clamp(static_cast<int>(c.service_float("AUDIO","mic_level")*100.0f),0,100);
    char value[32];
    snprintf(value,sizeof(value),"Volume %d%%%s",volume,c.service_bool("AUDIO","muted")?" (muted)":"");
    label(c,l.ref(36,42,288,40),value,l.font(22),ink(c));
    hbar(c,audio_volume_bar(l),volume,accent(c));
    const bool input=(pocket_os_target_capabilities()&PocketOSCapabilityAudioIn)!=0;
    if(input)snprintf(value,sizeof(value),"Mic %d%%",mic);
    else snprintf(value,sizeof(value),"Output only");
    label(c,l.ref(36,112,288,40),value,l.font(19),ink(c));
    if(input)hbar(c,l.ref(36,158,288,18),mic,accent(c));
}
void input(PocketOSAppContext& c,const Layout& l){
    const bool touch=c.service_bool("INPUT","touch_ready"),touching=c.service_bool("INPUT","touching");
    Rect b=l.body;
    if(touch){
        const Rect touchbox=l.ref(70,42,220,104);
        paint(c,touchbox,smaller(20,touchbox.h/6),surface(c));
        const int radius=larger(1,smaller(touchbox.w,touchbox.h)/(touching?15:30));
        const int x=touchbox.x+radius+clamp(c.service_int("INPUT","x"),0,c.width())*larger(0,touchbox.w-1-2*radius)/larger(1,c.width());
        const int y=touchbox.y+radius+clamp(c.service_int("INPUT","y"),0,c.height())*larger(0,touchbox.h-1-2*radius)/larger(1,c.height());
        c.ui_fill_circle(x,y,radius,accent(c));
        b=l.ref(18,151,324,52);
    }
    char value[32];snprintf(value,sizeof(value),"%d",c.service_int("INPUT","total_presses"));
    metric(c,column(b,0,2),"Presses",value,l.tokens.small_font);
    snprintf(value,sizeof(value),"%d",c.service_int("INPUT","button_count"));
    metric(c,column(b,1,2),"Buttons",value,l.tokens.small_font);
}
void orientation(PocketOSAppContext& c,const Layout& l){
    Rect b=l.body;
    const bool landscape=c.service_bool("ORIENT","landscape");
    const int side=smaller(b.w*3/4,b.h*3/4);
    const int w=landscape?side:side*3/5,h=landscape?side*3/5:side;
    const Rect device{b.x+(b.w-w)/2,b.y+(b.h*3/4-h)/2,w,h};
    const int border=larger(1,side/16);
    paint(c,device,border*2,ink(c));
    paint(c,device.inset(border),border,accent(c));
    const int rotation=c.service_int("ORIENT","rotation");
    const int radius=larger(1,border/3);
    int mark_x=device.x+device.w/2,mark_y=device.y+device.h/2;
    if(rotation==90)mark_x=device.x+device.w-border/2;
    else if(rotation==180)mark_y=device.y+device.h-border/2;
    else if(rotation==270)mark_x=device.x+border/2;
    else mark_y=device.y+border/2;
    c.ui_fill_circle(mark_x,mark_y,radius,bg(c));
    char value[48];snprintf(value,sizeof(value),"%s | %d DEG | %s",c.service_string("ORIENT","mode","--"),rotation,c.service_bool("ORIENT","locked")?"Locked":"Auto");
    label(c,row(b,3,4),value,l.tokens.normal_font,ink(c));
}
void axes(PocketOSAppContext& c,const Layout& l,bool gyro){
    const char* const rotations[]={"gx","gy","gz"};
    const char* const acceleration[]={"ax","ay","az"};
    const char* const axes[]={"X","Y","Z"};
    const auto* const* keys=gyro?rotations:acceleration;
    const float range=gyro?256.0f:2.0f;
    for(int i=0;i<3;++i){
        Rect col=column(l.body,i,3);
        const float value=c.service_float("ORIENT",keys[i]);
        label(c,row(col,0,6),axes[i],l.tokens.normal_font,ink(c));
        Rect bar{col.x+col.w/3,col.y+col.h/6,larger(1,col.w/3),col.h*2/3};
        paint(c,bar,bar.w/2,surface(c));
        int delta=static_cast<int>((value/range)*bar.h/2);
        delta=clamp(delta,-bar.h/2,bar.h/2);
        const int middle=bar.y+bar.h/2;
        flat(c,{bar.x,delta>=0?middle-delta:middle,bar.w,delta>=0?delta:-delta},accent(c));
        c.line(bar.x,middle,bar.x+bar.w-1,middle,muted(c));
        char text[28];snprintf(text,sizeof(text),"%+.1f %s",value,gyro?"deg/s":"g");
        label(c,row(col,5,6),text,l.tokens.small_font,ink(c));
    }
}
void network(PocketOSAppContext& c,const Layout& l){
#if POCKET_OS_WEB_NETWORK
    label(c,row(l.body,0,3),c.service_int("NETWORK","browser_online")==1?"Browser online":"Browser offline",l.tokens.large_font,ink(c));
    label(c,row(l.body,1,3),"Internet reachability not verified",l.tokens.normal_font,muted(c));
    label(c,row(l.body,2,3),"WiFi scan unavailable in browser",l.tokens.small_font,muted(c));
    return;
#endif
    const int count=c.service_int("NETWORK","count");
    const int rssi=c.service_int("NETWORK","rssi");
    const bool scanning=c.service_bool("NETWORK","scanning");
    Rect b=row(l.body,0,2);b.x+=b.w/4;b.w/=2;
    for(int i=0;i<4;++i){
        Rect bar=column(b,i,4).inset(larger(1,b.w/40));
        const int h=bar.h*(i+1)/4;
        bar.y+=bar.h-h;bar.h=h;
        const bool strong=count>0&&rssi>=-90+i*12;
        paint(c,bar,smaller(bar.w,bar.h)/5,strong?accent(c):surface(c));
    }
    char value[50];
    if(scanning)snprintf(value,sizeof(value),"Scanning...");
    else if(count>0)snprintf(value,sizeof(value),"%d networks | %d dBm",count,rssi);
    else snprintf(value,sizeof(value),"No networks scanned");
    label(c,row(l.body,2,4),value,l.tokens.normal_font,ink(c));
    label(c,row(l.body,3,4),count?c.service_string("NETWORK","ssid","-"):"WiFi",l.tokens.small_font,muted(c));
}
void rtc(PocketOSAppContext& c,const Layout& l){
    label(c,l.ref(18,49,324,91),c.service_string("DATETIME","hhmmss","--:--:--"),l.font(55),ink(c));
    char date[32];const int year=c.service_int("DATETIME","year");
    if(year>0)snprintf(date,sizeof(date),"%04d-%02d-%02d",year,c.service_int("DATETIME","month"),c.service_int("DATETIME","day"));
    else snprintf(date,sizeof(date),"Date unavailable");
    label(c,l.ref(18,155,324,35),date,l.font(12),muted(c));
}
unsigned bit_count(uint32_t x){unsigned n=0;for(;x;x&=x-1)++n;return n;}
void hardware(PocketOSAppContext& c,const Layout& l){
    if(!c.service_bool("HARDWARE","ready")){label(c,l.body,"Peripheral status unavailable",l.tokens.normal_font,muted(c));return;}
    char text[32];snprintf(text,sizeof(text),"%u / %u",bit_count(c.service_int("HARDWARE","ready_mask")),bit_count(c.service_int("HARDWARE","available_mask")));
    metric(c,row(l.body,0,2),"READY PERIPHERALS",text,l.tokens.normal_font);
    snprintf(text,sizeof(text),"%u active",bit_count(c.service_int("HARDWARE","busy_mask")));
    label(c,row(l.body,2,4),text,l.tokens.normal_font,ink(c));
    label(c,row(l.body,3,4),"Advanced for hardware controls",l.tokens.small_font,muted(c));
}
void performance(PocketOSAppContext& c,const Layout& l){
    char value[32];
    const char* keys[]={"loop_us","draw_us","blit_us"};
    const char* names[]={"Loop","Draw","Scanout"};
    for(int i=0;i<3;++i){
        snprintf(value,sizeof(value),"%d us",c.service_int("SYSINFO",keys[i]));
        metric_card(c,l,column(l.ref(18,90,324,65),i,3).inset(l.scale(2)),names[i],value);
    }
}
int item_count(PocketOSAppContext& c,Page page,bool settings=false){
    switch(page){case Page::Registry:return pocketos_registry_ui::count(c,settings);
    case Page::Log:return c.service_int("LOG","count");
    case Page::Applications:return c.service_int("APPMGR","count");default:return 0;}
}
int row_count(const Layout& l){return clamp(l.body.h/larger(1,l.tokens.normal_font*2+4),1,7);}
void list(PocketOSAppContext& c,const Layout& l,Page page,int start,bool active,bool settings){
    const int count=item_count(c,page,settings);
    if(count<=0){label(c,l.body,"No entries",l.tokens.normal_font,muted(c));return;}
    start=clamp(start,0,count-1);
    if(active&&page==Page::Log)c.service_set_int("LOG","view_offset",start);
    const int rows=row_count(l);
    for(int i=0;i<rows&&i+start<count;++i){
        char key[24],main[48],detail[48];
        if(page==Page::Registry){
            PocketOSRegistryRow r{};
            if(!pocketos_registry_ui::read(c,settings,start+i,r))continue;
            char value[40];pocketos_registry_ui::format(r.value,value,sizeof(value));
            snprintf(main,sizeof(main),"%.8s %.37s",pocketos_registry_ui::group(r.layer),r.path);
            snprintf(detail,sizeof(detail),"%s %s %.30s",pocketos_registry_ui::spec_index(r)>=0?"RW":"RO",pocketos_registry::type_name(r.value.type),value);
        }else if(page==Page::Log){
            snprintf(key,sizeof(key),"view%d",i);snprintf(main,sizeof(main),"%s",c.service_string("LOG",key,""));
            snprintf(key,sizeof(key),"view%d_meta",i);snprintf(detail,sizeof(detail),"%s",c.service_string("LOG",key,""));
        }else{
            snprintf(key,sizeof(key),"item%d_name",start+i);snprintf(main,sizeof(main),"%s",c.service_string("APPMGR",key,""));
            snprintf(key,sizeof(key),"item%d_id",start+i);const char* id=c.service_string("APPMGR",key,"");
            if(strcmp(main,id)!=0){size_t n=strlen(main);snprintf(main+n,sizeof(main)-n," (%s)",id);}
            snprintf(key,sizeof(key),"item%d_desc",start+i);snprintf(detail,sizeof(detail),"%s",c.service_string("APPMGR",key,""));
        }
        Rect r=row(l.body,i,rows).inset(1);paint(c,r,smaller(r.h/5,8),surface(c));
        Rect inside=r.inset(larger(1,l.tokens.gap/2));
        if(inside.w>=l.font(11)*15){
            const int split=inside.w*2/3;
            label(c,{inside.x,inside.y,split,inside.h},main,l.font(11),ink(c),false);
            label(c,{inside.x+split,inside.y,inside.w-split,inside.h},detail,l.font(10),muted(c),false,true);
        }else{
            label(c,row(inside,0,2),main,l.tokens.normal_font,ink(c),false);
            label(c,row(inside,1,2),detail,l.tokens.small_font,muted(c),false);
        }
    }
}
void theme(PocketOSAppContext& c,const Layout& l){
    label(c,row(l.body,0,4),c.service_bool("THEME","dark")?"Dark":"Light",l.tokens.large_font,ink(c));
    Rect palette{l.body.x,l.body.y+l.body.h/4,l.body.w,l.body.h*3/4};
    for(int i=0;i<6;++i){
        char key[8];snprintf(key,sizeof(key),"c%d",i);
        const Rect box=column(row(palette,i/3,2),i%3,3).inset(larger(1,l.tokens.gap/2));
        paint(c,box,smaller(box.w,box.h)/5,muted(c));
        paint(c,box.inset(2),smaller(box.w,box.h)/6,static_cast<uint16_t>(c.service_int("THEME",key)));
    }
}
const char* action(Page page){
    switch(page){
    case Page::Core:return "Details";
    case Page::Audio:return (pocket_os_target_capabilities()&PocketOSCapabilityAudioOut)?"Test tone":nullptr;
    case Page::Orientation:return "Lock / Auto";
    case Page::Accelerometer:return POCKET_OS_APP_LEVEL?"Level":nullptr;
    case Page::Network:return pocketos_registry::wifi_scan_supported?"Scan WiFi":nullptr;
    case Page::Hardware:return POCKET_OS_APP_HARDWARE?"Advanced":nullptr;
    case Page::Performance:return POCKET_OS_APP_PERF?"Benchmark":nullptr;
    case Page::Registry:return "Settings";
    case Page::Log:case Page::Applications:return "More";
    case Page::Theme:return POCKET_OS_APP_THEME?"Edit theme":"Toggle theme";
    default:return nullptr;
    }
}
void draw(PocketOSAppContext& c,const Layout& l,const Catalogue& pages,int index,const State& s,
          bool active,const VideoScene* overview=nullptr,const ProfileScene* profile=nullptr){
    const Page p=pages.at(index);
    if(p==Page::Registry&&active&&s.editor.spec>=0){pocketos_registry_ui::draw_editor(c,l,s.editor);return;}
    char heading[32];snprintf(heading,sizeof(heading),"%s  %d/%d",title(p),index+1,pages.count);
    label(c,l.header,heading,l.tokens.large_font,ink(c));
    switch(p){
    case Page::Core:if(s.core_detail)core_details(c,l);else core(c,l);break;
    case Page::Memory:memory(c,l);break;
    case Page::Power:power(c,l);break;
    case Page::Storage:storage(c,l);break;
    case Page::Video:
        if(s.video_view==VideoView::Overview){
            if(overview)video(c,l,*overview);else video(c,l,video_scene(c,l,s,index,pages.count));
        }else{
            if(profile)video_profile(c,l,*profile);else video_profile(c,l,profile_scene(c,s.video_view,index,pages.count));
        }
        break;
    case Page::Audio:audio(c,l);break;
    case Page::Input:input(c,l);break;
    case Page::Orientation:orientation(c,l);break;
    case Page::Gyroscope:axes(c,l,true);break;
    case Page::Accelerometer:axes(c,l,false);break;
    case Page::Network:network(c,l);break;
    case Page::RTC:rtc(c,l);break;
    case Page::Hardware:hardware(c,l);break;
    case Page::Performance:performance(c,l);break;
    case Page::Registry:case Page::Log:case Page::Applications:list(c,l,p,s.list_start,active,s.registry_settings);break;
    case Page::Theme:theme(c,l);break;
    case Page::Count:break;
    }
    button(c,l.previous,"<",l.font(19),true);
    button(c,l.next,">",l.font(19),true);
    if(p==Page::Video)button(c,l.details,video_action(s.video_view),l.font(11),true);
    else if(const char* action_label=p==Page::Registry&&s.registry_settings?"All keys":p==Page::Core&&s.core_detail?"Overview":action(p)){
        if(p==Page::Accelerometer)button(c,l.details,action_label,l.font(11),true);
        else label(c,l.details,action_label,l.font(11),ink(c));
    }
    else {
        char count[16];snprintf(count,sizeof(count),"%d / %d",index+1,pages.count);
        label(c,l.details,count,l.font(11),ink(c));
    }
}
void init(PocketOSAppContext& c){ScopedAppState<State> s(c);if(s)s.value=State{};c.cancel_page_slide();}
void update(PocketOSAppContext& c){
    ScopedAppState<State> s(c);if(!s)return;
    const Catalogue pages=refresh(c,s.value);
    const int index=pages.index(s.value.page);
    if(index<0)return;
    if(s.value.page==Page::Video)s.value.video_history.sample(
        c.millis(),c.service_float("VIDEO","fps"),c.service_float("VIDEO","frame_ms"));
    const auto slide=c.page_slide(index,pages.count);
    if(s.value.page==Page::Video&&!slide.active()){
        const Layout layout(c.width(),c.height());
        // Retention is an exact visual equality check; the logical snapshot
        // updates normally on every sample, even when no new pixels are needed.
        if(s.value.video_view==VideoView::Overview){
            const auto v=video_scene(c,layout,s.value,index,pages.count);
            if(c.reuse_opaque_region(0,0,c.width(),c.height(),bg(c),v.key,sizeof(v.key)))return;
            c.clear(bg(c));draw(c,layout,pages,index,s.value,true,&v);
            c.remember_opaque_region(0,0,c.width(),c.height(),v.key,sizeof(v.key));
        }else{
            const auto profile=profile_scene(c,s.value.video_view,index,pages.count);
            ProfileScene old{};
            if(c.reuse_opaque_region_prefix(0,0,c.width(),c.height(),bg(c),&profile,sizeof(profile),offsetof(ProfileScene,path),&old)){
                // Rotate path changes only the first Present row label.
                if(old.path!=profile.path&&profile.view==static_cast<uint8_t>(VideoView::Present))
                    profile_row(c,layout,profile,0);
                update_profile_rows(c,layout,old,profile);
            }else{
                c.clear(bg(c));draw(c,layout,pages,index,s.value,true,nullptr,&profile);
            }
            c.remember_opaque_region(0,0,c.width(),c.height(),&profile,sizeof(profile));
        }
        return;
    }
    c.clear(bg(c));
    if(slide.active()){
        State outgoing=s.value;outgoing.list_start=larger(0,slide.source_focus);
        if(pages.at(slide.source)==Page::Video)outgoing.video_view=s.value.previous_video_view;
        draw(c,Layout(c.width(),c.height(),slide.source_x),pages,slide.source,outgoing,false);
    }
    draw(c,Layout(c.width(),c.height(),slide.target_x),pages,index,s.value,true);
}
void move(PocketOSAppContext& c,State& s,const Catalogue& pages,int direction){
    const int previous=pages.index(s.page);
    const int next=(previous+direction+pages.count)%pages.count;
    const int old_list_start=s.list_start;
    s.previous_video_view=s.video_view;s.video_view=VideoView::Overview;
    s.page=pages.at(next);s.list_start=0;s.editor={};s.registry_settings=false;s.core_detail=false;
    c.begin_page_slide(previous,next,old_list_start,direction,pages.count);
#if POCKET_OS_SERVICE_AUDIO
    if(pocket_os_target_capabilities()&PocketOSCapabilityAudioOut)
        c.beep(direction>0?820:720,14);
#endif
    c.invalidate();
}
bool activate(PocketOSAppContext& c,State& s,const Layout& l){
    switch(s.page){
    case Page::Core:s.core_detail=!s.core_detail;return true;
    case Page::Video:s.video_view=next_video_view(s.video_view);return true;
    case Page::Audio:if(!(pocket_os_target_capabilities()&PocketOSCapabilityAudioOut))return false;c.beep(880,120);return true;
    case Page::Orientation:c.service_set_bool("ORIENT","locked",!c.service_bool("ORIENT","locked"));return true;
    case Page::Accelerometer:return POCKET_OS_APP_LEVEL&&c.launch_app("LEVEL");
    case Page::Network:if(!pocketos_registry::wifi_scan_supported)return false;c.service_set_bool("NETWORK","scan_request",true);return true;
    case Page::Hardware:return POCKET_OS_APP_HARDWARE&&c.launch_app("HARDWARE");
    case Page::Performance:return POCKET_OS_APP_PERF&&c.launch_app("PERF");
    case Page::Theme:if(POCKET_OS_APP_THEME)return c.launch_app("THEME");c.service_set_bool("THEME","toggle",true);return true;
    case Page::Registry:s.registry_settings=!s.registry_settings;s.list_start=0;return true;
    case Page::Log:case Page::Applications:{
        const int count=item_count(c,s.page);if(count<=0)return true;
        s.list_start=larger(0,s.list_start)+row_count(l);if(s.list_start>=count)s.list_start=0;return true;
    }
    default:return false;
    }
}
bool event(PocketOSAppContext& c,const PocketOSEvent& e){
    ScopedAppState<State> s(c);if(!s)return false;
    const Catalogue pages=refresh(c,s.value);
    const int index=pages.index(s.value.page);
    if(index<0)return false;
    const Layout l(c.width(),c.height());
    if(s.value.page==Page::Registry&&s.value.editor.spec>=0)return pocketos_registry_ui::edit_event(c,l,s.value.editor,e);
    if(e.type==PocketOSEventType::SwipeLeft||e.type==PocketOSEventType::KeyRight||e.type==PocketOSEventType::KeyNextPage){move(c,s.value,pages,1);return true;}
    if(e.type==PocketOSEventType::SwipeRight||e.type==PocketOSEventType::KeyLeft||e.type==PocketOSEventType::KeyPreviousPage){move(c,s.value,pages,-1);return true;}
    // Input does not activate moving controls while a SILK slide is on screen.
    if(c.page_slide(index,pages.count).active())return false;
    if(e.type==PocketOSEventType::Tap){
        if(l.previous.contains(e.x,e.y)){move(c,s.value,pages,-1);return true;}
        if(l.next.contains(e.x,e.y)){move(c,s.value,pages,1);return true;}
        if(l.details.contains(e.x,e.y)){const bool handled=activate(c,s.value,l);if(handled)c.invalidate();return handled;}
        if(s.value.page==Page::Video&&s.value.video_view!=VideoView::Overview&&profile_source(l).contains(e.x,e.y)){
            c.service_set_int("VIDEO","profile_mode",next_profile_mode(c.service_int("VIDEO","profile_mode"),1));
            c.invalidate();return true;
        }
        if(s.value.page==Page::Registry&&l.body.contains(e.x,e.y)){
            const int rows=row_count(l);const int n=item_count(c,Page::Registry,s.value.registry_settings);
            const int start=clamp(s.value.list_start,0,larger(0,n-1));
            const int index=start+clamp((e.y-l.body.y)*rows/l.body.h,0,rows-1);
            PocketOSRegistryRow r{};
            if(pocketos_registry_ui::read(c,s.value.registry_settings,index,r)&&pocketos_registry_ui::begin(s.value.editor,r)){c.invalidate();return true;}
            return true;
        }
    }
    if(e.type==PocketOSEventType::KeyActivate&&s.value.page==Page::Registry&&s.value.registry_settings){
        PocketOSRegistryRow r{};
        if(pocketos_registry_ui::read(c,true,s.value.list_start,r)&&pocketos_registry_ui::begin(s.value.editor,r)){c.invalidate();return true;}
    }
    if(e.type==PocketOSEventType::KeyActivate){const bool handled=activate(c,s.value,l);if(handled)c.invalidate();return handled;}
    if(s.value.page==Page::Audio&&(e.type==PocketOSEventType::Tap||e.type==PocketOSEventType::Drag)){
        const Rect r=audio_volume_bar(l);if(r.contains(e.x,e.y)){
            c.service_set_int("AUDIO","volume",clamp((e.x-r.x)*100/larger(1,r.w-1),0,100));c.invalidate();return true;
        }
    }
    if(e.type==PocketOSEventType::SwipeUp||e.type==PocketOSEventType::SwipeDown){
        const int count=item_count(c,s.value.page,s.value.registry_settings);
        if(count>0&&l.body.contains(int(e.x)-e.dx,int(e.y)-e.dy)){
            const int rows=row_count(l);
            const int travel=e.dy<0?-int(e.dy):int(e.dy);
            const int step=larger(1,travel/larger(1,l.body.h/rows));
            s.value.list_start=clamp(s.value.list_start+(e.type==PocketOSEventType::SwipeUp?step:-step),0,larger(0,count-rows));
            c.invalidate();return true;
        }
    }
    if(e.type==PocketOSEventType::KeyUp||e.type==PocketOSEventType::KeyDown){
        if(s.value.page==Page::Video&&s.value.video_view!=VideoView::Overview){
            c.service_set_int("VIDEO","profile_mode",next_profile_mode(c.service_int("VIDEO","profile_mode"),e.type==PocketOSEventType::KeyUp?-1:1));
            c.invalidate();return true;
        }
        if(s.value.page==Page::Audio){
            c.service_set_int("AUDIO","volume",clamp(c.service_int("AUDIO","volume")+(e.type==PocketOSEventType::KeyUp?5:-5),0,100));
            c.invalidate();return true;
        }
        const int count=item_count(c,s.value.page,s.value.registry_settings);
        if(count>0){s.value.list_start=clamp(s.value.list_start+(e.type==PocketOSEventType::KeyDown?1:-1),0,count-1);c.invalidate();return true;}
    }
    return false;
}

// The original descriptors remain in the canonical registry. SILK already
// exposes their quick actions in PULSE, so do not duplicate them here.
}
PocketOSApp pocket_os_system_app(){
    return pocketos_app::make_descriptor("SYSTEM","System diagnostics",pocket_os_app_icon("SYSTEM"),
        init,update,nullptr,event,nullptr,0,nullptr,0,0x2cbd,true,true,
        POCKET_OS_APP_HARDWARE?PocketOSPermissionPeripherals:0);
}
#endif
