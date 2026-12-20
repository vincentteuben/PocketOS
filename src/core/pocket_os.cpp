#include "pocketos/internal.h"

PocketOS::PocketOS(PocketOSPlatform p):platform_(p){state_=new(state_storage_)State();}
PocketOS::PocketOS(PocketOSPlatform p,pocketos_peripheral::Provider peripherals):PocketOS(p){state_->peripherals=peripherals;}
PocketOS::~PocketOS(){if(state_){if(state_->peripherals.release)state_->peripherals.release(state_->peripherals.user);state_->~State();state_=nullptr;}}
uint32_t PocketOS::clock_millis()const{return platform_.millis?platform_.millis(platform_.user):0;}
uint32_t PocketOS::clock_micros()const{return platform_.micros?platform_.micros(platform_.user):clock_millis()*1000u;}
void PocketOS::invalidate(){if(state_)state_->dirty=true;}
uint16_t PocketOS::theme_color(int slot)const{if(!state_||slot<0||slot>=pocketos::ThemeSlotCount)return 0;const auto&t=state_->theme_dark?state_->dark:state_->light;return t.color[slot];}
uint16_t PocketOS::rgb565(uint8_t r,uint8_t g,uint8_t b)const{return pocketos::rgb565(r,g,b);}

bool PocketOS::app_service_get(const char*s,const char*k,PocketOSValue&out)const{char p[64];pocketos::make_path(p,sizeof(p),s,k);return state_->service_registry.get(p,out);}
void PocketOS::app_service_set(const char*s,const char*k,const PocketOSValue&v){char p[64];pocketos::make_path(p,sizeof(p),s,k);state_->service_registry.set(p,v,clock_millis());}
void PocketOS::app_beep(int hz,int ms){if(hz<0)hz=state_->ui_beep_hz;app_service_set("AUDIO","hz",PocketOSValue::integer(hz));app_service_set("AUDIO","ms",PocketOSValue::integer(ms));app_service_set("AUDIO","command",PocketOSValue::integer(1));}
void PocketOS::app_alert(const char*source,const char*title,const char*message,uint32_t duration,uint16_t accent){pocketos::str_copy(state_->alert_source,sizeof(state_->alert_source),source);pocketos::str_copy(state_->alert_title,sizeof(state_->alert_title),title);pocketos::str_copy(state_->alert_message,sizeof(state_->alert_message),message);state_->alert_start=clock_millis();state_->alert_duration=duration?duration:1;state_->alert_accent=accent?accent:theme_color(pocketos::ThemeAccentHigh);state_->alert_active=true;invalidate();}

bool PocketOS::init(){if(!state_)return false;if(platform_.init&&!platform_.init(platform_.user,&state_->hw))return false;pocketos::init_repl(*this);uint32_t now=clock_millis();state_->core_registry.set("/version",PocketOSValue::string(pocket_os_version()),now);state_->core_registry.set("/root/os_name",PocketOSValue::string("PocketOS"),now);state_->core_registry.set("/IDENTITY/address",PocketOSValue::string(POCKETOS_IDENTITY_ADDRESS),now);state_->core_registry.set("/IDENTITY/owner",PocketOSValue::string(POCKETOS_IDENTITY_OWNER),now);state_->core_registry.set("/architecture",PocketOSValue::string("core-drivers-services-apps-platform"),now);state_->core_registry.set("/target/capabilities",PocketOSValue::integer(static_cast<int32_t>(pocket_os_target_capabilities())),now);pocketos::register_drivers(*this);pocketos::register_services(*this);state_->apps=pocket_os_default_apps(state_->app_count);
for(size_t i=0;i<state_->app_count;++i){const PocketOSAppCompatibility compatibility=pocket_os_app_compatibility(state_->apps[i].manifest);if(compatibility!=PocketOSAppCompatibility::Compatible){pocketos::core_log(*this,pocketos::LogLevel::Error,"BOOT","app %s incompatible (%d)",state_->apps[i].id,static_cast<int>(compatibility));return false;}}
for(size_t i=0;i<state_->driver_count;++i){pocketos::DriverContext c(this,state_->drivers[i].id);bool ok=state_->drivers[i].init?state_->drivers[i].init(c):true;state_->driver_init_ok[i]=ok;pocketos::core_log(*this,ok?pocketos::LogLevel::Info:pocketos::LogLevel::Error,"BOOT","driver %s %s",state_->drivers[i].id,ok?"OK":"FAIL");}
for(size_t i=0;i<state_->service_count;++i){pocketos::ServiceContext c(this,state_->services[i].id);bool ok=state_->services[i].init?state_->services[i].init(c):true;state_->service_init_ok[i]=ok;pocketos::core_log(*this,ok?pocketos::LogLevel::Info:pocketos::LogLevel::Error,"BOOT","service %s %s",state_->services[i].id,ok?"OK":"FAIL");}
for(size_t i=0;i<state_->app_count;++i){char p[64];pocketos::make_path(p,sizeof(p),state_->apps[i].id,"description");state_->app_registry.set(p,PocketOSValue::string(state_->apps[i].description),now);}
if(platform_.video_brightness)platform_.video_brightness(platform_.user,state_->display_brightness);if(platform_.audio_volume)platform_.audio_volume(platform_.user,state_->audio_volume);state_->fps_epoch_ms=now;state_->boot_started_ms=now;state_->boot_active=state_->graphics.ready()&&state_->app_count;state_->dirty=true;pocketos::publish_core_bridge(*this);if(state_->apps&&state_->app_count){PocketOSAppContext c(this,state_->apps[0].id);if(state_->apps[0].init)state_->apps[0].init(c);}pocketos::core_log(*this,pocketos::LogLevel::Info,"CORE","PocketOS ready");
#if POCKET_OS_DRIVER_VIDEO
return state_->graphics.ready();
#else
return true;
#endif
}

