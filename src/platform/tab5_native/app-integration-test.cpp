#include "pocketos/pocket_os.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
namespace hw=pocketos_peripheral;
using hw::Op;using hw::Status;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);abort();}}while(0)
struct Fixture{
    std::vector<uint16_t> fb=std::vector<uint16_t>(720u*1280u);
    std::vector<uint8_t> file;std::string path;unsigned calls[256]={};
    unsigned released=0,frames_written=0,clock_sets=0,rs_sent=0,grove_io=0,switches=0;
    bool record=false,camera=false;uint32_t t=0;
};
static hw::Result mock(void* p,const hw::Request& r){
    auto& f=*static_cast<Fixture*>(p);CHECK(hw::validate(r));++f.calls[unsigned(r.op)];
    switch(r.op){
    case Op::Snapshot:{hw::Snapshot s{};s.available=s.ready=(1u<<15)-1;s.sd_mib=128;s.usb_mib=64;s.battery_mv=3800;return hw::output(r,s);}
    case Op::ClockRead:{hw::Clock c{2026,12,20,1,2,3};return hw::output(r,c);}
    case Op::ClockSet:++f.clock_sets;break;
    case Op::RtcAlarmRead:{hw::DailyAlarm a{1,2,1,0};return hw::output(r,a);}
    case Op::RtcAlarmSet:CHECK(hw::unpack<hw::DailyAlarm>(r.input).enabled==1);break;
    case Op::PcmStart:f.record=true;break;
    case Op::PcmStop:f.record=false;break;
    case Op::PcmRead:{if(!f.record)return {Status::NotReady,0};hw::PcmBlock b{};b.frames=256;for(unsigned i=0;i<512;++i)b.samples[i]=int16_t(i*3);return hw::output(r,b);}
    case Op::PcmWrite:f.frames_written+=hw::unpack<hw::PcmBlock>(r.input).frames;break;
    case Op::CameraStart:f.camera=true;break;
    case Op::CameraStop:f.camera=false;break;
    case Op::CameraRead:{if(!f.camera)return {Status::NotReady,0};static hw::CameraFrame frame{};frame.sequence++;frame.pixels[0]=0xf800;return hw::output(r,frame);}
    case Op::CameraCapture:CHECK(f.camera);break;
    case Op::CameraPhotoInfo:{hw::CameraPhoto v{};v.width=1600;v.height=1200;v.state=2;strcpy(v.path,"/rc4/still.ppm");return hw::output(r,v);}
    case Op::ExpansionPinRead:{hw::Switch l{1};return hw::output(r,l);}
    case Op::ExpansionPinWrite:CHECK(hw::unpack<hw::ExpansionPin>(r.input).pin==2);break;
    case Op::ExpansionSpiTransfer:{hw::Bytes v{};v.count=hw::unpack<hw::SpiTransfer>(r.input).count;return hw::output(r,v);}
    case Op::ExpansionUartRead:{hw::Bytes v{};v.count=1;return hw::output(r,v);}
    case Op::ExpansionUartWrite:CHECK(hw::unpack<hw::Bytes>(r.input).count==8);break;
    case Op::BleNotification:{hw::Notification v{};v.handle=1;v.count=1;v.bytes[0]=42;return hw::output(r,v);}
    case Op::WifiList:{hw::WifiList l{};l.count=1;strcpy(l.entries[0].ssid,"test-network");return hw::output(r,l);}
    case Op::WifiJoin:{auto w=hw::unpack<hw::WifiCredentials>(r.input);CHECK(!strcmp(w.ssid,"test-network"));break;}
    case Op::BleList:{hw::BleList l{};l.count=1;strcpy(l.entries[0].name,"demo");return hw::output(r,l);}
    case Op::BleConnect:CHECK(!strcmp(hw::unpack<hw::BlePeer>(r.input).name,"demo"));break;
    case Op::BleGattList:{hw::GattList l{};l.count=1;l.entries[0].handle=5;strcpy(l.entries[0].uuid,"180f");return hw::output(r,l);}
    case Op::BleGattRead:CHECK(hw::unpack<hw::GattHandle>(r.input).handle==5);break;
    case Op::BleGattValue:{hw::Bytes v{};v.count=1;v.data[0]=42;return hw::output(r,v);}
    case Op::RsRead:{hw::Bytes v{};v.count=3;v.data[0]=42;return hw::output(r,v);}
    case Op::RsWrite:f.rs_sent+=hw::unpack<hw::Bytes>(r.input).count;break;
    case Op::UsbRead:{hw::HidReport v{};v.kind=1;v.count=8;return hw::output(r,v);}
    case Op::GroveTransfer:{++f.grove_io;hw::Bytes v{};v.count=hw::unpack<hw::GroveTransfer>(r.input).read_size;return hw::output(r,v);}
    case Op::ExpansionPower:case Op::ChargeEnable:case Op::AntennaSelect:++f.switches;break;
    case Op::PpaBenchmark:{hw::PpaBenchmark b{100,10,1};return hw::output(r,b);}
    default:break;
    }
    return {Status::Ok,0};
}
static void release(void* p){auto& f=*static_cast<Fixture*>(p);++f.released;f.record=f.camera=false;}
static bool init(void*,PocketOSPlatformState* s){s->video_ready=true;return true;}
static uint16_t* fb(void* p,size_t* n){auto& f=*static_cast<Fixture*>(p);*n=f.fb.size();return f.fb.data();}
static uint32_t ms(void* p){return static_cast<Fixture*>(p)->t;}
static bool write_file(void* p,const char* path,const void* bytes,size_t size){auto& f=*static_cast<Fixture*>(p);f.path=path;auto* d=static_cast<const uint8_t*>(bytes);f.file.assign(d,d+size);return true;}
static bool read_file(void* p,const char* path,void* bytes,size_t cap,size_t* n){auto& f=*static_cast<Fixture*>(p);if(f.path!=path||f.file.size()>cap)return false;memcpy(bytes,f.file.data(),f.file.size());*n=f.file.size();return true;}
static void test(){
    Fixture f{};PocketOSPlatform p{};p.user=&f;p.video_width=720;p.video_height=1280;p.video_framebuffer=fb;p.init=init;p.millis=ms;p.storage_write=write_file;p.storage_read=read_file;
    PocketOS os(p,{hw::Version,&f,mock,release});CHECK(os.init());
    PocketOSAppContext denied(&os,"LAUNCHER");hw::Snapshot s{};CHECK(denied.peripheral(hw::read(Op::Snapshot,s)).status==Status::Denied);
    size_t count=0;PocketOSApp* apps=pocket_os_default_apps(count);PocketOSApp* app=nullptr;
    for(size_t i=0;i<count;++i)if(!strcmp(apps[i].id,"HARDWARE"))app=&apps[i];
    CHECK(app&&app->event&&app->update&&app->init&&app->exit);
    CHECK(denied.launch_app("HARDWARE"));
    PocketOSAppContext c(&os,"HARDWARE");CHECK(c.peripheral(hw::read(Op::Snapshot,s)).status==Status::Ok);
    auto tap=[&](int row,bool right=false){CHECK(app->event(c,{PocketOSEventType::Tap,int16_t(right?600:50),int16_t(94+64*row+5)}));};
    auto next=[&](){CHECK(app->event(c,{PocketOSEventType::Tap,600,1250}));};
    auto draw=[&](){f.t+=20;app->update(c);};
    draw();tap(2); // Overview -> PCM
    tap(2);
    for(int i=0;i<5;++i)draw();CHECK(!f.record);CHECK(f.calls[unsigned(Op::PcmRead)]==32);
    tap(3);CHECK(f.path=="/rc4/clip.wav");CHECK(f.file.size()==44+8192*4);CHECK(!memcmp(f.file.data(),"RIFF",4));CHECK(!memcmp(f.file.data()+8,"WAVEfmt ",8));
    tap(2,true);for(int i=0;i<10;++i)draw();CHECK(f.frames_written==8192);
    next();tap(0);draw();CHECK(f.camera);
    tap(0,true);CHECK(f.path=="/rc4/camera.ppm");CHECK(f.file.size()>hw::CameraWidth*hw::CameraHeight*3);CHECK(!memcmp(f.file.data(),"P6",2));
    tap(1);draw();CHECK(f.calls[unsigned(Op::CameraCapture)]==1);CHECK(f.calls[unsigned(Op::CameraPhotoInfo)]>0);
    next();CHECK(!f.camera);draw();tap(2);draw();tap(2,true);tap(4);tap(4,true);CHECK(f.calls[unsigned(Op::WifiJoin)]==1);CHECK(f.calls[unsigned(Op::WifiLeave)]==1);
    next();tap(0);draw();tap(0,true);CHECK(f.calls[unsigned(Op::BleScan)]==1);CHECK(f.calls[unsigned(Op::BleList)]>0);tap(3,true);tap(4);tap(0);draw();tap(2,true);draw();CHECK(f.calls[unsigned(Op::BleConnect)]==1);CHECK(f.calls[unsigned(Op::BleGattRead)]==1);CHECK(f.calls[unsigned(Op::BleDiscover)]==1);tap(5);CHECK(f.calls[unsigned(Op::BleSecure)]==1);
    next();draw();tap(4);CHECK(f.path=="/usb/rc4/probe.bin");CHECK(f.file.size()==64);
    next();draw();tap(2,true);CHECK(f.rs_sent==8);CHECK(f.calls[unsigned(Op::RsRead)]>0);
    next();tap(2);tap(2,true);CHECK(f.grove_io==2);
    next();tap(2,true);tap(3,true);tap(4);CHECK(f.clock_sets==1);tap(7,true);CHECK(f.calls[unsigned(Op::RtcAlarmSet)]==1);tap(6,true);CHECK(f.calls[unsigned(Op::RtcAlarmClear)]==1);
    next();tap(2,true);tap(3);tap(4);tap(5);CHECK(f.switches==3);
    next();tap(1);CHECK(f.path=="/rc4/probe.bin");tap(1,true);CHECK(f.calls[unsigned(Op::SdRemount)]==1);
    next();draw();tap(1,true);tap(2,true);tap(3);tap(3,true);tap(4,true);
    CHECK(f.calls[unsigned(Op::ExpansionPinRead)]==1);CHECK(f.calls[unsigned(Op::ExpansionPinWrite)]==1);
    CHECK(f.calls[unsigned(Op::ExpansionSpiTransfer)]==1);CHECK(f.calls[unsigned(Op::ExpansionUartRead)]==1);CHECK(f.calls[unsigned(Op::ExpansionUartWrite)]==1);
    CHECK(c.launch_app("LAUNCHER"));CHECK(f.released==1);
    CHECK(c.peripheral(hw::read(Op::Snapshot,s)).status==Status::Ok); // native permission, not process isolation
    puts("PocketOS Hardware app: complete simulated gesture -> service -> provider -> file/render lifecycle PASS");
}
int main(){test();printf("Integration assertions: %d\n",checks);}
