#include "pocketos/platform.h"
#include "pocketos/settings.h"
#if defined(ARDUINO_ARCH_ESP32) && !defined(POCKET_OS_PLATFORM_GTEST)
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Arduino_GFX_Library.h>
#include <TCA9554.h>
#include <SensorQMI8658.hpp>
#include <SensorPCF85063.hpp>
#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>
#include <FS.h>
#include <SD_MMC.h>
#include <NiusAudio.h>

namespace {
constexpr int SDA=15,SCL=14;
constexpr int LCD_D0=4,LCD_D1=5,LCD_D2=6,LCD_D3=7,LCD_SCLK=11,LCD_CS=12;
constexpr int W=368,H=448;
constexpr uint8_t TOUCH=0x38,IOX=0x20;
constexpr int TOUCH_INT=21,BUTTON=0,BUTTON_EX=4;
constexpr int SD_CLK=2,SD_CMD=1,SD_DATA=3,SD_POWER=7;
constexpr int AUDIO_PA=46;

TCA9554 io(IOX);
Arduino_DataBus*bus=new Arduino_ESP32QSPI(
    LCD_CS,LCD_SCLK,LCD_D0,LCD_D1,LCD_D2,LCD_D3);
Arduino_SH8601*lcd=new Arduino_SH8601(bus,GFX_NOT_DEFINED,0,W,H);
SensorQMI8658 imu;
SensorPCF85063 rtc;
XPowersPMU pmu;
NiusAudioWeActEs8311Board audio;
uint16_t*FRAME=nullptr;
uint16_t*SCRATCH=nullptr;
PocketOSPlatformState*STATE=nullptr;
volatile bool touch_irq=false;
bool io_ok=false;
int DISPLAY_ORIENTATION=0,DISPLAY_WIDTH=W,DISPLAY_HEIGHT=H;
uint8_t DISPLAY_ROTATION=0;
bool DISPLAY_FORCE_FULL=true;

uint8_t rotation_index(int degrees){
    switch(degrees){
        case 90:return 1;
        case 180:return 2;
        case 270:return 3;
        default:return 0;
    }
}

void apply_rotation(){
    const uint8_t next=rotation_index(DISPLAY_ORIENTATION);
    if(next==DISPLAY_ROTATION)return;
    lcd->setRotation(next);
    DISPLAY_ROTATION=next;
    DISPLAY_FORCE_FULL=true;
}

void ARDUINO_ISR_ATTR touch_isr(){touch_irq=true;}

bool read_touch(PocketOSPlatformState&s){
    Wire.beginTransmission(TOUCH);
    Wire.write(0x02);
    if(Wire.endTransmission(false)!=0||
       Wire.requestFrom(TOUCH,(size_t)5,true)!=5)return false;
    const uint8_t fingers=Wire.read()&0x0F;
    const uint8_t xh=Wire.read(),xl=Wire.read(),yh=Wire.read(),yl=Wire.read();
    s.touching=fingers!=0;
    if(!s.touching)return true;

    const int raw_x=((xh&0x0F)<<8)|xl;
    const int raw_y=((yh&0x0F)<<8)|yl;
    int x=raw_x,y=raw_y;
    if(DISPLAY_ORIENTATION==90){x=H-1-raw_y;y=raw_x;}
    else if(DISPLAY_ORIENTATION==180){x=W-1-raw_x;y=H-1-raw_y;}
    else if(DISPLAY_ORIENTATION==270){x=raw_y;y=W-1-raw_x;}
    s.touch_x=(uint16_t)constrain(x,0,DISPLAY_WIDTH-1);
    s.touch_y=(uint16_t)constrain(y,0,DISPLAY_HEIGHT-1);
    return true;
}
bool init(void*,PocketOSPlatformState*s){
    STATE=s;Serial.begin(115200);Wire.begin(SDA,SCL);io_ok=io.begin();
    if(io_ok){
        io.pinMode1(0,OUTPUT);io.pinMode1(1,OUTPUT);io.pinMode1(2,OUTPUT);
        io.write1(0,LOW);io.write1(1,LOW);io.write1(2,LOW);delay(20);
        io.write1(0,HIGH);io.write1(1,HIGH);io.write1(2,HIGH);
        io.pinMode1(BUTTON_EX,INPUT);
    }
    s->video_ready=lcd->begin(80000000);
    FRAME=(uint16_t*)ps_malloc((size_t)W*H*2);
    SCRATCH=(uint16_t*)ps_malloc((size_t)W*H*2);
    s->video_ready=s->video_ready&&FRAME&&SCRATCH;
    pinMode(TOUCH_INT,INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(TOUCH_INT),touch_isr,FALLING);
    s->touch_ready=true;pinMode(BUTTON,INPUT_PULLUP);s->buttons_ready=true;

    s->imu_ready=imu.begin(Wire,QMI8658_L_SLAVE_ADDRESS,SDA,SCL);
    if(s->imu_ready){
        s->imu_ready=imu.configAccelerometer(
            SensorQMI8658::ACC_RANGE_2G,SensorQMI8658::ACC_ODR_125Hz)>=0&&
            imu.configGyroscope(
                SensorQMI8658::GYR_RANGE_256DPS,
                SensorQMI8658::GYR_ODR_112_1Hz)>=0;
        if(s->imu_ready){imu.enableAccelerometer();imu.enableGyroscope();}
    }

    s->rtc_ready=rtc.begin(Wire,SDA,SCL);
    s->power_ready=pmu.begin(Wire,AXP2101_SLAVE_ADDRESS,SDA,SCL);
    s->storage_ready=false;
    if(io_ok){
        io.pinMode1(SD_POWER,OUTPUT);io.write1(SD_POWER,HIGH);delay(200);
        if(SD_MMC.setPins(SD_CLK,SD_CMD,SD_DATA)&&
           SD_MMC.begin("/sdcard",true)&&SD_MMC.cardType()!=CARD_NONE){
            s->storage_ready=true;
            s->storage_mb=(uint32_t)(SD_MMC.cardSize()/(1024ULL*1024ULL));
        }
    }
    // The ES8311 codec can initialize while the board amplifier remains off.
    // Waveshare's reference sequence enables this PA pin before starting I2S.
    pinMode(AUDIO_PA,OUTPUT);
    digitalWrite(AUDIO_PA,HIGH);
    audio.useWire(Wire);
    audio.setControlPins(-1,SDA,SCL,16);
    audio.setAudioPins(9,10,45,8);
    audio.setFormat(16000,16,2);
    s->audio_ready=audio.begin()&&audio.beginAudio();
    if(s->audio_ready){
        audio.setMuted(false);
        audio.setOutputVolume(85);
    }else{
        Serial.print("PocketOS audio: ");
        Serial.println(audio.lastMessage());
    }
    WiFi.mode(WIFI_STA);WiFi.begin(POCKETOS_WIFI_ESSID,POCKETOS_WIFI_PASSWORD);
    s->network_ready=true;s->serial_ready=true;
    return s->video_ready;
}
void update(void*,PocketOSPlatformState*s){
    s->repl_text_length=0;s->repl_text[0]=0;s->repl_backspace_count=0;s->repl_submit_count=0;
    while(Serial.available()){
        const int ch=Serial.read();
        if(ch=='\r'||ch=='\n'){if(s->repl_submit_count<255)++s->repl_submit_count;}
        else if(ch==8||ch==127){if(s->repl_backspace_count<255)++s->repl_backspace_count;}
        else if(ch>=32&&s->repl_text_length+1<sizeof(s->repl_text)){
            s->repl_text[s->repl_text_length++]=(char)ch;s->repl_text[s->repl_text_length]=0;
        }
    }
    static uint32_t last_touch=0,last_imu=0,last_rtc=0,last_power=0;
    s->cpu_mhz=(uint32_t)getCpuFrequencyMhz();s->cpu_cores=2;
    uint32_t now=millis();
    if(touch_irq||s->touching&&now-last_touch>25){touch_irq=false;last_touch=now;read_touch(*s);}
    static bool l0=false,r0=false;
    bool l=digitalRead(BUTTON)==LOW,r=io_ok&&io.read1(BUTTON_EX)==HIGH;
    if(l&&!l0)++s->button_left_count;if(r&&!r0)++s->button_right_count;l0=l;r0=r;
    if(s->imu_ready&&now-last_imu>=20){
        last_imu=now;
        if(imu.getDataReady()){
            imu.getAccelerometer(s->accel_x,s->accel_y,s->accel_z);
            imu.getGyroscope(s->gyro_x,s->gyro_y,s->gyro_z);
        }
    }
    if(s->rtc_ready&&now-last_rtc>=250){
        last_rtc=now;auto d=rtc.getDateTime();s->rtc_hour=d.getHour();s->rtc_minute=d.getMinute();s->rtc_second=d.getSecond();
    }
    if(s->power_ready&&now-last_power>=500){
        last_power=now;s->charging=pmu.isCharging();s->battery_mv=pmu.getBattVoltage();s->battery_percent=pmu.isBatteryConnect()?pmu.getBatteryPercent():0;
    }
    int n=WiFi.scanComplete();
    if(s->wifi_scanning&&n!=WIFI_SCAN_RUNNING){
        s->wifi_scanning=false;s->wifi_count=n>0?n:0;
        if(n>0){
            int best=0;for(int i=1;i<n;++i)if(WiFi.RSSI(i)>WiFi.RSSI(best))best=i;
            s->wifi_rssi=WiFi.RSSI(best);strncpy(s->wifi_ssid,WiFi.SSID(best).c_str(),31);s->wifi_ssid[31]=0;
        }
        WiFi.scanDelete();
    }
}
uint16_t*fb(void*,size_t*c){
    if(c)*c=(size_t)W*H;
    return FRAME;
}

void blit(void*,int x,int y,int w,int h,const uint16_t*p,int stride){
    if(!lcd||!p||w<=0||h<=0)return;
    apply_rotation();
    if(DISPLAY_FORCE_FULL){
        lcd->draw16bitRGBBitmap(0,0,FRAME,DISPLAY_WIDTH,DISPLAY_HEIGHT);
        DISPLAY_FORCE_FULL=false;
        return;
    }
    if(stride==w){
        lcd->draw16bitRGBBitmap(x,y,(uint16_t*)p,w,h);
        return;
    }
    for(int row=0;row<h;++row){
        memcpy(SCRATCH+(size_t)row*w,p+(size_t)row*stride,(size_t)w*2);
    }
    lcd->draw16bitRGBBitmap(x,y,SCRATCH,w,h);
}

void brightness(void*,int pct){
    const uint8_t value=(uint8_t)(constrain(pct,5,100)*255/100);
    bus->beginWrite();
    bus->writeCommand(0x51);
    bus->write(value);
    bus->endWrite();
}

void orientation(void*,int degrees){
    DISPLAY_ORIENTATION=degrees==90||degrees==180||degrees==270?degrees:0;
    DISPLAY_WIDTH=DISPLAY_ORIENTATION%180?H:W;
    DISPLAY_HEIGHT=DISPLAY_ORIENTATION%180?W:H;
    DISPLAY_FORCE_FULL=true;
}

void scan(void*){
    if(!STATE)return;
    STATE->wifi_scanning=true;
    WiFi.scanDelete();
    WiFi.scanNetworks(true,true);
}

void serial(void*,const char*t){if(t)Serial.println(t);}
void restart(void*){Serial.flush();ESP.restart();}
void tone(void*,int hz,int ms){
    if(audio.audioReady()&&hz>0&&ms>0)audio.playTone(hz,ms);
}
void volume(void*,int percent){
    if(audio.audioReady())audio.setOutputVolume(constrain(percent,0,100));
}
int http(void*,const char*method,const char*url,const char*body,char*out,size_t cap){if(out&&cap)out[0]=0;if(WiFi.status()!=WL_CONNECTED||!url)return-1;HTTPClient client;if(!client.begin(url))return-2;const int status=strcmp(method,"POST")==0?client.POST(body?(uint8_t*)body:nullptr,body?strlen(body):0):client.GET();if(out&&cap&&status>0){String payload=client.getString();strncpy(out,payload.c_str(),cap-1);out[cap-1]=0;}client.end();return status;}
bool storage_read(void*,const char*path,void*out,size_t cap,size_t*size){if(size)*size=0;if(!path||!out||strstr(path,".."))return false;String full=String("/")+path;File f=SD_MMC.open(full,FILE_READ);if(!f)return false;size_t got=f.read((uint8_t*)out,cap);f.close();if(size)*size=got;return true;}
bool storage_write(void*,const char*path,const void*data,size_t size){if(!path||strstr(path,"..")||(!data&&size))return false;SD_MMC.mkdir("/apps");String full=String("/")+path;File f=SD_MMC.open(full,FILE_WRITE);if(!f)return false;const bool ok=f.write((const uint8_t*)data,size)==size;f.close();return ok;}
}
PocketOSPlatform pocket_os_platform_default(){PocketOSPlatform p;p.video_width=W;p.video_height=H;p.init=init;p.update=update;p.millis=[](void*){return ::millis();};p.micros=[](void*){return ::micros();};p.delay_ms=[](void*,uint32_t n){delay(n);};p.video_framebuffer=fb;p.video_blit_rgb565=blit;p.video_brightness=brightness;p.video_orientation=orientation;p.audio_tone=tone;p.audio_volume=volume;p.network_scan=scan;p.network_http=http;p.storage_read=storage_read;p.storage_write=storage_write;p.serial_write=serial;p.repl_write=serial;p.restart=restart;return p;}
#endif