void PocketOS::loop(){
    if(!state_)return;
    if(state_->core_mode==PocketOSCoreMode::OneTick&&state_->one_tick_complete)return;
    const uint32_t loop_start=platform_.micros?platform_.micros(platform_.user):0;
    const uint32_t now=clock_millis();
    if(platform_.update)platform_.update(platform_.user,&state_->hw);
    pocketos::update_repl(*this);
    for(size_t i=0;i<state_->driver_count;++i){auto&d=state_->drivers[i];if(now-d.last_ms>=d.period_ms){d.last_ms=now;pocketos::DriverContext c(this,d.id);if(d.update)d.update(c);}}
    for(size_t i=0;i<state_->service_count;++i){auto&s=state_->services[i];if(now-s.last_ms>=s.period_ms){s.last_ms=now;pocketos::ServiceContext c(this,s.id);if(s.update)s.update(c);}}
    pocketos::update_animations(*this);

    if(state_->graphics.ready()&&state_->apps&&state_->app_count){
        pocketos::update_boot(*this);
        pocketos::Silk::update(*this);
        const uint32_t interval=1000u/(uint32_t)pocketos::clamp_int(state_->target_fps,10,60);
        if(state_->core_mode==PocketOSCoreMode::NoBrakes||state_->dirty||now-state_->last_frame_ms>=interval){
            const uint32_t draw_start=platform_.micros?platform_.micros(platform_.user):0;
            state_->graphics.begin_frame();
            if(state_->boot_active){pocketos::render_boot(*this);}else{PocketOSAppContext c(this,state_->apps[state_->current_app].id);if(state_->apps[state_->current_app].update)state_->apps[state_->current_app].update(c);pocketos::Silk::render(*this);}
            const uint32_t draw_end=platform_.micros?platform_.micros(platform_.user):draw_start;
            state_->draw_us=draw_end-draw_start;
#if POCKET_OS_DRIVER_VIDEO
            if(pocketos::driver_video_present(*this))pocketos::driver_video_frame_complete(*this,now);
#endif
            state_->last_frame_ms=now;state_->dirty=false;
            if(state_->core_mode==PocketOSCoreMode::OneTick)state_->one_tick_complete=true;
        }
    }else{
        state_->boot_active=false;
    }

    const uint32_t loop_end=platform_.micros?platform_.micros(platform_.user):loop_start;
    state_->loop_us=loop_end-loop_start;
    if(now-state_->last_bridge_ms>=50){state_->last_bridge_ms=now;pocketos::publish_core_bridge(*this);}
    if(state_->core_mode==PocketOSCoreMode::SleepyCore&&platform_.delay_ms){
        const uint32_t budget=1000000u/(uint32_t)pocketos::clamp_int(state_->target_fps,10,60);
        if(state_->loop_us+1000u<budget)platform_.delay_ms(platform_.user,(budget-state_->loop_us)/1000u);
    }
}

