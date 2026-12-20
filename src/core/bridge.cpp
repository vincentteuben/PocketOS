#include "pocketos/internal.h"
namespace pocketos {
static void value_text(const PocketOSValue&v,char*out,size_t n){switch(v.type){case PocketOSValueType::Bool:snprintf(out,n,"%s",v.b?"true":"false");break;case PocketOSValueType::Int:snprintf(out,n,"%ld",(long)v.i);break;case PocketOSValueType::Float:snprintf(out,n,"%.3f",v.f);break;case PocketOSValueType::String:snprintf(out,n,"%s",v.s);break;default:snprintf(out,n,"-");break;}}
static size_t total_registry(PocketOS::State*s){return s->core_registry.size()+s->driver_registry.size()+s->service_registry.size()+s->app_registry.size();}
static const RegistryEntry* nth_registry(PocketOS::State*s,size_t i,const char*&group){if(i<s->core_registry.size()){group="CORE";return s->core_registry.nth(i);}i-=s->core_registry.size();if(i<s->driver_registry.size()){group="DRIVERS";return s->driver_registry.nth(i);}i-=s->driver_registry.size();if(i<s->service_registry.size()){group="SERVICES";return s->service_registry.nth(i);}i-=s->service_registry.size();group="APPS";return s->app_registry.nth(i);}
void publish_core_bridge(PocketOS&os){auto*s=S(&os);uint32_t now=os.clock_millis();
s->service_registry.set("/SYSINFO/fps",PocketOSValue::real(s->fps),now);
s->service_registry.set("/SYSINFO/draw_us",PocketOSValue::integer((int)s->draw_us),now);
s->service_registry.set("/SYSINFO/loop_us",PocketOSValue::integer((int)s->loop_us),now);
s->service_registry.set("/SYSINFO/blit_us",PocketOSValue::integer((int)s->hw.video_blit_us),now);
s->service_registry.set("/SYSINFO/video_bytes",PocketOSValue::integer((int)s->hw.video_bytes_last),now);
s->service_registry.set("/SYSINFO/uptime_ms",PocketOSValue::integer((int)now),now);
s->service_registry.set("/SYSINFO/driver_count",PocketOSValue::integer((int)s->driver_count),now);
s->service_registry.set("/SYSINFO/service_count",PocketOSValue::integer((int)s->service_count),now);
s->service_registry.set("/SYSINFO/app_count",PocketOSValue::integer((int)s->app_count),now);
s->service_registry.set("/SYSINFO/target_fps",PocketOSValue::integer(s->target_fps),now);
s->service_registry.set("/SYSINFO/core_mode",PocketOSValue::integer((int)s->core_mode),now);
s->service_registry.set("/SYSINFO/cpu_mhz",PocketOSValue::integer((int)s->hw.cpu_mhz),now);
s->service_registry.set("/SYSINFO/cpu_cores",PocketOSValue::integer((int)s->hw.cpu_cores),now);
s->service_registry.set("/SYSINFO/cpu_load_pct",PocketOSValue::real(s->hw.cpu_load_percent),now);
s->service_registry.set("/SYSINFO/animations",PocketOSValue::boolean(s->animations),now);
s->service_registry.set("/SYSINFO/state_bytes",PocketOSValue::integer((int)sizeof(PocketOS::State)),now);
s->service_registry.set("/SYSINFO/state_capacity",PocketOSValue::integer((int)PocketOS::STATE_STORAGE_BYTES),now);
s->service_registry.set("/SYSINFO/framebuffer_bytes",PocketOSValue::integer(s->graphics.ready()?s->graphics.width()*s->graphics.height()*2:0),now);
const int budget_us=1000000/clamp_int(s->target_fps,10,60);
const float workload=clamp_float(s->loop_us*100.0f/budget_us,0.0f,100.0f);s->hw.cpu_load_percent=workload;
s->service_registry.set("/SYSINFO/workload_pct",PocketOSValue::real(workload),now);
s->service_registry.set("/SYSINFO/current_app",PocketOSValue::string(s->app_count?s->apps[s->current_app].id:"HEADLESS"),now);
s->service_registry.set("/IDENTITY/address",PocketOSValue::string(POCKETOS_IDENTITY_ADDRESS),now);
s->service_registry.set("/IDENTITY/owner",PocketOSValue::string(POCKETOS_IDENTITY_OWNER),now);
s->service_registry.set("/APPMGR/count",PocketOSValue::integer((int)s->app_count),now);for(size_t i=0;i<s->app_count;++i){char p[64];snprintf(p,sizeof(p),"/APPMGR/item%u_id",(unsigned)i);s->service_registry.set(p,PocketOSValue::string(s->apps[i].id),now);snprintf(p,sizeof(p),"/APPMGR/item%u_name",(unsigned)i);s->service_registry.set(p,PocketOSValue::string(s->apps[i].manifest.display_name?s->apps[i].manifest.display_name:s->apps[i].id),now);snprintf(p,sizeof(p),"/APPMGR/item%u_desc",(unsigned)i);s->service_registry.set(p,PocketOSValue::string(s->apps[i].description),now);}
size_t total=total_registry(s);s->service_registry.set("/SYSREG/count",PocketOSValue::integer((int)total),now);int start=clamp_int(s->service_registry.get_int("/SYSREG/view_start",0),0,total?(int)total-1:0);for(int row=0;row<7;++row){char p[40],value[40];int idx=start+row;const char*group="";const RegistryEntry*e=idx<(int)total?nth_registry(s,(size_t)idx,group):nullptr;snprintf(p,sizeof(p),"/SYSREG/row%d_group",row);s->service_registry.set(p,PocketOSValue::string(e?group:""),now);snprintf(p,sizeof(p),"/SYSREG/row%d_path",row);s->service_registry.set(p,PocketOSValue::string(e?e->path:""),now);snprintf(p,sizeof(p),"/SYSREG/row%d_value",row);if(e)value_text(e->value,value,sizeof(value));else value[0]=0;s->service_registry.set(p,PocketOSValue::string(value),now);}
}
}
