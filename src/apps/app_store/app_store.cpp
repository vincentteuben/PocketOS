#include "apps/app_support.h"
#include "apps/app_store/runtime.h"

#if POCKET_OS_APP_APPSTORE
#include "apps/app_store/layout.h"
#include "apps/app_store/catalog_snapshot.h"
#include "resources/images/crown_vector.h"

namespace {
using namespace pocketos_app;

constexpr uint16_t APPSTORE_ACCENT = 0x2cbd;
using StoreLayout = pocketos_store::Layout;
using StoreRect = pocketos_store::Rect;
using pocketos_store::min_int;
using pocketos_store::max_int;
namespace StoreData = pocketos_store_snapshot;

enum class StorePage : uint8_t { Catalog, Details, Chronicles, PackageDiagnostics };
struct StoreState {
    StorePage page=StorePage::Catalog;
    size_t app=0, chapter=0;
    pocketos::PocketGUITextView reader{};
    char details[3072]={};
    char status[64]="Ready";
#if POCKET_OS_WEB_NETWORK
    bool pending=false;
#endif
};
static StoreState* appstore_state(PocketOSAppContext& c) {
    return c.private_object<StoreState>();
}

struct StoreColors {
    uint16_t background,surface,ink,muted,blue,button_ink;
    bool dark;
};
static bool appstore_dark(uint16_t bg){
    const unsigned r=(bg>>11)*255/31,g=((bg>>5)&63)*255/63,b=(bg&31)*255/31;
    return (3*r+6*g+b)<1280;
}
static StoreColors appstore_colors(PocketOSAppContext& c){
    auto bg=c.theme_color(BG0);
    // Approved black Store body for the stock dark preset; preserve custom backgrounds.
    if(bg==c.rgb565(0,22,40)) bg=0;
    bool dark=appstore_dark(bg);
    return {bg,c.theme_color(BG1),c.theme_color(STD1),c.theme_color(STD0),
            dark?c.rgb565(43,148,235):c.rgb565(20,101,172),
            dark?c.rgb565(8,18,27):uint16_t(0xffff),dark};
}
static StoreLayout appstore_layout(PocketOSAppContext& c){
    return {c.width(),c.height(),c.service_bool("SILK","titlebar",true)};
}
// Fit by native font measurements, not hardcoded character counts. Use an ASCII
// ellipsis where even the smallest readable size cannot accommodate the label.
static void appstore_label(PocketOSAppContext& c,StoreRect r,const char* value,int height,
                           uint16_t color,bool center=false){
    if(r.w<2||r.h<2||!value)return;
    height=max_int(1,min_int(height,r.h));
    const int min_height=min_int(height,7);
    const auto face=PocketOSTextSize::Normal;
    char fitted[160];size_t n=0;
    while(value[n]&&n+1<sizeof fitted){fitted[n]=value[n];++n;}
    fitted[n]=0;
    while(height>min_height&&c.text_width_at_height(fitted,face,height)>r.w)--height;
    if(c.text_width_at_height(fitted,face,height)>r.w){
        while(n){fitted[--n]=0;if(c.text_width_at_height(fitted,face,height)+
              c.text_width_at_height("...",face,height)<=r.w){strncat(fitted,"...",sizeof(fitted)-strlen(fitted)-1);break;}}
        if(!n)return;
    }
    const int width=c.text_width_at_height(fitted,face,height);
    if(width>r.w)return;
    c.text_at_height(r.x+(center?(r.w-width)/2:0),r.y+(r.h-height)/2,face,height,color,fitted);
}
static void appstore_button(PocketOSAppContext& c,const StoreLayout& l,StoreRect r,const char* text,
                            StoreColors t,int style=0){
    if(r.w<2||r.h<2)return;
    int radius=min_int(l.scale(13),min_int(r.w,r.h)/2);
    uint16_t fg=t.button_ink;
    if(style==2){ // disabled: no event target
        c.fill_rect(r.x,r.y,r.w,r.h,radius,t.surface);fg=t.muted;
    }else if(style==1){
        c.fill_rect(r.x,r.y,r.w,r.h,radius,t.blue);
        int inset=l.scale(2);
        if(r.w>2*inset&&r.h>2*inset)c.fill_rect(r.x+inset,r.y+inset,r.w-2*inset,r.h-2*inset,max_int(0,radius-inset),t.background);
        fg=t.blue;
    }else c.fill_rect(r.x,r.y,r.w,r.h,radius,t.blue);
    const int pad=min_int(r.w/5,l.scale(10));
    appstore_label(c,{r.x+pad,r.y,r.w-2*pad,r.h},text,l.compact?max_int(8,l.scale(20)):l.scale(19),fg,true);
}
// Supersampled masks from existing canonical crown geometry. Cache in 8 KiB
// fixed storage; no asset redraw, no texture fetching, no heap allocations.
static void appstore_crown(PocketOSAppContext& c,int x,int y,int size, bool dark){
    if(size<1)return;
    constexpr int N=64;
    static uint8_t masks[4][N*N/2]={};
    static bool ready=false;
    if(!ready){
        for(int py=0;py<N;++py)for(int px=0;px<N;++px){
            unsigned counts[5]={};
            for(int sy=0;sy<2;++sy)for(int sx=0;sx<2;++sx)
                ++counts[pocketos_crown::sample(px+(sx+.5f)/2,py+(sy+.5f)/2)];
            unsigned total=4-counts[0];
            unsigned a[4]={total*15/4,0,0,0};
            for(int k=1;k<4;++k)a[k]=total?counts[k+1]*15/total:0;
            const int pos=py*N+px;
            for(int k=0;k<4;++k)masks[k][pos/2]|=uint8_t(a[k]<<((pos%2)?0:4));
        }
        ready=true;
    }
    const uint16_t ink[]={dark?uint16_t(0xffff):uint16_t(0),c.rgb565(147,22,22),c.rgb565(153,99,41),c.rgb565(56,133,34)};
    for(int k=0;k<4;++k){
        const PocketOSSurface s{PocketOSSurfaceFormat::Mask4Bpp,N,N,sizeof masks[k],masks[k]};
        const PocketOSImage image{PocketOSImageType::Mask,&s};
        c.draw_image_scaled(image,x,y,size,size,ink[k]);
    }
}
static void appstore_step_icon(PocketOSAppContext& c,int x,int y,int size){
    if(size<10)return;
    c.fill_rect(x,y,size,size,max_int(2,size/5),c.rgb565(14,55,76));
    const int cell=max_int(1,size/8),pitch=cell+max_int(1,size/20);
    const int start=(size-(pitch*3+cell))/2;
    const uint16_t base=c.rgb565(49,84,106),blue=c.rgb565(43,148,235),light=c.rgb565(138,202,250);
    constexpr unsigned active=(1u<<0)|(1u<<5)|(1u<<8)|(1u<<11)|(1u<<14);
    constexpr unsigned bright=(1u<<3)|(1u<<6)|(1u<<12);
    for(int i=0;i<16;++i)c.fill_rect(x+start+(i%4)*pitch,y+start+(i/4)*pitch,cell,cell,max_int(1,cell/5),
                                      active&(1u<<i)?blue:bright&(1u<<i)?light:base);
}
static void appstore_catalog(PocketOSAppContext& c,StoreState& state,const StoreLayout& l,StoreColors t){
    auto hero=l.hero();
    const int crown_size=min_int(hero.h,l.compact?l.scale(100):l.scale(83));
    const int x=l.compact?hero.x:hero.x+l.x(126);
    appstore_crown(c,x,hero.y+(hero.h-crown_size)/2,crown_size,t.dark);
    const int title_x=x+crown_size+l.scale(12);
    const int title_w=hero.x+hero.w-title_x;
    appstore_label(c,{title_x,hero.y,title_w,hero.h*3/5},"PocketOS Store",l.compact?max_int(10,l.scale(33)):l.scale(34),t.ink);
    if(l.w>=400){
        appstore_label(c,{title_x,hero.y+hero.h*3/5,title_w,hero.h*2/5},"ONE OS - ONE STYLE - EVERY DEVICE - EVERYONE",l.scale(13),t.muted);
    }else{
        appstore_label(c,{title_x,hero.y+hero.h*3/5,title_w,hero.h/5},"ONE OS - ONE STYLE",max_int(6,l.scale(12)),t.muted);
        appstore_label(c,{title_x,hero.y+hero.h*4/5,title_w,hero.h/5},"EVERY DEVICE - EVERYONE",max_int(6,l.scale(12)),t.muted);
    }
    auto section=l.section();
    appstore_label(c,{section.x,section.y,section.w*2/3,section.h},"Community apps",l.compact?max_int(9,l.scale(23)):l.scale(23),t.ink);
    char count[40];snprintf(count,sizeof count,"%u accepted app%s",unsigned(StoreData::app_count),StoreData::app_count==1?"":"s");
    const auto count_width=section.w/3;
    appstore_label(c,{section.x+section.w-count_width,section.y,count_width,section.h},count,max_int(7,l.scale(15)),t.muted,true);
    const auto& a=StoreData::apps[state.app];
    auto card=l.card(),open=l.open();
    c.fill_rect(card.x,card.y,card.w,card.h,l.scale(17),t.surface);
    const int left=card.x+l.scale(16);
    const int icon=min_int(card.h-2*l.scale(8),l.scale(69));
    if(l.w>=320)appstore_step_icon(c,left,card.y+(card.h-icon)/2,icon);
    const int tx=left+(l.w>=320?icon+l.scale(16):0),tw=open.x-tx-l.scale(10);
    appstore_label(c,{tx,card.y+l.scale(5),tw,card.h*35/100},a.name,max_int(9,l.scale(24)),t.ink);
    char meta[126];
    const char* author=strcmp(a.id,"mvdlinde74-two-islands-riddim")==0?"Team Dushi":a.author;
    snprintf(meta,sizeof meta,"%s / v%s",author,a.version);
    appstore_label(c,{tx,card.y+card.h*35/100,tw,card.h*30/100},meta,max_int(7,l.scale(15)),t.muted);
    appstore_label(c,{tx,card.y+card.h*65/100,tw,card.h*30/100},a.summary,max_int(7,l.scale(15)),t.ink);
    appstore_button(c,l,open,"Open",t);
    appstore_button(c,l,l.create(),"+ Create an app",t,2);
    appstore_button(c,l,l.chronicles(),"The PocketOS Chronicles",t,1);
    auto footer=l.footer();c.line(footer.x,footer.y,footer.x+footer.w-1,footer.y,t.surface);
    if(StoreData::app_count>1){
        char page[64];snprintf(page,sizeof page,"< App %u / %u >",unsigned(state.app+1),unsigned(StoreData::app_count));
        appstore_label(c,footer,page,max_int(7,l.scale(14)),t.muted,true);
    }else{
        appstore_label(c,{footer.x,footer.y,footer.w*3/5,footer.h},"Official main snapshot",max_int(7,l.scale(14)),t.muted);
        appstore_label(c,{footer.x+footer.w*3/5,footer.y,footer.w*2/5,footer.h},"Chronicles / Read-only",max_int(7,l.scale(14)),t.muted,true);
    }
}
static void appstore_heading(PocketOSAppContext& c,const StoreLayout& l,StoreColors t,const char* name){
    appstore_button(c,l,l.back(),"< Back",t,1);
    appstore_label(c,l.screen_title(),name,max_int(10,l.scale(27)),t.ink,true);
}
static void appstore_reader_layout(PocketOSAppContext& c,StoreState& state,const StoreLayout& l,StoreColors t,StoreRect bounds){
    state.reader.set_bounds(bounds);
    state.reader.set_text_size(l.w<320?PocketOSTextSize::Small:PocketOSTextSize::Normal);
    state.reader.set_background(t.background);
    state.reader.render(c);
}
static void appstore_set_chapter(StoreState& state,size_t index){
    state.chapter=index;
    const auto& ch=StoreData::chapters[index];
    state.reader.set_text(ch.body,ch.length);
    state.reader.set_focused(true);
}
static void appstore_chronicles(PocketOSAppContext& c,StoreState& state,const StoreLayout& l,StoreColors t){
    appstore_heading(c,l,t,"The PocketOS Chronicles");
    appstore_label(c,l.chapter_title(),StoreData::chapters[state.chapter].display_title,max_int(10,l.scale(25)),t.ink,true);
    char meta[72];snprintf(meta,sizeof meta,"%u / %u - Fictional office story",unsigned(state.chapter+1),unsigned(StoreData::chapter_count));
    appstore_label(c,l.chapter_meta(),meta,max_int(7,l.scale(15)),t.muted,true);
    appstore_reader_layout(c,state,l,t,l.text());
    const bool start=state.reader.at_start(),end=state.reader.at_end(c);
    const bool first=start&&state.chapter==0,last=end&&state.chapter+1==StoreData::chapter_count;
    appstore_button(c,l,l.prev(),start&&state.chapter>0?"< Chapter":"< Previous",t,first?2:1);
    appstore_button(c,l,l.next(),end&&state.chapter+1<StoreData::chapter_count?"Chapter >":"Next >",t,last?2:0);
    appstore_label(c,l.position(),"Official canon / Accepted",max_int(7,l.scale(14)),t.muted,true);
}
static void appstore_set_details(StoreState& state){
    const auto& a=StoreData::apps[state.app];
    snprintf(state.details,sizeof state.details,"%s / v%s\n%s\nMIT License\n\n%s\n\nFormat: %s\nWeb preview only; not a native PocketOS or .pos app. Native launch is unavailable. Use the official Store web preview.\n\nSource: github.com/vincentteuben/PocketOS-Store/tree/%s/apps/%s\n",a.name,a.version,a.author,a.description,a.format,StoreData::revision,a.id);
    state.reader.set_text(state.details,strlen(state.details));
    state.reader.set_focused(true);
}
static void appstore_details(PocketOSAppContext& c,StoreState& state,const StoreLayout& l,StoreColors t){
    appstore_heading(c,l,t,StoreData::apps[state.app].name);
    appstore_reader_layout(c,state,l,t,l.details_text());
    appstore_button(c,l,l.diagnostics(),"Package diagnostics (.pos)",t,1);
    appstore_button(c,l,l.prev(),"< Previous",t,state.reader.at_start()?2:1);
    appstore_button(c,l,l.next(),"Next >",t,state.reader.at_end(c)?2:0);
}
#if POCKET_OS_WEB_NETWORK
static void appstore_poll(PocketOSAppContext& c,StoreState& state){
    if(!state.pending)return;
    char package[POCKETOS_POS_MAX_BYTES+2]={};
    const int status=c.http_get(POCKETOS_APP_SERVER_URL "/hello.pos",package,sizeof(package));
    if(status==-2)return;
    state.pending=false;
    package[sizeof(package)-1]=0;
    const size_t size=strlen(package);
    if(status>=200&&status<300&&size>0&&size<=POCKETOS_POS_MAX_BYTES&&c.write_file("apps/hello.pos",package,size))snprintf(state.status,sizeof(state.status),"Installed hello.pos");
    else snprintf(state.status,sizeof(state.status),"Install failed (%d)",status);
    c.invalidate();
}
#endif
static void appstore_diagnostics(PocketOSAppContext& c,StoreState& state,const StoreLayout& l,StoreColors t){
    appstore_heading(c,l,t,"Package diagnostics (.pos)");
    auto r=l.diagnostics_status();c.fill_rect(r.x,r.y,r.w,r.h,l.scale(15),t.surface);
    appstore_label(c,r,state.status,max_int(8,l.scale(18)),t.ink,true);
    appstore_button(c,l,l.fetch(),"FETCH HELLO",t,1);
    appstore_button(c,l,l.run(),"RUN FROM SD",t);
    appstore_label(c,l.footer(),"Local .pos test package only / not community apps",max_int(7,l.scale(14)),t.muted,true);
}
static void appstore_init(PocketOSAppContext& c){
    auto* memory=appstore_state(c);if(!memory)return;
    auto& state=*memory;
    state.page=StorePage::Catalog;state.app=state.chapter=0;state.reader.clear();
}
static void appstore_exit(PocketOSAppContext& c){if(auto* state=appstore_state(c))state->reader.clear();}
static void appstore_update(PocketOSAppContext& c){
    auto* memory=appstore_state(c);
    if(!memory){c.gui_page("STORE","MEMORY UNAVAILABLE");return;}
    auto& state=*memory;
#if POCKET_OS_WEB_NETWORK
    appstore_poll(c,state);
#endif
    const auto l=appstore_layout(c);const auto t=appstore_colors(c);
    c.clear(t.background);
    switch(state.page){
        case StorePage::Catalog: appstore_catalog(c,state,l,t);break;
        case StorePage::Details:appstore_details(c,state,l,t);break;
        case StorePage::Chronicles:appstore_chronicles(c,state,l,t);break;
        case StorePage::PackageDiagnostics:appstore_diagnostics(c,state,l,t);break;
    }
}
static void appstore_back(PocketOSAppContext& c,StoreState& state){
    if(state.page==StorePage::PackageDiagnostics){state.page=StorePage::Details;appstore_set_details(state);}
    else{state.page=StorePage::Catalog;state.reader.clear();}
    c.invalidate();
}
static void appstore_open(PocketOSAppContext& c,StoreState& state,StorePage page){
    state.page=page;
    if(page==StorePage::Chronicles)appstore_set_chapter(state,0);
    else if(page==StorePage::Details)appstore_set_details(state);
    c.invalidate();
}
static bool appstore_page(PocketOSAppContext& c,StoreState& state,int direction){
    if(state.page==StorePage::Chronicles){
        if(direction<0&&state.reader.at_start()&&state.chapter>0){appstore_set_chapter(state,state.chapter-1);c.invalidate();return true;}
        if(direction>0&&state.reader.at_end(c)&&state.chapter+1<StoreData::chapter_count){appstore_set_chapter(state,state.chapter+1);c.invalidate();return true;}
    }
    return state.reader.page(c,direction);
}
static bool appstore_event(PocketOSAppContext& c,const PocketOSEvent& e){
    auto* memory=appstore_state(c);if(!memory)return false;
    auto& state=*memory;
    const auto l=appstore_layout(c);const bool tap=e.type==PocketOSEventType::Tap;
    const auto hit=[&](StoreRect r){return tap&&r.contains(e.x,e.y)&&r.contains(int(e.x)-e.dx,int(e.y)-e.dy);};
    if(state.page!=StorePage::Catalog&&(hit(l.back())||e.type==PocketOSEventType::KeyEscape)){appstore_back(c,state);return true;}
    if(state.page==StorePage::Catalog){
        if(hit(l.open())||e.type==PocketOSEventType::KeyActivate){appstore_open(c,state,StorePage::Details);return true;}
        if(hit(l.chronicles())||e.type==PocketOSEventType::KeyDown){appstore_open(c,state,StorePage::Chronicles);return true;}
        if(StoreData::app_count>1){
            if(e.type==PocketOSEventType::KeyRight||e.type==PocketOSEventType::SwipeLeft||(hit(l.footer())&&e.x>=l.w/2)){
                state.app=(state.app+1)%StoreData::app_count;c.invalidate();return true;
            }
            if(e.type==PocketOSEventType::KeyLeft||e.type==PocketOSEventType::SwipeRight||(hit(l.footer())&&e.x<l.w/2)){
                state.app=(state.app+StoreData::app_count-1)%StoreData::app_count;c.invalidate();return true;
            }
        }
        return false; // disabled Create never acts
    }
    if(state.page==StorePage::Details||state.page==StorePage::Chronicles){
        if(state.page==StorePage::Details&&hit(l.diagnostics())){state.page=StorePage::PackageDiagnostics;state.reader.clear();c.invalidate();return true;}
        const auto bounds=state.page==StorePage::Details?l.details_text():l.text();
        state.reader.set_bounds(bounds);
        state.reader.set_text_size(l.w<320?PocketOSTextSize::Small:PocketOSTextSize::Normal);
        const bool swipe_inside=bounds.contains(int(e.x)-e.dx,int(e.y)-e.dy);
        if(hit(l.prev())||e.type==PocketOSEventType::KeyPreviousPage||e.type==PocketOSEventType::KeyLeft||
           (swipe_inside&&e.type==PocketOSEventType::SwipeRight)){state.reader.cancel();appstore_page(c,state,-1);return true;}
        if(hit(l.next())||e.type==PocketOSEventType::KeyNextPage||e.type==PocketOSEventType::KeyRight||
           (swipe_inside&&e.type==PocketOSEventType::SwipeLeft)){state.reader.cancel();appstore_page(c,state,+1);return true;}
        return state.reader.event(c,e);
    }
    if(hit(l.fetch())){
#if POCKET_OS_WEB_NETWORK
        if(!state.pending){state.pending=true;snprintf(state.status,sizeof(state.status),"Fetching...");appstore_poll(c,state);}
#else
        char url[160];char package[POCKETOS_POS_MAX_BYTES+2]={};
        snprintf(url,sizeof(url),"%s/hello.pos",POCKETOS_APP_SERVER_URL);
        const int status=c.http_get(url,package,sizeof(package));
        package[sizeof(package)-1]=0;
        const size_t size=strlen(package);
        if(status>=200&&status<300&&size>0&&size<=POCKETOS_POS_MAX_BYTES&&c.write_file("apps/hello.pos",package,size))snprintf(state.status,sizeof(state.status),"Installed hello.pos");
        else snprintf(state.status,sizeof(state.status),"Install failed (%d)",status);
        c.invalidate();
#endif
        return true;
    }
    if(hit(l.run())){
        char package[POCKETOS_POS_MAX_BYTES+1];size_t size=0;
        const bool read=c.read_file("apps/hello.pos",package,sizeof(package)-1,size);
        if(read&&size<=POCKETOS_POS_MAX_BYTES){package[size]=0;}else{size=0;}
        if(size&&c.run_package(package,size))snprintf(state.status,sizeof(state.status),"Ran hello.pos");
        else snprintf(state.status,sizeof(state.status),"No installed app");
        c.invalidate();return true;
    }
    return false;
}

} // namespace

PocketOSApp pocket_os_app_store_app() {
    return pocketos_app::make_descriptor("APPSTORE", "PocketOS Store and Chronicles", pocket_os_app_icon("APPSTORE"),
     appstore_init, appstore_update, appstore_exit, appstore_event, nullptr, 0, nullptr, 0,
     APPSTORE_ACCENT, false, false, PocketOSPermissionNetwork |
     PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite);
}
#endif