void PocketOS::set_target_fps(int fps){state_->target_fps=pocketos::clamp_int(fps,10,60);invalidate();}
PocketOSCoreMode PocketOS::core_mode()const{return state_?state_->core_mode:PocketOSCoreMode::SleepyCore;}
void PocketOS::set_core_mode(PocketOSCoreMode mode){if(!state_)return;state_->core_mode=mode;state_->one_tick_complete=false;invalidate();}
void PocketOS::set_animations_enabled(bool enabled){state_->animations=enabled;invalidate();}
int PocketOS::target_fps()const{return state_?state_->target_fps:0;}
bool PocketOS::animations_enabled()const{return state_&&state_->animations;}
static bool app_has_permission(PocketOS::State*s,const char*id,uint16_t bit){if(!s||!id)return false;for(size_t i=0;i<s->app_count;++i){if(pocketos::str_eq(s->apps[i].id,id))return (s->apps[i].permissions&bit)!=0;}return false;}
pocketos_peripheral::Result PocketOS::app_peripheral(const char* id,const pocketos_peripheral::Request& r){
    const bool allowed=app_has_permission(state_,id,PocketOSPermissionPeripherals) &&
        (r.op!=pocketos_peripheral::Op::CameraCapture||app_has_permission(state_,id,PocketOSPermissionStorageWrite));
    return pocketos_peripheral::dispatch(state_?state_->peripherals:pocketos_peripheral::Provider{},r,allowed);
}
int PocketOS::app_http_request(const char*id,const char*method,const char*url,const char*body,char*out,size_t cap){if(out&&cap)out[0]=0;if(!app_has_permission(state_,id,PocketOSPermissionNetwork)||!platform_.network_http)return -1;const int status=platform_.network_http(platform_.user,method,url,body,out,cap);if(out&&cap)out[cap-1]=0;return status;}
bool PocketOS::app_storage_read(const char*id,const char*path,void*out,size_t cap,size_t*size){if(size)*size=0;return app_has_permission(state_,id,PocketOSPermissionStorageRead)&&platform_.storage_read&&platform_.storage_read(platform_.user,path,out,cap,size);}
bool PocketOS::app_storage_write(const char*id,const char*path,const void*data,size_t size){return app_has_permission(state_,id,PocketOSPermissionStorageWrite)&&platform_.storage_write&&platform_.storage_write(platform_.user,path,data,size);}
bool PocketOS::app_ipc_publish(const char*id,const char*target,const char*topic,const char*payload){if(!app_has_permission(state_,id,PocketOSPermissionSharedMemory)||!target||!topic)return false;PocketOSIPCMessage&m=state_->ipc[state_->ipc_sequence%POCKETOS_IPC_MESSAGE_CAPACITY];m={};m.sequence=++state_->ipc_sequence;pocketos::str_copy(m.sender,sizeof(m.sender),id);pocketos::str_copy(m.target,sizeof(m.target),target);pocketos::str_copy(m.topic,sizeof(m.topic),topic);pocketos::str_copy(m.payload,sizeof(m.payload),payload);return true;}
bool PocketOS::app_ipc_read(const char*id,uint32_t after,PocketOSIPCMessage&out)const{if(!app_has_permission(state_,id,PocketOSPermissionSharedMemory))return false;for(uint32_t seq=after+1;seq<=state_->ipc_sequence;++seq){const PocketOSIPCMessage&m=state_->ipc[(seq-1)%POCKETOS_IPC_MESSAGE_CAPACITY];if(m.sequence==seq&&(pocketos::str_eq(m.target,id)||pocketos::str_eq(m.target,"*"))){out=m;return true;}}return false;}
void*PocketOS::app_private_memory(const char*id,size_t requested){if(!state_||!id||requested>POCKETOS_PRIVATE_MEMORY_BYTES)return nullptr;for(size_t i=0;i<state_->app_count&&i<POCKETOS_MAX_APPS;++i)if(pocketos::str_eq(state_->apps[i].id,id))return state_->app_private_memory[i];return nullptr;}
