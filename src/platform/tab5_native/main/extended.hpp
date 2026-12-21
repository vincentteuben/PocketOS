// Included inside the private board namespace, after the base platform's I/O.
// Nothing in this file is visible to PocketOS applications or Core.
bool write_reg(i2c_master_dev_handle_t dev,uint8_t reg,uint8_t value){
    const uint8_t bytes[]={reg,value};return dev&&i2c_master_transmit(dev,bytes,sizeof(bytes),30)==ESP_OK;
}
bool read_calendar(hw::Clock& out){
    uint8_t bytes[7],flag=0;
    return reg_read(b.rtc,0x10,bytes,7)&&reg_read(b.rtc,0x1d,&flag,1)&&decode_clock(bytes,flag,out);
}
bool write_calendar(const hw::Clock& clock){
    uint8_t bytes[7],ctrl,flag;
    if(!encode_clock(clock,bytes)||!reg_read(b.rtc,0x1e,&ctrl,1)||!reg_read(b.rtc,0x1d,&flag,1))return false;
    const bool lost=flag&2;uint8_t resume=ctrl&0x3f;
    if(lost){
        uint8_t ext,ctrl1,offset;
        if(!reg_read(b.rtc,0x1c,&ext,1)||!reg_read(b.rtc,0x1f,&ctrl1,1)||!reg_read(b.rtc,0x30,&offset,1))return false;
        // Epson RX8130 initialization: disable timer/interrupt/test, preserve
        // board charging and backup-supply configuration. Explicit SET only.
        if(!write_reg(b.rtc,0x30,offset&0x7f)||!write_reg(b.rtc,0x1c,ext&0xef))return false;
        resume=ctrl&0x07;
        if(!write_reg(b.rtc,0x1f,uint8_t((ctrl1&0xf7)|0x10)))return false;
    }
    uint8_t data[8]={0x10};memcpy(data+1,bytes,7);
    if(!write_reg(b.rtc,0x1e,uint8_t(resume|0x40)))return false;
    const bool written=i2c_master_transmit(b.rtc,data,sizeof(data),30)==ESP_OK;
    const bool resumed=write_reg(b.rtc,0x1e,resume);
    if(!written||!resumed)return false;
    if(lost){uint8_t current=0;if(!reg_read(b.rtc,0x1d,&current,1)||!write_reg(b.rtc,0x1d,current&0xbd))return false;}
    hw::Clock check{};return read_calendar(check);
}
bool read_alarm(hw::DailyAlarm& out){
    uint8_t raw[3],flag,ctrl;
    return reg_read(b.rtc,0x17,raw,3)&&reg_read(b.rtc,0x1d,&flag,1)&&reg_read(b.rtc,0x1e,&ctrl,1)&&decode_daily_alarm(raw,flag,ctrl,out);
}
bool clear_alarm(){
    uint8_t flag;
    return reg_read(b.rtc,0x1d,&flag,1)&&write_reg(b.rtc,0x1d,uint8_t(flag&~AlarmFlag));
}
bool write_alarm(const hw::DailyAlarm& alarm){
    uint8_t raw[3],flag,ctrl;
    if(!encode_daily_alarm(alarm,raw)||!reg_read(b.rtc,0x1d,&flag,1)||(flag&VoltageLost)||!reg_read(b.rtc,0x1e,&ctrl,1))return false;
    ctrl=uint8_t(ctrl&~AlarmEnable);
    if(!write_reg(b.rtc,0x1e,ctrl))return false;
    // AIE disabled throughout programming. On failure it remains disabled.
    const uint8_t bytes[]={0x17,raw[0],raw[1],raw[2]};
    if(i2c_master_transmit(b.rtc,bytes,sizeof(bytes),30)!=ESP_OK||!clear_alarm())return false;
    return !alarm.enabled||write_reg(b.rtc,0x1e,uint8_t(ctrl|AlarmEnable));
}
int8_t exp_read(esp_io_expander_handle_t handle,unsigned pin){
    uint32_t mask=0;return handle&&esp_io_expander_get_level(handle,1u<<pin,&mask)==ESP_OK?int8_t((mask>>pin)&1):-1;
}
bool exp_write(esp_io_expander_handle_t handle,unsigned pin,bool value){
    if(!handle)return false;
    // Set output latch before direction, to avoid a transient opposite level.
    return esp_io_expander_set_level(handle,1u<<pin,value)==ESP_OK&&esp_io_expander_set_dir(handle,1u<<pin,IO_EXPANDER_OUTPUT)==ESP_OK;
}
#if CONFIG_POCKETOS_TAB5_CAMERA
bool photo_write(void* arg,const void* bytes,size_t count){
    return b.camera_requested&&fwrite(bytes,1,count,static_cast<FILE*>(arg))==count;
}
hw::CameraPhoto save_full_photo(const uint8_t* src,size_t size,unsigned w,unsigned h,size_t stride){
    hw::CameraPhoto out{};out.state=3;
    if(!b.sd_lock||xSemaphoreTake(b.sd_lock,pdMS_TO_TICKS(100))!=pdTRUE)return out;
    do{
        if(!b.ready.sd||!b.camera_requested)break;
        char directory[128];
        if(!storage_path(SDROOT,"/rc4",directory,sizeof(directory)))break;
        mkdir(SDROOT,0770);mkdir(directory,0770);
        char path[128],temp[136];struct stat st{};bool free_path=false;
        for(unsigned i=0;i<100;++i){
            snprintf(out.path,sizeof(out.path),"/rc4/still-%08lx-%02u.ppm",(unsigned long)ms(nullptr),i);
            if(!storage_path(SDROOT,out.path,path,sizeof(path)))break;
            snprintf(temp,sizeof(temp),"%s.part",path);
            if(stat(path,&st)!=0&&errno==ENOENT&&stat(temp,&st)!=0&&errno==ENOENT){free_path=true;break;}
        }
        if(!free_path)break;
        FILE* file=fopen(temp,"wb");if(!file)break;
        const bool ok=full_ppm(src,size,w,h,stride,photo_write,file);
        const bool flushed=fflush(file)==0;
        const bool closed=fclose(file)==0;
        if(!ok||!flushed||!closed||!b.camera_requested||rename(temp,path)!=0){unlink(temp);break;}
        out.state=2;out.width=uint16_t(w);out.height=uint16_t(h);
    }while(false);
    if(out.state!=2)out.path[0]=0;
    xSemaphoreGive(b.sd_lock);return out;
}
void camera_worker(void*){
    int fd=-1;bool streaming=false;
    void* buffers[2]={MAP_FAILED,MAP_FAILED};size_t sizes[2]={};v4l2_requestbuffers req{};
    b.camera_failed=false;
    do{
        if(!b.ready.camera){bsp_camera_cfg_t cfg{};if(bsp_camera_start(&cfg)!=ESP_OK)break;b.ready.camera=true;}
        fd=open(BSP_CAMERA_DEVICE,O_RDWR);if(fd<0)break;
        v4l2_format fmt{};fmt.type=V4L2_BUF_TYPE_VIDEO_CAPTURE;
        if(ioctl(fd,VIDIOC_G_FMT,&fmt)<0)break;
        fmt.fmt.pix.pixelformat=V4L2_PIX_FMT_RGB565;
        if(ioctl(fd,VIDIOC_S_FMT,&fmt)<0||fmt.fmt.pix.pixelformat!=V4L2_PIX_FMT_RGB565)break;
        req.count=2;req.type=V4L2_BUF_TYPE_VIDEO_CAPTURE;req.memory=V4L2_MEMORY_MMAP;
        if(ioctl(fd,VIDIOC_REQBUFS,&req)<0||req.count<1||req.count>2)break;
        bool mapped=true;
        for(unsigned i=0;i<req.count;++i){
            v4l2_buffer q{};q.index=i;q.type=req.type;q.memory=req.memory;
            if(ioctl(fd,VIDIOC_QUERYBUF,&q)<0){mapped=false;break;}
            sizes[i]=q.length;buffers[i]=mmap(nullptr,q.length,PROT_READ|PROT_WRITE,MAP_SHARED,fd,q.m.offset);
            if(buffers[i]==MAP_FAILED||ioctl(fd,VIDIOC_QBUF,&q)<0){mapped=false;break;}
        }
        if(!mapped)break;
        int type=req.type;
        if(ioctl(fd,VIDIOC_STREAMON,&type)<0)break;
        streaming=true;
        timeval timeout{0,250000};
        if(ioctl(fd,VIDIOC_S_DQBUF_TIMEOUT,&timeout)<0)break;
        unsigned timeouts=0;
        while(b.camera_requested){
            v4l2_buffer q{};q.type=req.type;q.memory=req.memory;
            if(ioctl(fd,VIDIOC_DQBUF,&q)<0){if((errno==ETIMEDOUT||errno==EAGAIN)&&++timeouts<20)continue;break;}
            if(q.index>=req.count)break;
            timeouts=0;
            bool ok=false;
            if(q.bytesused<=sizes[q.index]&&xSemaphoreTake(b.camera_lock,pdMS_TO_TICKS(40))==pdTRUE){
                const size_t stride=fmt.fmt.pix.bytesperline?fmt.fmt.pix.bytesperline:size_t(fmt.fmt.pix.width)*2;
                ok=thumbnail(static_cast<const uint8_t*>(buffers[q.index]),q.bytesused,fmt.fmt.pix.width,fmt.fmt.pix.height,stride,*b.preview);
                if(ok){++b.preview->sequence;b.camera_has_frame=true;}
                xSemaphoreGive(b.camera_lock);
            }
            if(ok&&b.photo_requested.exchange(false)){
                const size_t stride=fmt.fmt.pix.bytesperline?fmt.fmt.pix.bytesperline:size_t(fmt.fmt.pix.width)*2;
                auto result=save_full_photo(static_cast<const uint8_t*>(buffers[q.index]),q.bytesused,fmt.fmt.pix.width,fmt.fmt.pix.height,stride);
                if(xSemaphoreTake(b.camera_lock,portMAX_DELAY)==pdTRUE){b.photo=result;xSemaphoreGive(b.camera_lock);}
            }
            if(ioctl(fd,VIDIOC_QBUF,&q)<0)break;
            if(!ok){b.camera_failed=true;break;}
        }
    }while(false);
    if(b.camera_requested)b.camera_failed=true;
    if(streaming){int type=req.type;ioctl(fd,VIDIOC_STREAMOFF,&type);}
    for(int i=0;i<2;++i)if(buffers[i]!=MAP_FAILED)munmap(buffers[i],sizes[i]);
    if(fd>=0){req.count=0;ioctl(fd,VIDIOC_REQBUFS,&req);close(fd);}
    b.camera_requested=false;
    b.photo_requested=false;
    if(xSemaphoreTake(b.camera_lock,portMAX_DELAY)==pdTRUE){if(b.photo.state==1)b.photo.state=3;xSemaphoreGive(b.camera_lock);}
    b.camera_running=false;b.camera_has_frame=false;
    vTaskDelete(nullptr);
}
#endif
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
uint8_t ble_addr_type=0;
int ble_gap_event(struct ble_gap_event* e,void*){
    if(e->type==BLE_GAP_EVENT_CONNECT){if(b.ble_lock&&xSemaphoreTake(b.ble_lock,0)==pdTRUE){b.notification_pending=false;xSemaphoreGive(b.ble_lock);}b.ble_connecting=false;b.ble_conn=e->connect.status==0?e->connect.conn_handle:0xffff;return 0;}
    if(e->type==BLE_GAP_EVENT_DISCONNECT){b.ble_conn=0xffff;b.ble_connecting=false;b.gatt_busy=false;b.gatt_error=true;return 0;}
    if(e->type==BLE_GAP_EVENT_DISC_COMPLETE){b.ble_scanning=false;return 0;}
    if(e->type==BLE_GAP_EVENT_NOTIFY_RX){
        if(b.ble_lock&&xSemaphoreTake(b.ble_lock,0)==pdTRUE){
            const auto* om=e->notify_rx.om;size_t n=om?OS_MBUF_PKTLEN(om):0;
            hw::Notification event{};
            if(e->notify_rx.attr_handle&&n<=sizeof(event.bytes)&&om&&os_mbuf_copydata(om,0,int(n),event.bytes)==0){
                event.handle=e->notify_rx.attr_handle;event.count=uint16_t(n);b.notification=event;b.notification_pending=true;
            }
            xSemaphoreGive(b.ble_lock);
        }
        return 0;
    }
    if(e->type!=BLE_GAP_EVENT_DISC||!b.ble_lock||xSemaphoreTake(b.ble_lock,0)!=pdTRUE)return 0;
    auto& l=b.ble_list;unsigned i=0;
    for(;i<l.count;++i)if(l.entries[i].address_type==e->disc.addr.type&&memcmp(l.entries[i].address,e->disc.addr.val,6)==0)break;
    if(i<12){
        if(i==l.count)++l.count;
        auto& p=l.entries[i];memcpy(p.address,e->disc.addr.val,6);p.address_type=e->disc.addr.type;p.rssi=e->disc.rssi;
        struct ble_hs_adv_fields f{};
        if(ble_hs_adv_parse_fields(&f,e->disc.data,e->disc.length_data)==0&&f.name&&f.name_len){
            unsigned n=f.name_len>=sizeof(p.name)?sizeof(p.name)-1:f.name_len;memcpy(p.name,f.name,n);p.name[n]=0;
        }
    }
    xSemaphoreGive(b.ble_lock);return 0;
}
int gatt_characteristic(uint16_t,const struct ble_gatt_error* error,const struct ble_gatt_chr* chr,void*){
    if(error->status==BLE_HS_EDONE){b.gatt_busy=false;return 0;}
    if(error->status!=0||!chr){b.gatt_error=true;b.gatt_busy=false;return 0;}
    if(xSemaphoreTake(b.ble_lock,pdMS_TO_TICKS(20))!=pdTRUE){b.gatt_error=true;return 0;}
    if(b.gatt_list.count<16){auto& v=b.gatt_list.entries[b.gatt_list.count++];v.handle=chr->val_handle;v.properties=chr->properties;ble_uuid_to_str(&chr->uuid.u,v.uuid);}
    xSemaphoreGive(b.ble_lock);return 0;
}
int gatt_complete(uint16_t,const struct ble_gatt_error* error,struct ble_gatt_attr* attr,void*){
    bool ok=error->status==0;
    if(ok&&b.gatt_reading){
        ok=attr&&attr->om&&xSemaphoreTake(b.ble_lock,pdMS_TO_TICKS(20))==pdTRUE;
        if(ok){size_t n=OS_MBUF_PKTLEN(attr->om);b.gatt_value={};if(n>sizeof(b.gatt_value.data)||os_mbuf_copydata(attr->om,0,int(n),b.gatt_value.data)!=0)ok=false;else b.gatt_value.count=uint16_t(n);xSemaphoreGive(b.ble_lock);}
    }
    b.gatt_error=!ok;b.gatt_busy=false;return 0;
}
void ble_sync(){b.ble_ready=!b.radio.failed()&&ble_hs_id_infer_auto(0,&ble_addr_type)==0;}
void ble_reset(int){b.ble_ready=false;b.ble_scanning=false;b.ble_conn=0xffff;b.ble_connecting=false;b.gatt_busy=false;b.gatt_error=true;}
void ble_worker(void*){nimble_port_run();nimble_port_freertos_deinit();}
void ble_init(){
    b.ble_lock=xSemaphoreCreateMutex();
    if(!radio_ready()||!b.ble_lock||nimble_port_init()!=ESP_OK)return;
    ble_hs_cfg.sync_cb=ble_sync;ble_hs_cfg.reset_cb=ble_reset;
    nimble_port_freertos_init(ble_worker);
}
#endif
#if CONFIG_POCKETOS_TAB5_USB_HOST
struct UsbNotice {uint8_t type;hid_host_device_handle_t hid;uint8_t address;msc_host_device_handle_t disk;};
QueueHandle_t usb_notices=nullptr;
msc_host_device_handle_t usb_disk=nullptr;
msc_host_vfs_handle_t usb_vfs=nullptr;
uint8_t previous_keys[6]={};
void hid_interface(hid_host_device_handle_t h,hid_host_interface_event_t event,void*){
    if(event==HID_HOST_INTERFACE_EVENT_DISCONNECTED){UsbNotice n{2,h,0,nullptr};xQueueSend(usb_notices,&n,0);return;}
    if(event!=HID_HOST_INTERFACE_EVENT_INPUT_REPORT)return;
    hid_host_dev_params_t params{};uint8_t raw[64];size_t len=0;
    if(hid_host_device_get_params(h,&params)!=ESP_OK||hid_host_device_get_raw_input_report_data(h,raw,sizeof(raw),&len)!=ESP_OK)return;
    hw::HidReport report{};report.kind=uint8_t(params.proto);report.count=uint8_t(len>sizeof(report.data)?sizeof(report.data):len);memcpy(report.data,raw,report.count);
    xQueueSend(b.hid_events,&report,0);++b.hid_count;
    if(params.proto==HID_PROTOCOL_MOUSE&&len>=3){
        b.mouse_dx.fetch_add(int8_t(raw[1]));b.mouse_dy.fetch_add(int8_t(raw[2]));b.mouse_down=(raw[0]&1)!=0;b.mouse_active=true;
    }
    if(params.proto==HID_PROTOCOL_KEYBOARD){
        char keys[6];size_t count=fresh_keys(raw,len,previous_keys,keys,sizeof(keys));
        for(size_t i=0;i<count;++i)xQueueSend(b.hid_keys,&keys[i],0);
    }
}
void hid_attach(hid_host_device_handle_t h,hid_host_driver_event_t event,void*){
    if(event==HID_HOST_DRIVER_EVENT_CONNECTED){UsbNotice n{1,h,0,nullptr};xQueueSend(usb_notices,&n,0);}
}
void msc_event(const msc_host_event_t* event,void*){
    if(event->event==msc_host_event_t::MSC_DEVICE_CONNECTED){UsbNotice n{3,nullptr,event->device.address,nullptr};xQueueSend(usb_notices,&n,0);}
    if(event->event==msc_host_event_t::MSC_DEVICE_DISCONNECTED){UsbNotice n{4,nullptr,0,event->device.handle};if(xQueueSend(usb_notices,&n,0)!=pdTRUE)b.usb_mib=0;}
}
void usb_worker(void*){
    UsbNotice n{};
    for(;;){
        if(xQueueReceive(usb_notices,&n,portMAX_DELAY)!=pdTRUE)continue;
        if(n.type==1){
            hid_host_device_config_t cfg{};cfg.callback=hid_interface;
            if(hid_host_device_open(n.hid,&cfg)==ESP_OK){
                hid_host_dev_params_t p{};
                if(hid_host_device_get_params(n.hid,&p)==ESP_OK&&p.sub_class==HID_SUBCLASS_BOOT_INTERFACE)
                    hid_class_request_set_protocol(n.hid,HID_REPORT_PROTOCOL_BOOT);
                if(hid_host_device_start(n.hid)!=ESP_OK)hid_host_device_close(n.hid);
            }
        }else if(n.type==2){hid_host_device_close(n.hid);memset(previous_keys,0,sizeof(previous_keys));b.mouse_active=false;b.mouse_down=false;}
        else if(n.type==3&&xSemaphoreTake(b.usb_lock,portMAX_DELAY)==pdTRUE){
            if(!usb_disk&&msc_host_install_device(n.address,&usb_disk)==ESP_OK){
                esp_vfs_fat_mount_config_t cfg{};cfg.format_if_mount_failed=false;cfg.max_files=4;cfg.allocation_unit_size=4096;
                if(msc_host_vfs_register(usb_disk,"/usb",&cfg,&usb_vfs)==ESP_OK){
                    msc_host_device_info_t info{};
                    if(msc_host_get_device_info(usb_disk,&info)==ESP_OK)b.usb_mib=capacity_mib(info.sector_count,info.sector_size);
                }else{msc_host_uninstall_device(usb_disk);usb_disk=nullptr;}
            }
            xSemaphoreGive(b.usb_lock);
        }else if(n.type==4&&xSemaphoreTake(b.usb_lock,portMAX_DELAY)==pdTRUE){
            if(n.disk==usb_disk){b.usb_mib=0;if(usb_vfs)msc_host_vfs_unregister(usb_vfs);if(usb_disk)msc_host_uninstall_device(usb_disk);usb_disk=nullptr;usb_vfs=nullptr;}
            xSemaphoreGive(b.usb_lock);
        }
    }
}
void usb_classes(){
    if(!b.ready.usb)return;
    b.usb_lock=xSemaphoreCreateMutex();usb_notices=xQueueCreate(16,sizeof(UsbNotice));
    b.hid_events=xQueueCreate(12,sizeof(hw::HidReport));b.hid_keys=xQueueCreate(32,sizeof(char));
    if(!b.usb_lock||!usb_notices||!b.hid_events||!b.hid_keys)return;
    if(xTaskCreate(usb_worker,"tab5_usb",6144,nullptr,4,nullptr)!=pdPASS)return;
    hid_host_driver_config_t h{};h.create_background_task=true;h.task_priority=5;h.stack_size=4096;h.core_id=tskNO_AFFINITY;h.callback=hid_attach;
    b.hid_ready=hid_host_install(&h)==ESP_OK;
    msc_host_driver_config_t m{};m.create_backround_task=true;m.task_priority=5;m.stack_size=4096;m.core_id=tskNO_AFFINITY;m.callback=msc_event;
    b.msc_ready=msc_host_install(&m)==ESP_OK;
}
#endif
bool expansion_pin_read(hw::ExpansionPin pin,hw::Switch& value){
    if(!expansion_gpio(pin.pin))return false;
    const auto gpio=static_cast<gpio_num_t>(pin.pin);
    if(gpio_set_direction(gpio,GPIO_MODE_INPUT)!=ESP_OK)return false;
    b.expansion_pins&=~(1ULL<<pin.pin);value.enabled=uint8_t(gpio_get_level(gpio));return true;
}
bool expansion_pin_write(hw::ExpansionPin pin){
    if(!expansion_gpio(pin.pin))return false;
    const auto gpio=static_cast<gpio_num_t>(pin.pin);
    if(gpio_set_level(gpio,pin.level)!=ESP_OK||gpio_set_direction(gpio,GPIO_MODE_OUTPUT)!=ESP_OK)return false;
    b.expansion_pins|=1ULL<<pin.pin;return true;
}
bool expansion_spi_transfer(const hw::SpiTransfer& request,hw::Bytes& response){
    if(!expansion_spi(b.shared)||(b.expansion_pins&(1ULL<<16)))return false;
    spi_bus_config_t bus{};bus.mosi_io_num=18;bus.miso_io_num=19;bus.sclk_io_num=5;
    bus.quadwp_io_num=-1;bus.quadhd_io_num=-1;
    bus.data4_io_num=-1;bus.data5_io_num=-1;bus.data6_io_num=-1;bus.data7_io_num=-1;
    bus.max_transfer_sz=64;
    if(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_DISABLED)!=ESP_OK)return false;
    spi_device_interface_config_t cfg{};cfg.clock_speed_hz=1000000;cfg.mode=0;cfg.spics_io_num=16;cfg.queue_size=1;
    spi_device_handle_t dev=nullptr;bool ok=false;
    if(spi_bus_add_device(SPI2_HOST,&cfg,&dev)==ESP_OK){
        spi_transaction_t t{};t.length=size_t(request.count)*8;t.rxlength=t.length;t.tx_buffer=request.bytes;t.rx_buffer=response.data;
        ok=spi_device_polling_transmit(dev,&t)==ESP_OK;
        ok=spi_bus_remove_device(dev)==ESP_OK&&ok;
    }
    ok=spi_bus_free(SPI2_HOST)==ESP_OK&&ok;if(ok)response.count=request.count;return ok;
}
bool expansion_uart_open(){
    if(b.expansion_uart)return true;
    uart_config_t cfg{};cfg.baud_rate=115200;cfg.data_bits=UART_DATA_8_BITS;cfg.parity=UART_PARITY_DISABLE;
    cfg.stop_bits=UART_STOP_BITS_1;cfg.flow_ctrl=UART_HW_FLOWCTRL_DISABLE;cfg.source_clk=UART_SCLK_DEFAULT;
    if(uart_driver_install(UART_NUM_2,1024,0,0,nullptr,0)!=ESP_OK)return false;
    if(uart_param_config(UART_NUM_2,&cfg)!=ESP_OK||uart_set_pin(UART_NUM_2,37,38,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE)!=ESP_OK){
        uart_driver_delete(UART_NUM_2);return false;
    }
    b.expansion_uart=true;return true;
}
void expansion_release(){
    for(unsigned i=0;i<64;++i)if(b.expansion_pins&(1ULL<<i))gpio_set_direction(static_cast<gpio_num_t>(i),GPIO_MODE_INPUT);
    b.expansion_pins=0;
    if(b.expansion_uart){uart_driver_delete(UART_NUM_2);gpio_reset_pin(GPIO_NUM_37);gpio_reset_pin(GPIO_NUM_38);b.expansion_uart=false;}
}
void extended_init(){
    b.exp1=bsp_io_expander_init();b.exp2=bsp_io_expander1_init();
    if(b.exp1)esp_io_expander_set_dir(b.exp1,1u<<7,IO_EXPANDER_INPUT);
    if(b.exp2)esp_io_expander_set_dir(b.exp2,1u<<6,IO_EXPANDER_INPUT);
    // Grove is a dedicated I2C bus, not the internal sensor bus.
    i2c_master_bus_config_t g{};g.i2c_port=BSP_I2C_NUM==0?I2C_NUM_1:I2C_NUM_0;g.sda_io_num=GPIO_NUM_53;g.scl_io_num=GPIO_NUM_54;g.clk_source=I2C_CLK_SRC_DEFAULT;g.glitch_ignore_cnt=7;
    // External Grove devices supply their own pullups; never enable 5V here.
    if(i2c_new_master_bus(&g,&b.grove)!=ESP_OK)b.grove=nullptr;
#if CONFIG_POCKETOS_TAB5_CAMERA
    b.camera_lock=xSemaphoreCreateMutex();
    b.preview=static_cast<hw::CameraFrame*>(heap_caps_calloc(1,sizeof(hw::CameraFrame),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#endif
#if CONFIG_POCKETOS_TAB5_USB_HOST
    usb_classes();
#endif
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
    ble_init();
#endif
}
void extended_update(PocketOSPlatformState* s){
    static uint32_t last=0;
    if(ms(nullptr)-last>=250){
        last=ms(nullptr);b.headphones=exp_read(b.exp1,7);b.charge_pin=exp_read(b.exp2,6);
        b.charge_enabled=exp_read(b.exp2,7);b.expansion_enabled=exp_read(b.exp1,2);b.antenna_external=exp_read(b.exp1,0);
    }
    s->storage_ready=b.ready.sd;s->storage_mb=b.sd_mib;
    if(b.mouse_active){
        int x=b.mouse_x+b.mouse_dx.exchange(0),y=b.mouse_y+b.mouse_dy.exchange(0);
        const int w=width(b.rotation),h=height(b.rotation);b.mouse_x=x<0?0:x>=w?w-1:x;b.mouse_y=y<0?0:y>=h?h-1:y;
        // Physical touch takes priority; a boot mouse's left button is a touch.
        if(!s->touching&&b.mouse_down){s->touch_ready=true;s->touching=true;s->touch_x=b.mouse_x;s->touch_y=b.mouse_y;}
    }
    if(b.hid_keys){
        char ch;
        for(int i=0;i<8&&xQueueReceive(b.hid_keys,&ch,0)==pdTRUE;++i){
            if(ch=='\n')++s->console_submit_count;else if(ch=='\b')++s->console_backspace_count;
            else if(s->console_text_length<sizeof(s->console_text)-1){s->console_text[s->console_text_length++]=ch;s->console_text[s->console_text_length]=0;}
        }
    }
}
struct HttpBuffer{char* output;size_t capacity,used;bool overflow;};
esp_err_t http_event(esp_http_client_event_t* ev){
    auto* buf=static_cast<HttpBuffer*>(ev->user_data);
    if(ev->event_id==HTTP_EVENT_ON_DATA&&buf&&ev->data_len>0){
        size_t n=size_t(ev->data_len);
        if(n>buf->capacity-buf->used-1){buf->overflow=true;return ESP_FAIL;}
        memcpy(buf->output+buf->used,ev->data,n);buf->used+=n;buf->output[buf->used]=0;
    }return ESP_OK;
}
int network_http(void*,const char* method,const char* url,const char* body,char* out,size_t cap){
    if(out&&cap)out[0]=0;
    if(!radio_ready()||!b.wifi_online||!method||!url||!out||!cap||strnlen(url,1025)>1024||(body&&strnlen(body,16385)>16384))return -1;
    if(strncmp(url,"https://",8)&&strncmp(url,"http://",7))return -1;
    esp_http_client_method_t m;
    if(!strcmp(method,"GET"))m=HTTP_METHOD_GET;else if(!strcmp(method,"POST"))m=HTTP_METHOD_POST;else if(!strcmp(method,"PUT"))m=HTTP_METHOD_PUT;else if(!strcmp(method,"DELETE"))m=HTTP_METHOD_DELETE;else return -1;
    HttpBuffer buf{out,cap,0,false};esp_http_client_config_t cfg{};cfg.url=url;cfg.method=m;cfg.event_handler=http_event;cfg.user_data=&buf;cfg.timeout_ms=2000;cfg.disable_auto_redirect=true;
#if CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
#else
    if(!strncmp(url,"https://",8))return -1;
#endif
    esp_http_client_handle_t c=esp_http_client_init(&cfg);if(!c)return -1;
    if(body){esp_http_client_set_header(c,"Content-Type","application/json");if(esp_http_client_set_post_field(c,body,int(strlen(body)))!=ESP_OK){esp_http_client_cleanup(c);return -1;}}
    const bool ok=esp_http_client_perform(c)==ESP_OK&&!buf.overflow;int status=ok?esp_http_client_get_status_code(c):-1;esp_http_client_cleanup(c);if(!ok)out[0]=0;return status;
}
hw::Snapshot snapshot(){
    hw::Snapshot s{};
    auto feature=[&](uint32_t flag,bool available,bool ready,bool busy=false){if(available)s.available|=flag;if(available&&ready)s.ready|=flag;if(available&&busy)s.busy|=flag;};
    feature(hw::Rtc,bool(b.rtc),b.rtc_valid);feature(hw::RtcAlarm,bool(b.rtc),b.rtc_valid);feature(hw::PcmOut,bool(b.pcm_out),b.speaker_healthy);feature(hw::PcmIn,bool(b.pcm_in),b.mic_healthy,b.capture_pcm);
#if CONFIG_POCKETOS_TAB5_CAMERA
    feature(hw::Camera,b.preview&&b.camera_lock,b.camera_has_frame&&!b.camera_failed,b.camera_requested);
#endif
    feature(hw::Wifi,true,radio_ready(),b.scan_running||b.wifi_joining);
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
    feature(hw::Ble,true,!b.radio.failed()&&b.ble_ready,b.ble_scanning||b.ble_connecting||b.gatt_busy);s.ble_connected=!b.radio.failed()&&b.ble_ready?int8_t(b.ble_conn!=0xffff):-1;
#endif
    feature(hw::Rs485,b.shared==SharedPort::Rs485,b.ready.rs485);
    feature(hw::UsbHid,b.shared==SharedPort::UsbHost,b.hid_ready);feature(hw::UsbDisk,b.shared==SharedPort::UsbHost,b.usb_mib!=0);
    feature(hw::ExpansionGpio,true,true);
    feature(hw::ExpansionSpi,expansion_spi(b.shared),expansion_spi(b.shared)&&!(b.expansion_pins&(1ULL<<16)));
    feature(hw::ExpansionUart,true,b.expansion_uart);
#if CONFIG_POCKETOS_TAB5_CAMERA
    feature(hw::CameraStill,b.preview&&b.camera_lock,b.camera_has_frame&&b.ready.sd,b.photo_requested);
#endif
    feature(hw::Grove,true,b.grove!=nullptr);feature(hw::Expansion,b.exp1!=nullptr,b.expansion_enabled>=0);
    feature(hw::Power,bool(b.ina),b.battery_mv>=0);feature(hw::Headphone,bool(b.exp1),b.headphones>=0);
    feature(hw::Ppa,b.accelerator.rotate!=nullptr,b.ppa_bench.verified&&!b.accelerator.disabled);
    feature(hw::Sd,true,b.ready.sd);
    s.sd_mib=b.sd_mib;s.usb_mib=b.usb_mib;s.rs_rx=b.rs_bytes;s.rs_tx=b.rs_tx;s.hid_reports=b.hid_count;
    s.battery_mv=b.battery_mv;s.shunt_uv=b.shunt_uv;s.mic_peak=b.mic_healthy?b.mic_level.load():-1;
    s.headphones=b.headphones;s.charge_pin=b.charge_pin;s.charge_enabled=b.charge_enabled;s.expansion_enabled=b.expansion_enabled;s.antenna_external=b.antenna_external;
    s.wifi_online=radio_ready()?int8_t(b.wifi_online.load()):-1;s.shared_mode=int8_t(b.shared);
    if(radio_ready()&&b.station&&b.wifi_online){esp_netif_ip_info_t ip{};if(esp_netif_get_ip_info(b.station,&ip)==ESP_OK)snprintf(s.ip,sizeof(s.ip),IPSTR,IP2STR(&ip.ip));}
    return s;
}
hw::Result peripheral_call(void*,const hw::Request& r){
    using hw::Op;using hw::Status;auto result=[](Status s){return hw::Result{s,0};};
    if(!hw::validate(r))return result(Status::Invalid);
    switch(r.op){
    case Op::Snapshot:return hw::output(r,snapshot());
    case Op::ClockRead:{hw::Clock c{};return read_calendar(c)?hw::output(r,c):result(Status::NotReady);}
    case Op::ClockSet:return result(write_calendar(hw::unpack<hw::Clock>(r.input))?Status::Ok:Status::IoError);
    case Op::RtcAlarmRead:{hw::DailyAlarm a{};return read_alarm(a)?hw::output(r,a):result(Status::NotReady);}
    case Op::RtcAlarmSet:return result(write_alarm(hw::unpack<hw::DailyAlarm>(r.input))?Status::Ok:Status::IoError);
    case Op::RtcAlarmClear:return result(clear_alarm()?Status::Ok:Status::IoError);
    case Op::PcmStart:if(!b.mic_healthy||!b.pcm_in)return result(Status::NotReady);b.capture_pcm=false;xQueueReset(b.pcm_in);b.capture_pcm=true;return result(Status::Ok);
    case Op::PcmStop:b.capture_pcm=false;if(b.pcm_in)xQueueReset(b.pcm_in);if(b.pcm_out)xQueueReset(b.pcm_out);return result(Status::Ok);
    case Op::PcmRead:{hw::PcmBlock p{};if(!b.pcm_in||!b.mic_healthy)return result(Status::NotReady);if(xQueueReceive(b.pcm_in,&p,0)==pdTRUE)return hw::output(r,p);return result(b.capture_pcm?Status::Busy:Status::IoError);}
    case Op::PcmWrite:{if(!b.pcm_out||!b.speaker_healthy)return result(Status::NotReady);auto p=hw::unpack<hw::PcmBlock>(r.input);return result(xQueueSend(b.pcm_out,&p,0)==pdTRUE?Status::Ok:Status::Busy);}
    case Op::CameraStart:
#if CONFIG_POCKETOS_TAB5_CAMERA
        if(!b.preview||!b.camera_lock)return result(Status::NotReady);
        if(b.camera_running.exchange(true))return result(Status::Busy);
        if(xSemaphoreTake(b.camera_lock,0)!=pdTRUE){b.camera_running=false;return result(Status::Busy);}
        b.preview->sequence=0;memset(b.preview->pixels,0,sizeof(b.preview->pixels));b.photo={};b.photo_requested=false;xSemaphoreGive(b.camera_lock);
        b.camera_failed=false;b.camera_has_frame=false;b.camera_requested=true;
        if(xTaskCreate(camera_worker,"tab5_csi",6144,nullptr,3,nullptr)!=pdPASS){b.camera_requested=false;b.camera_running=false;return result(Status::IoError);}
        return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::CameraStop:b.camera_requested=false;return result(Status::Ok);
    case Op::CameraRead:{
        if(b.camera_failed)return result(Status::IoError);
        if(!b.camera_requested||!b.preview||!b.camera_lock)return result(Status::NotReady);
        if(xSemaphoreTake(b.camera_lock,0)!=pdTRUE)return result(Status::Busy);
        auto res=b.preview->sequence?hw::output(r,*b.preview):result(Status::Busy);xSemaphoreGive(b.camera_lock);return res;}
    case Op::WifiScan:if(!radio_ready())return result(Status::NotReady);if(b.scan_running||b.wifi_joining)return result(Status::Busy);scan(nullptr);return result(b.scan_running?Status::Ok:Status::IoError);
    case Op::WifiList:if(!radio_ready())return result(Status::NotReady);if(b.scan_running)return result(Status::Busy);return hw::output(r,b.wifi_list);
    case Op::WifiJoin:{
        if(!radio_ready())return result(Status::NotReady);if(b.scan_running||b.wifi_joining||b.wifi_online)return result(Status::Busy);
        auto p=hw::unpack<hw::WifiCredentials>(r.input);wifi_config_t cfg{};memcpy(cfg.sta.ssid,p.ssid,strlen(p.ssid));memcpy(cfg.sta.password,p.password,strlen(p.password));
        bool ok=esp_wifi_set_config(WIFI_IF_STA,&cfg)==ESP_OK;b.wifi_join_started=ms(nullptr);b.wifi_joining=ok;
        ok=ok&&esp_wifi_connect()==ESP_OK;if(!ok)b.wifi_joining=false;
        // Password is held in RAM only; never log.
        volatile unsigned char* wipe=reinterpret_cast<volatile unsigned char*>(&cfg);for(size_t i=0;i<sizeof(cfg);++i)wipe[i]=0;
        return result(ok?Status::Ok:Status::IoError);}
    case Op::WifiLeave:if(!radio_ready())return result(Status::NotReady);return result(esp_wifi_disconnect()==ESP_OK?Status::Ok:Status::IoError);
    case Op::BleScan:
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
        if(b.radio.failed()||!b.ble_ready)return result(Status::NotReady);if(b.ble_scanning.exchange(true))return result(Status::Busy);
        if(xSemaphoreTake(b.ble_lock,0)!=pdTRUE){b.ble_scanning=false;return result(Status::Busy);}b.ble_list={};xSemaphoreGive(b.ble_lock);
        {struct ble_gap_disc_params p{};p.passive=1;p.filter_duplicates=1;if(ble_gap_disc(ble_addr_type,5000,&p,ble_gap_event,nullptr)!=0){b.ble_scanning=false;return result(Status::IoError);}}
        return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::BleList:if(b.radio.failed()||!b.ble_ready||!b.ble_lock)return result(Status::NotReady);if(xSemaphoreTake(b.ble_lock,0)!=pdTRUE)return result(Status::Busy);{auto v=hw::output(r,b.ble_list);xSemaphoreGive(b.ble_lock);return v;}
    case Op::BleStop:
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
        if(b.radio.failed())return result(Status::NotReady);if(b.ble_scanning)ble_gap_disc_cancel();b.ble_scanning=false;return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::BleConnect:
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
        if(b.radio.failed()||!b.ble_ready)return result(Status::NotReady);
        if(b.ble_scanning||b.ble_conn!=0xffff||b.ble_connecting.exchange(true))return result(Status::Busy);
        {auto p=hw::unpack<hw::BlePeer>(r.input);ble_addr_t peer{};peer.type=p.address_type;memcpy(peer.val,p.address,6);
        if(ble_gap_connect(ble_addr_type,&peer,10000,nullptr,ble_gap_event,nullptr)!=0){b.ble_connecting=false;return result(Status::IoError);}}
        return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::BleDisconnect:
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
        if(b.radio.failed())return result(Status::NotReady);if(b.ble_connecting){ble_gap_conn_cancel();b.ble_connecting=false;}
        if(b.ble_conn!=0xffff)return result(ble_gap_terminate(b.ble_conn,BLE_ERR_REM_USER_CONN_TERM)==0?Status::Ok:Status::IoError);
        return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::BleDiscover:
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
        if(b.radio.failed()||b.ble_conn==0xffff)return result(Status::NotReady);if(b.gatt_busy.exchange(true))return result(Status::Busy);
        if(xSemaphoreTake(b.ble_lock,0)!=pdTRUE){b.gatt_busy=false;return result(Status::Busy);}b.gatt_list={};xSemaphoreGive(b.ble_lock);b.gatt_error=false;
        if(ble_gattc_disc_all_chrs(b.ble_conn,1,0xffff,gatt_characteristic,nullptr)!=0){b.gatt_busy=false;return result(Status::IoError);}return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::BleGattList:if(b.ble_conn==0xffff||!b.ble_lock)return result(Status::NotReady);if(b.gatt_busy)return result(Status::Busy);if(b.gatt_error)return result(Status::IoError);if(xSemaphoreTake(b.ble_lock,0)!=pdTRUE)return result(Status::Busy);{auto v=hw::output(r,b.gatt_list);xSemaphoreGive(b.ble_lock);return v;}
    case Op::BleGattRead:case Op::BleGattWrite:
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
        if(b.radio.failed()||b.ble_conn==0xffff)return result(Status::NotReady);if(b.gatt_busy.exchange(true))return result(Status::Busy);b.gatt_error=false;b.gatt_reading=r.op==Op::BleGattRead;
        {int rc;
        if(b.gatt_reading){auto w=hw::unpack<hw::GattHandle>(r.input);rc=ble_gattc_read(b.ble_conn,w.handle,gatt_complete,nullptr);}
        else{auto w=hw::unpack<hw::GattWrite>(r.input);rc=ble_gattc_write_flat(b.ble_conn,w.handle,w.bytes,w.count,gatt_complete,nullptr);}
        if(rc){b.gatt_busy=false;b.gatt_error=true;return result(Status::IoError);}}
        return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::BleGattValue:if(b.ble_conn==0xffff||!b.ble_lock)return result(Status::NotReady);if(b.gatt_busy)return result(Status::Busy);if(b.gatt_error||!b.gatt_reading)return result(Status::IoError);if(xSemaphoreTake(b.ble_lock,0)!=pdTRUE)return result(Status::Busy);{auto v=hw::output(r,b.gatt_value);xSemaphoreGive(b.ble_lock);return v;}
    case Op::RsRead:{if(!b.ready.rs485)return result(Status::NotReady);hw::Bytes v{};int n=uart_read_bytes(UART_NUM_1,v.data,sizeof(v.data),0);if(n<0)return result(Status::IoError);v.count=uint16_t(n);b.rs_bytes+=n;return hw::output(r,v);}
    case Op::RsWrite:{if(!b.ready.rs485)return result(Status::NotReady);auto v=hw::unpack<hw::Bytes>(r.input);int n=uart_write_bytes(UART_NUM_1,v.data,v.count);if(n>0)b.rs_tx+=n;return result(n==v.count&&uart_wait_tx_done(UART_NUM_1,pdMS_TO_TICKS(50))==ESP_OK?Status::Ok:Status::IoError);}
    case Op::UsbRead:{if(!b.hid_ready||!b.hid_events)return result(Status::NotReady);hw::HidReport r0{};if(xQueueReceive(b.hid_events,&r0,0)!=pdTRUE)return result(Status::Busy);return hw::output(r,r0);}
    case Op::GroveTransfer:{
        if(!b.grove)return result(Status::NotReady);auto g=hw::unpack<hw::GroveTransfer>(r.input);hw::Bytes response{};
        if(!g.write_size&&!g.read_size)return i2c_master_probe(b.grove,g.address,30)==ESP_OK?hw::output(r,response):result(Status::NotReady);
        i2c_device_config_t cfg{};cfg.dev_addr_length=I2C_ADDR_BIT_LEN_7;cfg.device_address=g.address;cfg.scl_speed_hz=100000;
        i2c_master_dev_handle_t dev=nullptr;if(i2c_master_bus_add_device(b.grove,&cfg,&dev)!=ESP_OK)return result(Status::IoError);
        auto err=g.write_size&&g.read_size?i2c_master_transmit_receive(dev,g.data,g.write_size,response.data,g.read_size,30):g.write_size?i2c_master_transmit(dev,g.data,g.write_size,30):i2c_master_receive(dev,response.data,g.read_size,30);
        i2c_master_bus_rm_device(dev);response.count=g.read_size;return err==ESP_OK?hw::output(r,response):result(Status::IoError);}
    case Op::ExpansionPower:return result(exp_write(b.exp1,2,hw::unpack<hw::Switch>(r.input).enabled)?Status::Ok:Status::IoError);
    case Op::ChargeEnable:return result(exp_write(b.exp2,7,hw::unpack<hw::Switch>(r.input).enabled)?Status::Ok:Status::IoError);
    case Op::AntennaSelect:if(b.wifi_online||b.wifi_joining||b.scan_running||b.ble_scanning||b.ble_connecting||b.ble_conn!=0xffff)return result(Status::Busy);return result(exp_write(b.exp1,0,hw::unpack<hw::Switch>(r.input).enabled)?Status::Ok:Status::IoError);
    case Op::SdRemount:{
        UsbGuard guard("/");if(!guard.locked)return result(Status::Busy);
        if(b.ready.sd&&bsp_sdcard_unmount()!=ESP_OK)return result(Status::IoError);b.ready.sd=false;b.sd_mib=0;
        if(bsp_sdcard_mount()==ESP_OK){auto* card=bsp_sdcard_get_handle();if(card){b.ready.sd=true;b.sd_mib=capacity_mib(card->csd.capacity,card->csd.sector_size);}}return result(b.ready.sd?Status::Ok:Status::NotReady);}
    case Op::PpaBenchmark:if(!b.ppa_bench.verified||b.accelerator.disabled)return result(Status::NotReady);return hw::output(r,b.ppa_bench);
    case Op::ExpansionPinRead:{auto p=hw::unpack<hw::ExpansionPin>(r.input);if(!expansion_gpio(p.pin))return result(Status::Denied);hw::Switch level{};return expansion_pin_read(p,level)?hw::output(r,level):result(Status::IoError);}
    case Op::ExpansionPinWrite:{auto p=hw::unpack<hw::ExpansionPin>(r.input);if(!expansion_gpio(p.pin))return result(Status::Denied);return result(expansion_pin_write(p)?Status::Ok:Status::IoError);}
    case Op::ExpansionSpiTransfer:{if(!expansion_spi(b.shared)||(b.expansion_pins&(1ULL<<16)))return result(Status::Busy);hw::Bytes v{};return expansion_spi_transfer(hw::unpack<hw::SpiTransfer>(r.input),v)?hw::output(r,v):result(Status::IoError);}
    case Op::ExpansionUartRead:{if(!expansion_uart_open())return result(Status::NotReady);hw::Bytes v{};int n=uart_read_bytes(UART_NUM_2,v.data,sizeof(v.data),0);if(n<0)return result(Status::IoError);v.count=uint16_t(n);return hw::output(r,v);}
    case Op::ExpansionUartWrite:{if(!expansion_uart_open())return result(Status::NotReady);auto v=hw::unpack<hw::Bytes>(r.input);
        int n=uart_write_bytes(UART_NUM_2,v.data,v.count);return result(n==v.count&&uart_wait_tx_done(UART_NUM_2,pdMS_TO_TICKS(50))==ESP_OK?Status::Ok:Status::IoError);}
    case Op::CameraCapture:
#if CONFIG_POCKETOS_TAB5_CAMERA
        if(!b.camera_requested||!b.camera_has_frame||!b.ready.sd)return result(Status::NotReady);
        if(xSemaphoreTake(b.camera_lock,0)!=pdTRUE)return result(Status::Busy);
        if(b.photo.state==1){xSemaphoreGive(b.camera_lock);return result(Status::Busy);}
        b.photo={};b.photo.state=1;b.photo_requested=true;xSemaphoreGive(b.camera_lock);return result(Status::Ok);
#else
        return result(Status::Unsupported);
#endif
    case Op::CameraPhotoInfo:
        if(!b.camera_lock)return result(Status::Unsupported);if(xSemaphoreTake(b.camera_lock,0)!=pdTRUE)return result(Status::Busy);
        {auto v=hw::output(r,b.photo);xSemaphoreGive(b.camera_lock);return v;}
    case Op::BleSecure:
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
        if(b.radio.failed()||b.ble_conn==0xffff)return result(Status::NotReady);
        return result(ble_gap_security_initiate(b.ble_conn)==0?Status::Ok:Status::IoError);
#else
        return result(Status::Unsupported);
#endif
    case Op::BleNotification:
        if(b.ble_conn==0xffff||!b.ble_lock)return result(Status::NotReady);
        if(xSemaphoreTake(b.ble_lock,0)!=pdTRUE)return result(Status::Busy);
        {auto v=b.notification_pending?hw::output(r,b.notification):result(Status::Busy);b.notification_pending=false;xSemaphoreGive(b.ble_lock);return v;}

    }
    return result(Status::Unsupported);
}
void peripheral_release(void*){
    b.capture_pcm=false;if(b.pcm_in)xQueueReset(b.pcm_in);if(b.pcm_out)xQueueReset(b.pcm_out);
    b.camera_requested=false;
    expansion_release();
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
    if(b.radio.failed())return;
    if(b.ble_scanning)ble_gap_disc_cancel();b.ble_scanning=false;
    if(b.ble_connecting)ble_gap_conn_cancel();if(b.ble_conn!=0xffff)ble_gap_terminate(b.ble_conn,BLE_ERR_REM_USER_CONN_TERM);
#endif
}
