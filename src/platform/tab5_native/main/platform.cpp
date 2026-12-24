//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - main - platform
//

// PocketOS native Tab5 adapter. ESP-IDF and board drivers are confined here.
// Includes
#include "pocketos/pocket_os.h"
#include "tab5_logic.h"
#include "tab5_present_profile.h"
#include "pocketos/refresh_pacing.h"
#include "rotated_scanout.h"
#include "diagnostic_queue.h"
#include "tab5_extended_logic.h"
#include "sdkconfig.h"
#include "bsp/m5stack_tab5.h"
#if CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL
#error "PocketOS Tab5 must never format an SD card on mount failure"
#endif
#if CONFIG_BSP_LCD_USE_DMA2D
#error "Synchronous native Tab5 staging requires BSP LCD DMA2D disabled"
#endif
#if CONFIG_ESP_HOSTED_AUTO_CALL_INIT_BEFORE_APP_MAIN || CONFIG_ESP_HOSTED_HOST_TRANSPORT_RESTART_ON_FAILURE
#error "Optional hosted radio must not start before board initialization or reset the P4"
#endif
#if CONFIG_POCKETOS_TAB5_WIFI
#include "esp_hosted.h"
#include "eh_host_event.h"
#endif
#include "bsp/display.h"
#include "bsp/touch.h"
#include "bmi270.h"
#include "esp_codec_dev.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_io_i2c.h"
#include "driver/i2c_master.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_io_expander.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "freertos/semphr.h"
#include "esp_vfs_fat.h"
#if CONFIG_POCKETOS_TAB5_USB_HOST
#include "usb/hid_host.h"
#include "usb/msc_host.h"
#include "usb/msc_host_vfs.h"
#endif
#if CONFIG_POCKETOS_TAB5_BLE && CONFIG_BT_NIMBLE_ENABLED
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "os/os_mbuf.h"
#endif
#if CONFIG_POCKETOS_TAB5_PPA
#include "driver/ppa.h"
#include "esp_cache.h"
#endif
#include "driver/usb_serial_jtag.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <atomic>
#include <stdarg.h>
#include <new>
#include <initializer_list>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#if CONFIG_POCKETOS_TAB5_CAMERA
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <cerrno>
#include "esp_video_ioctl.h"
#include "esp_video_device.h"
#endif

namespace {
constexpr char TAG[] = "PocketOS.Tab5";
constexpr char SDROOT[] = BSP_SD_MOUNT_POINT "/pocketos";
using namespace tab5;
namespace hw = pocketos_peripheral;

struct AudioCommand {
    int hz, ms;
};

// One-second aggregate instead of logging on each poll.
struct PollProfile {
    uint32_t since = 0, loops = 0, reads = 0, irqs = 0, touch_max = 0, sensor_max = 0, extended_max = 0;
    uint64_t touch_us = 0, sensor_us = 0, radio_serial_us = 0, extended_us = 0;
};

struct Board {
    Readiness ready;
    bsp_lcd_handles_t lcd{};
    esp_lcd_touch_handle_t touchscreen = nullptr;
    TouchPollPolicy touch_poll{};
    std::atomic<uint32_t> touch_irq_pending{ 0 };
    bool touch_irq_registered = false;
    // Keep the BSP IO alive for immediate recovery. The optional second IO
    // uses the same controller/address and a per-device I2C clock.
    esp_lcd_panel_io_handle_t touch_base_io = nullptr, touch_fast_io = nullptr;
    bool touch_fast_active = false;
    PollProfile poll_profile{};
    bmi270_handle_t* imu = nullptr;
    i2c_master_dev_handle_t rtc = nullptr, ina = nullptr;
    esp_codec_dev_handle_t speaker = nullptr, mic = nullptr;
    QueueHandle_t tones = nullptr, pcm_in = nullptr, pcm_out = nullptr, hid_events = nullptr,
                  hid_keys = nullptr;
    SemaphoreHandle_t camera_lock = nullptr, usb_lock = nullptr, sd_lock = nullptr;
    std::atomic<bool> photo_requested{ false };
    hw::CameraPhoto photo{};
    uint64_t expansion_pins = 0;
    bool expansion_uart = false;
    std::atomic<bool> capture_pcm{ false }, camera_requested{ false }, camera_running{ false },
        camera_failed{ false }, camera_has_frame{ false }, wifi_online{ false }, wifi_joining{ false };
    std::atomic<uint32_t> hid_count{ 0 }, usb_mib{ 0 };
    hw::CameraFrame* preview = nullptr;
    hw::WifiList wifi_list{};
    hw::BleList ble_list{};
    hw::GattList gatt_list{};
    hw::Bytes gatt_value{};
    hw::Notification notification{};
    bool notification_pending = false;
    std::atomic<uint16_t> ble_conn{ 0xffff };
    std::atomic<bool> ble_connecting{ false }, gatt_busy{ false }, gatt_error{ false }, gatt_reading{ false };
    esp_netif_t* station = nullptr;
    esp_io_expander_handle_t exp1 = nullptr, exp2 = nullptr;
    i2c_master_bus_handle_t grove = nullptr;
    uint32_t sd_mib = 0, rs_tx = 0;
    int battery_mv = -1, shunt_uv = 0;
    bool rtc_valid = false;
    std::atomic<int> mouse_dx{ 0 }, mouse_dy{ 0 };
    std::atomic<bool> mouse_active{ false }, mouse_down{ false }, keyboard_attached{ false };
    int mouse_x = 360, mouse_y = 640;
    int8_t headphones = -1, charge_pin = -1, charge_enabled = -1, expansion_enabled = -1,
           antenna_external = -1;
    hw::PpaBenchmark ppa_bench{};
    std::atomic<bool> ble_ready{ false }, ble_scanning{ false }, hid_ready{ false }, msc_ready{ false };
    SemaphoreHandle_t ble_lock = nullptr;

    std::atomic<int> volume{ 50 }, mic_level{ 0 }, wifi_result{ 0 };
    std::atomic<bool> scan_running{ false }, speaker_healthy{ false }, mic_healthy{ false };
    RadioGate radio;
    uint16_t *frame = nullptr, *stage = nullptr, *scratch = nullptr;
    ScanoutPages scanout;
    RotatedScanout rotated_scanout;
    RotationCosts rotation_costs[4]{};
    uint32_t skipped_present = 0;
    PresentTelemetry present_telemetry;
    SemaphoreHandle_t refresh_done = nullptr;
    pocketos::RefreshPacing refresh_pacing{};
    uint32_t last_refresh_log = 0, frame_start_us = 0;
    const PocketOSDamageTiles* damage_tiles = nullptr;
    uint64_t rotated_pixels = 0, compared_pixels = 0, shadow_pixels = 0;
    uint64_t cpu_rotate_us = 0, ppa_rotate_us = 0;
    uint32_t cpu_rotates = 0, ppa_rotates = 0, crop_rotates = 0;
    uint8_t crop_verified = 0;
    CropEncoding crop_encoding[4]{};
    size_t last_damage_pixels = 0, last_repair_pixels = 0;
    uint32_t flip_count = 0;
    uint64_t fence_us = 0;
    int rotation = 0;
    uint32_t last_sensor = 0, last_slow = 0, last_power = 0, last_heap = 0, wifi_join_started = 0;
    uint32_t yield_count = 0;
    DiagnosticQueue diagnostics{};
    uint32_t diag_format_max = 0, diag_write_max = 0;
    uint64_t diag_format_us = 0, diag_write_us = 0;
    bool serial = false, force_full = true, video_fault = false;
    SharedPort shared = SharedPort::Idle;
    FrameAccelerator accelerator{};
#if CONFIG_POCKETOS_TAB5_PPA
    ppa_client_handle_t ppa = nullptr;
#endif
    uint32_t full_count = 0, partial_count = 0;
    uint64_t full_us = 0, partial_us = 0;
    uint32_t ppa_count = 0, direct_count = 0, damage_direct_count = 0;
    uint64_t prepare_us = 0, submit_us = 0;
    uint32_t rs_bytes = 0;
};

Board b;
// The ISR only timestamps and publishes a coherent pair, then gives the
// existing DMA fence semaphore. The planner lives entirely on CPU0.
portMUX_TYPE refresh_mux = portMUX_INITIALIZER_UNLOCKED;
pocketos::RefreshStamp refresh_stamp{};

pocketos::RefreshStamp read_refresh() {
    portENTER_CRITICAL( &refresh_mux );

    const auto stamp = refresh_stamp;
    portEXIT_CRITICAL( &refresh_mux );
    return stamp;
}

uint32_t us( void* ) {
    return uint32_t( esp_timer_get_time() );
}

uint64_t us64( void* ) {
    return static_cast<uint64_t>( esp_timer_get_time() );
}

uint32_t ms( void* ) {
    return uint32_t( esp_timer_get_time() / 1000 );
}

void delay_ms( void*, uint32_t n );

// Runtime diagnostics format only on opt-in, then enqueue a bounded line.
void queue_diag( const char* fmt, ... ) {
    if ( !b.serial ) return;

    const uint32_t start = us( nullptr );
    char line[DiagnosticQueue::Bytes];
    va_list ap;

    va_start( ap, fmt );

    const int n = vsnprintf( line, sizeof( line ) - 1, fmt, ap );
    va_end( ap );

    if ( n < 0 || n >= int( sizeof( line ) - 1 ) )
        ++b.diagnostics.dropped;
    else {
        line[n] = '\n';
        b.diagnostics.push( line, size_t( n ) + 1 );
    }

    const uint32_t elapsed = us( nullptr ) - start;
    b.diag_format_us += elapsed;
    if ( elapsed > b.diag_format_max ) b.diag_format_max = elapsed;
}
// Avoid even evaluating diagnostic-only arguments, including heap scans.
#define diag( ... ) do {if(b.diagnostics.enabled)queue_diag(__VA_ARGS__);} while(0)
void diagnostic_enable( void*, bool enabled ) {
    b.diagnostics.set( enabled );
}

// Consume only existing SleepyCore idle; preserve the original RTOS
// wake tick even if a diagnostic write uses part of that budget. No writes
// on the 1-tick fallback yield, no additional task, no blocking flush.
void delay_ms( void*, uint32_t n ) {
    ++b.yield_count;

    const TickType_t ticks = pdMS_TO_TICKS( n ) ? pdMS_TO_TICKS( n ) : 1;

    if ( !b.serial || !b.diagnostics.count || ticks < 2 ) {
        vTaskDelay( ticks );
        return;
    }

    b.diagnostics.idle_window(
        ticks, 1000000u / configTICK_RATE_HZ, []() { return xTaskGetTickCount(); },
        []( const char* data, size_t count ) {
            const uint32_t start = us( nullptr );
            const int sent = usb_serial_jtag_write_bytes( data, count, 0 );
            const uint32_t used = us( nullptr ) - start;

            b.diag_write_us += used;
            if ( used > b.diag_write_max ) b.diag_write_max = used;
            return sent;
        },
        []( TickType_t anchor, TickType_t duration ) { xTaskDelayUntil( &anchor, duration ); } );
}

void log_status( const char* item, bool ok ) {
    ESP_LOGI( TAG, "%s: %s", item, ok ? "initialized" : "unavailable" );
}

bool add_i2c( i2c_master_dev_handle_t& dev, int address ) {
    i2c_device_config_t cfg{};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = address;
    cfg.scl_speed_hz = 400000;
    return i2c_master_bus_add_device( bsp_i2c_get_handle(), &cfg, &dev ) == ESP_OK;
}

bool reg_read( i2c_master_dev_handle_t dev, uint8_t reg, uint8_t* out, size_t n ) {
    return dev && i2c_master_transmit_receive( dev, &reg, 1, out, n, 30 ) == ESP_OK;
}

bool read_calendar( hw::Clock& out );

bool power_read( int& mv, int& uv ) {
    uint8_t bus[2], shunt[2];
    if ( !reg_read( b.ina, 2, bus, 2 ) || !reg_read( b.ina, 1, shunt, 2 ) ) return false;
    mv = bus_mv( uint16_t( bus[0] ) << 8 | bus[1] );
    uv = shunt_uv( uint16_t( shunt[0] ) << 8 | shunt[1] );
    return true;
}

void extended_init();
void extended_update( PocketOSPlatformState* );

void speaker_worker( void* ) {
    int last = -1;
    AudioCommand cmd{};
    Tone t{};
    int16_t samples[256 * 2];

    for ( ;; ) {
        int v = b.volume.load();

        if ( v != last ) {
            if ( esp_codec_dev_set_out_vol( b.speaker, v ) != ESP_CODEC_DEV_OK ) {
                b.speaker_healthy = false;
                vTaskDelete( nullptr );
                return;
            }
            last = v;
        }

        hw::PcmBlock pcm{};

        if ( b.pcm_out && xQueueReceive( b.pcm_out, &pcm, 0 ) == pdTRUE ) {
            if ( esp_codec_dev_write( b.speaker, pcm.samples, pcm.frames * 4 ) != ESP_CODEC_DEV_OK ) {
                b.speaker_healthy = false;
                vTaskDelete( nullptr );
                return;
            }
            continue;
        }

        if ( !t.remaining ) {
            if ( xQueueReceive( b.tones, &cmd, pdMS_TO_TICKS( 40 ) ) != pdTRUE ) continue;
            if ( !tone_begin( t, cmd.hz, cmd.ms ) ) continue;
        }

        size_t n = tone_pcm( t, samples, 256 );

        if ( esp_codec_dev_write( b.speaker, samples, int( n * 4 ) ) != ESP_CODEC_DEV_OK ) {
            b.speaker_healthy = false;
            vTaskDelete( nullptr );
            return;
        }

        vTaskDelay( 1 );
    }
}

void mic_worker( void* ) {
    int16_t samples[256 * 2];
    for ( ;; ) {
        if ( esp_codec_dev_read( b.mic, samples, sizeof( samples ) ) != ESP_CODEC_DEV_OK ) {
            b.mic_healthy = false;
            b.mic_level = 0;
            vTaskDelete( nullptr );
            return;
        }

        b.mic_level = int( peak( samples, 512 ) * 32768.f );

        if ( b.capture_pcm && b.pcm_in ) {
            hw::PcmBlock block{};
            block.frames = hw::PcmFrames;
            memcpy( block.samples, samples, sizeof( samples ) );

            if ( xQueueSend( b.pcm_in, &block, 0 ) != pdTRUE ) {
                b.capture_pcm = false; /* report overflow instead of silently losing samples */
            }
        }

        vTaskDelay( 1 );
    }
}

bool radio_ready() {
    return b.radio.ready( b.ready.wifi );
}
#if CONFIG_POCKETOS_TAB5_WIFI
void hosted_event( void*, esp_event_base_t, int32_t, void* ) {
    // Hosted worker callbacks never reset the P4 or perform another RPC.
    b.radio.fail();
    b.wifi_online = false;
    b.wifi_joining = false;
    b.scan_running = false;
    b.wifi_result = 0;
    b.ble_ready = false;
    b.ble_scanning = false;
    b.ble_connecting = false;
    b.ble_conn = 0xffff;
    b.gatt_busy = false;
    b.gatt_error = true;
    ESP_LOGW( TAG, "C6 transport unavailable; PocketOS remains offline" );
}
#endif
void wifi_event( void*, esp_event_base_t, int32_t id, void* ) {
    if ( b.radio.failed() ) return;

    if ( id == WIFI_EVENT_SCAN_DONE ) {
        b.wifi_result = 1;
    }

    if ( id == WIFI_EVENT_STA_DISCONNECTED ) {
        b.wifi_online = false;
        b.wifi_joining = false;
    }
}

void ip_event( void*, esp_event_base_t, int32_t, void* ) {
    if ( !b.radio.failed() ) b.wifi_online = true;
    b.wifi_joining = false;
}

bool wifi_init() {
#if CONFIG_POCKETOS_TAB5_WIFI
    // Do not erase NVS or connect to a network without the owner's action.
    if ( nvs_flash_init() != ESP_OK ) return false;
    if ( esp_netif_init() != ESP_OK ) return false;
    if ( esp_event_loop_create_default() != ESP_OK ) return false;
    if ( bsp_feature_enable( BSP_FEATURE_WIFI, true ) != ESP_OK ) return false;
    if ( esp_event_handler_register(
             EH_HOST_EVENT, EH_HOST_EVENT_TRANSPORT_FAILURE, hosted_event, nullptr ) != ESP_OK )
        return false;
    // The local SD slot and audio/display power are already configured.
    // ESP-Hosted v3 supports manual bring-up, so no task starts before app_main.
    if ( esp_hosted_init() != 0 || esp_hosted_connect_to_slave() != 0 || b.radio.failed() ) return false;
    b.station = esp_netif_create_default_wifi_sta();
    if ( !b.station ) return false;
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if ( esp_wifi_init( &cfg ) != ESP_OK ) return false;
    if ( esp_wifi_set_storage( WIFI_STORAGE_RAM ) != ESP_OK ) return false;
    if ( esp_event_handler_register( WIFI_EVENT, WIFI_EVENT_SCAN_DONE, wifi_event, nullptr ) != ESP_OK )
        return false;
    if ( esp_event_handler_register( IP_EVENT, IP_EVENT_STA_GOT_IP, ip_event, nullptr ) != ESP_OK )
        return false;
    return esp_wifi_set_mode( WIFI_MODE_STA ) == ESP_OK && esp_wifi_start() == ESP_OK && !b.radio.failed();
#else
    return false;
#endif
}

bool shared_init() {
#if CONFIG_POCKETOS_TAB5_USB_HOST
    if ( !claim( b.shared, SharedPort::UsbHost ) ) return false;
    b.ready.usb = bsp_usb_host_start( BSP_USB_HOST_POWER_MODE_USB_DEV, true ) == ESP_OK;
    return b.ready.usb;
#elif CONFIG_POCKETOS_TAB5_RS485
    if ( !claim( b.shared, SharedPort::Rs485 ) ) return false;
    uart_config_t cfg{};
    cfg.baud_rate = 115200;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    if ( uart_param_config( UART_NUM_1, &cfg ) != ESP_OK ||
        uart_set_pin( UART_NUM_1, 20, 21, 34, UART_PIN_NO_CHANGE ) != ESP_OK ||
        uart_driver_install( UART_NUM_1, 1024, 0, 0, nullptr, 0 ) != ESP_OK )
        return false;
    b.ready.rs485 = uart_set_mode( UART_NUM_1, UART_MODE_RS485_HALF_DUPLEX ) == ESP_OK;
    return b.ready.rs485;
#else
    return true;
#endif
}
#if CONFIG_POCKETOS_TAB5_PPA
esp_err_t ppa_crop_op( uint16_t* dst, const uint16_t* src, int r, Rect a, CropEncoding encoding ) {
    if ( !logical_valid( r, a ) ) return ESP_ERR_INVALID_ARG;

    const auto g = crop_geometry( r, a, encoding );
    ppa_srm_oper_config_t cfg{};

    cfg.in.buffer = src + size_t( g.source_rows ) * width( r );
    cfg.in.pic_w = width( r );
    cfg.in.pic_h = height( r ) - g.source_rows;
    cfg.in.block_w = g.in.w;
    cfg.in.block_h = g.in.h;
    cfg.in.block_offset_x = g.in.x;
    cfg.in.block_offset_y = g.in.y;
    cfg.in.srm_cm = PPA_SRM_COLOR_MODE_RGB565;
    cfg.out.buffer = dst + size_t( g.dest_rows ) * PW;
    cfg.out.buffer_size = size_t( PH - g.dest_rows ) * PW * 2;
    cfg.out.pic_w = PW;
    cfg.out.pic_h = PH - g.dest_rows;
    cfg.out.srm_cm = PPA_SRM_COLOR_MODE_RGB565;
    cfg.out.block_offset_x = g.out.x;
    cfg.out.block_offset_y = g.out.y;
    cfg.rotation_angle = g.ccw == 0 ? PPA_SRM_ROTATION_ANGLE_0
        : g.ccw == 90               ? PPA_SRM_ROTATION_ANGLE_90
        : g.ccw == 180              ? PPA_SRM_ROTATION_ANGLE_180
                                    : PPA_SRM_ROTATION_ANGLE_270;
    cfg.mirror_x = g.mirror;
    cfg.mirror_y = g.mirror;
    cfg.scale_x = 1.f;
    cfg.scale_y = 1.f;
    cfg.mode = PPA_TRANS_MODE_BLOCKING;
    return ppa_do_scale_rotate_mirror( b.ppa, &cfg );
}

bool ppa_crop( uint16_t* dst, const uint16_t* src, int r, Rect a ) {
    return ppa_crop_op( dst, src, r, a, b.crop_encoding[r / 90] ) == ESP_OK;
}

bool ppa_rotate( void*, uint16_t* dst, const uint16_t* src, int r ) {
    // Full-frame transforms were already qualified on real hardware. Keep
    // their original encoding independently of the ROI experiment.
    return ppa_crop_op( dst, src, r, { 0, 0, width( r ), height( r ) }, CropEncoding::Native ) == ESP_OK;
}

// CPU-written sentinels must reach PSRAM before DMA invalidates any cache
// lines. Invalidate again before comparing DMA output. Boot-only full sync;
// the runtime uses the existing fenced, previously presented clean pages.
bool crop_sync( uint16_t* p, unsigned flags ) {
    const esp_err_t err = esp_cache_msync( p, Pixels * 2, flags | ESP_CACHE_MSYNC_FLAG_TYPE_DATA );
    if ( err != ESP_OK ) ESP_LOGW( TAG, "ROTATE_ROI_CACHE flags=%u err=%d", flags, int( err ) );
    return err == ESP_OK;
}

bool verify_crop( uint16_t* dst, uint16_t* src, int r, CropEncoding encoding, bool active ) {
    constexpr uint16_t Guard = 0x9a53;
    const Rect areas[] = { { 64, 96, 128, 64 }, { width( r ) - 32, height( r ) - 16, 32, 16 },
        { 0, 0, 32, 32 }, { width( r ) - 16, 32, 16, 96 }, { 32, 384, width( r ) > 720 ? 1152 : 640, 224 } };

    if ( !crop_sync( src, ESP_CACHE_MSYNC_FLAG_DIR_C2M ) ) return false;

    for ( const auto a : areas ) {
        for ( size_t i = 0; i < Pixels; ++i )
            dst[i] = Guard;

        if ( !crop_sync( dst, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_INVALIDATE ) ) return false;

        const uint32_t t = us( nullptr );
        const esp_err_t err = ppa_crop_op( dst, src, r, a, encoding );
        const uint32_t elapsed = us( nullptr ) - t;

        if ( err != ESP_OK || !crop_sync( dst, ESP_CACHE_MSYNC_FLAG_DIR_M2C ) ) {
            ESP_LOGW( TAG, "ROTATE_ROI_FAIL r=%d mode=%u active=%u a=%d,%d,%d,%d err=%d", r,
                unsigned( encoding ), unsigned( active ), a.x, a.y, a.w, a.h, int( err ) );
            return false;
        }

        const Rect out = physical_rect( r, a );

        for ( int y = 0; y < PH; ++y )
            for ( int x = 0; x < PW; ++x ) {
                uint16_t expected = Guard;
                const bool inside = x >= out.x && x < out.x + out.w && y >= out.y && y < out.y + out.h;

                if ( inside ) {
                    int lx = 0, ly = 0;

                    if ( r == 90 ) {
                        lx = y;
                        ly = PW - 1 - x;
                    } else if ( r == 180 ) {
                        lx = PW - 1 - x;
                        ly = PH - 1 - y;
                    } else {
                        lx = PH - 1 - y;
                        ly = x;
                    }

                    expected = src[size_t( ly ) * width( r ) + lx];
                }

                const uint16_t actual = dst[size_t( y ) * PW + x];

                if ( actual != expected ) {
                    ESP_LOGW( TAG,
                        "ROTATE_ROI_FAIL r=%d mode=%u active=%u a=%d,%d,%d,%d xy=%d,%d inside=%u exp=%04x got=%04x",
                        r, unsigned( encoding ), unsigned( active ), a.x, a.y, a.w, a.h, x, y,
                        unsigned( inside ), unsigned( expected ), unsigned( actual ) );
                    return false;
                }
            }

        if ( active && a.y == 384 )
            ESP_LOGI( TAG, "ROTATE_ROI_ACTIVE r=%d pixels=%lu us=%lu ok=1", r,
                (unsigned long)( size_t( a.w ) * a.h ), (unsigned long)elapsed );

        vTaskDelay( 1 ); // boot-only check; allow the installing core to yield
    }

    return true;
}

bool qualify_crop( uint16_t* dst, uint16_t* src, int r, bool active ) {
    // Re-check the selected encoding first under real LCD DMA contention.
    const CropEncoding modes[] = { b.crop_encoding[r / 90], CropEncoding::Native, CropEncoding::Rebased,
        CropEncoding::Mirrored, CropEncoding::RebasedMirrored };
    unsigned tried = 0;

    for ( auto mode : modes ) {
        const unsigned bit = 1u << unsigned( mode );
        if ( tried & bit ) continue;
        tried |= bit;

        if ( verify_crop( dst, src, r, mode, active ) ) {
            b.crop_encoding[r / 90] = mode;
            return true;
        }
    }

    return false;
}

// Dedicated small buffers, never the active framebuffer. An opaque blend
// exercises a hardware blit; arbitrary-alpha compositing is not advertised.
void ppa_extra_bench() {
    constexpr unsigned Side = 64, Count = Side * Side;
    constexpr size_t Size = Count * sizeof( uint16_t );
    auto* a =
        static_cast<uint16_t*>( heap_caps_aligned_alloc( 128, Size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    auto* f =
        static_cast<uint16_t*>( heap_caps_aligned_alloc( 128, Size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    auto* o =
        static_cast<uint16_t*>( heap_caps_aligned_alloc( 128, Size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );

    if ( !a || !f || !o ) {
        heap_caps_free( a );
        heap_caps_free( f );
        heap_caps_free( o );
        return;
    }

    uint32_t t = us( nullptr );

    for ( unsigned j = 0; j < Count; ++j )
        a[j] = 0xf800;

    b.ppa_bench.fill_cpu_us = us( nullptr ) - t;

    ppa_client_config_t pc{};
    pc.oper_type = PPA_OPERATION_FILL;
    pc.max_pending_trans_num = 1;

    ppa_client_handle_t client = nullptr;

    if ( ppa_register_client( &pc, &client ) == ESP_OK ) {
        memset( o, 0, Size );

        ppa_fill_oper_config_t cfg{};
        cfg.out.buffer = o;
        cfg.out.buffer_size = Size;
        cfg.out.pic_w = Side;
        cfg.out.pic_h = Side;
        cfg.out.fill_cm = PPA_FILL_COLOR_MODE_RGB565;
        cfg.fill_block_w = Side;
        cfg.fill_block_h = Side;
        cfg.fill_argb_color.val = 0xffff0000u;
        cfg.mode = PPA_TRANS_MODE_BLOCKING;
        t = us( nullptr );

        bool ok = ppa_do_fill( client, &cfg ) == ESP_OK;
        b.ppa_bench.fill_ppa_us = us( nullptr ) - t;
        b.ppa_bench.fill_verified = ok && memcmp( a, o, Size ) == 0;
        ppa_unregister_client( client );
    }

    for ( unsigned j = 0; j < Count; ++j )
        f[j] = uint16_t( j * 1729u + 13u );

    t = us( nullptr );
    memcpy( o, f, Size );
    b.ppa_bench.blit_cpu_us = us( nullptr ) - t;
    pc.oper_type = PPA_OPERATION_BLEND;
    client = nullptr;

    if ( ppa_register_client( &pc, &client ) == ESP_OK ) {
        memset( o, 0, Size );

        ppa_blend_oper_config_t cfg{};
        cfg.in_bg.buffer = a;
        cfg.in_bg.pic_w = Side;
        cfg.in_bg.pic_h = Side;
        cfg.in_bg.block_w = Side;
        cfg.in_bg.block_h = Side;
        cfg.in_bg.blend_cm = PPA_BLEND_COLOR_MODE_RGB565;
        cfg.in_fg.buffer = f;
        cfg.in_fg.pic_w = Side;
        cfg.in_fg.pic_h = Side;
        cfg.in_fg.block_w = Side;
        cfg.in_fg.block_h = Side;
        cfg.in_fg.blend_cm = PPA_BLEND_COLOR_MODE_RGB565;
        cfg.out.buffer = o;
        cfg.out.buffer_size = Size;
        cfg.out.pic_w = Side;
        cfg.out.pic_h = Side;
        cfg.out.blend_cm = PPA_BLEND_COLOR_MODE_RGB565;
        cfg.fg_alpha_update_mode = PPA_ALPHA_FIX_VALUE;
        cfg.fg_alpha_fix_val = 255;
        cfg.mode = PPA_TRANS_MODE_BLOCKING;
        t = us( nullptr );

        bool ok = ppa_do_blend( client, &cfg ) == ESP_OK;
        b.ppa_bench.blit_ppa_us = us( nullptr ) - t;
        b.ppa_bench.blit_verified = ok && memcmp( f, o, Size ) == 0;
        ppa_unregister_client( client );
    }

    ESP_LOGI( TAG, "PPA_FILL_BENCH cpu_us=%lu ppa_us=%lu verified=%u", (unsigned long)b.ppa_bench.fill_cpu_us,
        (unsigned long)b.ppa_bench.fill_ppa_us, unsigned( b.ppa_bench.fill_verified ) );
    ESP_LOGI( TAG, "PPA_BLIT_BENCH cpu_us=%lu ppa_us=%lu verified=%u", (unsigned long)b.ppa_bench.blit_cpu_us,
        (unsigned long)b.ppa_bench.blit_ppa_us, unsigned( b.ppa_bench.blit_verified ) );
    heap_caps_free( a );
    heap_caps_free( f );
    heap_caps_free( o );
}

#endif
// ESP-IDF 5.5.2 on this pre-rev3 P4 calls on_refresh_done from
// the whole-frame DMA completion ISR, after selecting the new link list.
// It is NOT the color-transfer callback (which fires synchronously).
bool IRAM_ATTR scanout_refresh( esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t*, void* user ) {
    const uint32_t now = uint32_t( esp_timer_get_time() );
    portENTER_CRITICAL_ISR( &refresh_mux );
    refresh_stamp.us = now;
    ++refresh_stamp.sequence;
    portEXIT_CRITICAL_ISR( &refresh_mux );

    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR( static_cast<SemaphoreHandle_t>( user ), &woken );
    return woken == pdTRUE;
}

void init_scanout() {
    void *first = nullptr, *second = nullptr;

    // v5.5.2's variadic getter reads a trailing argument; supply a sentinel.
    if ( esp_lcd_dpi_panel_get_frame_buffer(
             b.lcd.panel, 2, &first, &second, static_cast<void**>( nullptr ) ) != ESP_OK ||
        !first || !second || first == second ) {
        ESP_LOGW( TAG, "SCANOUT unavailable; synchronous copy fallback" );
        return;
    }

    b.refresh_done = xSemaphoreCreateBinary();
    if ( !b.refresh_done ) return;

    esp_lcd_dpi_panel_event_callbacks_t callbacks{};
    callbacks.on_refresh_done = scanout_refresh;

    if ( esp_lcd_dpi_panel_register_event_callbacks( b.lcd.panel, &callbacks, b.refresh_done ) != ESP_OK ||
        xSemaphoreTake( b.refresh_done, pdMS_TO_TICKS( 150 ) ) != pdTRUE ) {
        ESP_LOGW( TAG, "SCANOUT refresh unavailable; synchronous copy fallback" );
        return;
    }

    if ( !b.scanout.init( static_cast<uint16_t*>( first ), static_cast<uint16_t*>( second ) ) ) return;
    b.frame = b.scanout.writable();

    // IDF initializes both pages to zero; only the inactive page is writable.
    ESP_LOGI( TAG, "SCANOUT two panel-owned RGB565 pages; DMA refresh fenced" );
}

// Query the refresh-locked scheduler. The previous attempt may have been
// skipped by damage detection, so clear its in-flight marker on query.
bool video_frame_pacing( void*, uint32_t start, unsigned rate, bool begin, uint32_t* deadline ) {
    auto& p = b.refresh_pacing;

    if ( !rate || !b.scanout.ready() || b.video_fault ) {
        p.reset_plan();
        return false;
    }

    if ( begin ) {
        b.frame_start_us = start;
        p.begin();
        return true;
    }

    p.finish_attempt();
    p.observe( read_refresh() );

    const uint32_t now = us( nullptr );
    return deadline && p.deadline( now, rate, *deadline );
}

// Never submit ahead of the refresh immediately preceding our target.
// Usually drawing already consumed this time. A predicted early wake can
// wait for the real IRQ, without altering page ownership or the later fence.
void wait_refresh_submit_window() {
    auto& p = b.refresh_pacing;
    if ( p.active ) p.measure_work( us( nullptr ) - b.frame_start_us );

    if ( p.before_submit( read_refresh() ) ) {
        const uint32_t started = us( nullptr );

        while ( p.before_submit( read_refresh() ) && us( nullptr ) - started < 2 * p.period ) {
            if ( xSemaphoreTake( b.refresh_done, pdMS_TO_TICKS( 40 ) ) != pdTRUE ) break;
        }

        // Lost refresh timing: abandon the pacing hint, not the existing
        // post-submit DMA fence (which will quarantine pages on failure).
        if ( p.before_submit( read_refresh() ) ) p.reset_plan();
    }
}

// The GPIO ISR only latches a notification. All touch I2C reads and
// gesture processing are still in app_main on CPU0.
void touch_irq( esp_lcd_touch_handle_t ) {
    b.touch_irq_pending.fetch_add( 1, std::memory_order_relaxed );
}

void init_touch_irq() {
    if ( !b.ready.touch || !b.touchscreen ) return;

    const auto pin = b.touchscreen->config.int_gpio_num;

    if ( pin != GPIO_NUM_NC && GPIO_IS_VALID_GPIO( pin ) )
        b.touch_irq_registered =
            esp_lcd_touch_register_interrupt_callback( b.touchscreen, touch_irq ) == ESP_OK;

    ESP_LOGI( TAG, "TOUCH IRQ %s; legacy polling until verified, idle heartbeat=%lu ms",
        b.touch_irq_registered ? "registered" : "unavailable",
        (unsigned long)TouchPollPolicy::IdleHeartbeatMs );
}

// The ST7123 publishes 400 kHz as its supported I2C clock (protocol
// V01.11, section 5.3.4). The BSP's ST7123 config defaults to 100 kHz,
// and reads up to ten seven-byte contacts per report. Keep its decoder,
// reset/power sequencing and GPIO handler; change only this device's IO.
// The pinned Tab5 BSP disables IRQ on GT911, so exclude that variant.
void init_fast_touch() {
    if ( !b.touch_irq_registered || !b.touchscreen || !b.touchscreen->io ) return;
    b.touch_base_io = b.touchscreen->io;

    uint8_t base[5] = {}, fast[5] = {};

    if ( esp_lcd_panel_io_rx_param( b.touch_base_io, 0x0005, base, sizeof( base ) ) != ESP_OK ||
        !st7123_info_matches( base, base ) )
        return;

    esp_lcd_panel_io_i2c_config_t cfg{};
    cfg.scl_speed_hz = 400000;
    cfg.dev_addr = 0x55;
    cfg.control_phase_bytes = 1;
    cfg.lcd_cmd_bits = 16;
    cfg.flags.disable_control_phase = 1;
    if ( esp_lcd_new_panel_io_i2c( bsp_i2c_get_handle(), &cfg, &b.touch_fast_io ) != ESP_OK ) return;

    if ( esp_lcd_panel_io_rx_param( b.touch_fast_io, 0x0005, fast, sizeof( fast ) ) != ESP_OK ||
        !st7123_info_matches( base, fast ) ) {
        esp_lcd_panel_io_del( b.touch_fast_io );
        b.touch_fast_io = nullptr;
        ESP_LOGW( TAG, "TOUCH fast IO probe failed; keeping BSP IO" );
        return;
    }

    b.touchscreen->io = b.touch_fast_io;
    b.touch_fast_active = true;
    ESP_LOGI( TAG, "TOUCH ST7123 400 kHz IO verified by firmware descriptor; BSP fallback retained" );
}

bool read_touch_data() {
    return read_touch_with_fallback(
        b.touch_fast_active, [] { return esp_lcd_touch_read_data( b.touchscreen ) == ESP_OK; },
        [] {
            // Keep both handles owned by Board until reboot (no repeated allocation).
            b.touchscreen->io = b.touch_base_io;
            ESP_LOGW( TAG, "TOUCH fast IO read failed; returned to BSP IO" );
        } );
}

void update( void*, PocketOSPlatformState* s );

bool init( void*, PocketOSPlatformState* s ) {
    b.frame = static_cast<uint16_t*>(
        heap_caps_aligned_alloc( 128, Pixels * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    b.stage = static_cast<uint16_t*>(
        heap_caps_aligned_alloc( 128, Pixels * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );

    if ( !b.frame || !b.stage ) {
        ESP_LOGE( TAG, "RGB565 PSRAM allocation failed" );
        heap_caps_free( b.frame );
        heap_caps_free( b.stage );
        b.frame = b.stage = nullptr;
        return false;
    }

    memset( b.frame, 0, Pixels * 2 );
    memset( b.stage, 0, Pixels * 2 );
#if CONFIG_POCKETOS_TAB5_PPA
    ppa_client_config_t pc{};
    pc.oper_type = PPA_OPERATION_SRM;
    pc.max_pending_trans_num = 1;
    if ( ppa_register_client( &pc, &b.ppa ) == ESP_OK ) {
        b.accelerator.rotate = ppa_rotate;

        // An asymmetric deterministic pattern qualifies all rotations before OS boot.
        for ( size_t i = 0; i < Pixels; ++i )
            b.frame[i] = uint16_t( ( i * 1237u ) ^ ( i >> 3 ) );

        for ( int r : { 90, 180, 270 } ) {
            Rect out{};
            const auto result = present( b.accelerator, b.stage, Pixels, r, { 0, 0, width( r ), height( r ) },
                b.frame, Pixels, width( r ), out );

            if ( result != PresentPath::Accelerated ) {
                ESP_LOGW( TAG, "PPA self-check failed: CPU fallback" );
                break;
            }

            const bool crop_ok = qualify_crop( b.stage, b.frame, r, false );
            if ( crop_ok ) b.crop_verified |= uint8_t( 1u << ( r / 90 ) );
            ESP_LOGI( TAG, "ROTATE_ROI r=%d verified=%u mode=%u", r, unsigned( crop_ok ),
                unsigned( b.crop_encoding[r / 90] ) );

            const Rect full{ 0, 0, width( r ), height( r ) };
            uint32_t start = us( nullptr );

            copy_damage( b.stage, Pixels, r, full, b.frame, Pixels, width( r ), out );

            const uint32_t cpu_us = us( nullptr ) - start;
            start = us( nullptr );

            const auto measured =
                present( b.accelerator, b.stage, Pixels, r, full, b.frame, Pixels, width( r ), out );
            const uint32_t ppa_us = us( nullptr ) - start;

            if ( measured == PresentPath::Accelerated ) {
                b.rotation_costs[r / 90].full( PresentPath::Software, cpu_us );
                b.rotation_costs[r / 90].full( PresentPath::Accelerated, ppa_us );
                b.ppa_bench = { cpu_us, ppa_us, 1 };
                ESP_LOGI( TAG, "ROTATE_BENCH r=%d cpu_us=%lu ppa_us=%lu", r, (unsigned long)cpu_us,
                    (unsigned long)ppa_us );
            } else {
                ESP_LOGW( TAG, "PPA benchmark failed: CPU fallback" );
                break;
            }
        }

        memset( b.frame, 0, Pixels * 2 );
        memset( b.stage, 0, Pixels * 2 );
        ppa_extra_bench();
    }
#endif
    b.scratch = b.frame;

    const bool i2c = bsp_i2c_init() == ESP_OK;
    bsp_display_config_t display{};

    display.dsi_bus.lane_bit_rate_mbps = BSP_LCD_MIPI_DSI_LANE_BITRATE_MBPS;
    b.ready.video = i2c && bsp_display_new_with_handles( &display, &b.lcd ) == ESP_OK;

    if ( b.ready.video ) {
        b.ready.video =
            esp_lcd_panel_disp_on_off( b.lcd.control ? b.lcd.control : b.lcd.panel, true ) == ESP_OK;
        if ( b.ready.video ) bsp_display_brightness_set( 80 );
    }

    log_status( "DSI RGB565", b.ready.video );

    if ( !b.ready.video ) {
        heap_caps_free( b.frame );
        heap_caps_free( b.stage );
        b.frame = b.stage = nullptr;
        return false;
    }

    init_scanout();
#if CONFIG_POCKETOS_TAB5_PPA
    // Qualify CPU/PPA costs while LCD DMA is actually reading the other
    // page. Both source and writable page already exist and hold black.
    // No present or page ownership transition is performed here.
    if ( b.scanout.ready() && b.accelerator.rotate && !b.accelerator.disabled ) {
        auto* dst = b.scanout.writable();
        for ( int r : { 90, 180, 270 } ) {
            const Rect all{ 0, 0, width( r ), height( r ) };
            Rect out{};
            uint32_t t = us( nullptr );
            const bool ok = copy_damage( dst, Pixels, r, all, b.scratch, Pixels, width( r ), out );
            const uint32_t cpu = us( nullptr ) - t;

            t = us( nullptr );

            const auto route =
                present( b.accelerator, dst, Pixels, r, all, b.scratch, Pixels, width( r ), out );
            const uint32_t ppa = us( nullptr ) - t;

            if ( ok && route == PresentPath::Accelerated ) {
                b.rotation_costs[r / 90].cpu_us = cpu;
                b.rotation_costs[r / 90].ppa_us = ppa;
                diag( "ROTATE_ACTIVE r=%d cpu_us=%lu ppa_us=%lu", r, (unsigned long)cpu, (unsigned long)ppa );
                ESP_LOGI( TAG, "ROTATE_ACTIVE r=%d cpu_us=%lu ppa_us=%lu", r, (unsigned long)cpu,
                    (unsigned long)ppa );

                // Repeat the independent pixel oracle on the actual inactive
                // scanout page while the panel reads the other page.
                for ( size_t i = 0; i < Pixels; ++i )
                    b.scratch[i] = uint16_t( ( i * 1237u ) ^ ( i >> 3 ) );

                const bool crop_ok = qualify_crop( dst, b.scratch, r, true );

                if ( crop_ok )
                    b.crop_verified |= uint8_t( 1u << ( r / 90 ) );
                else
                    b.crop_verified &= uint8_t( ~( 1u << ( r / 90 ) ) );

                ESP_LOGI( TAG, "ROTATE_ROI_SCANOUT r=%d verified=%u mode=%u", r, unsigned( crop_ok ),
                    unsigned( b.crop_encoding[r / 90] ) );
                memset( b.scratch, 0, Pixels * 2 );
                memset( dst, 0, Pixels * 2 );
                crop_sync( dst, ESP_CACHE_MSYNC_FLAG_DIR_C2M );
            }
        }
    }
#endif
    if ( i2c ) {
        bsp_touch_config_t cfg{};
        b.ready.touch = bsp_touch_new( &cfg, &b.touchscreen ) == ESP_OK;
        init_touch_irq();
        init_fast_touch();

        bmi270_driver_config_t bc{};
        bc.addr = 0x68;
        bc.interface = BMI270_USE_I2C;
        bc.i2c_bus = bsp_i2c_get_handle();

        if ( bmi270_create( &bc, &b.imu ) == ESP_OK && b.imu ) {
            bmi270_config_t ic{};
            ic.acce_odr = BMI270_ACC_ODR_100_HZ;
            ic.acce_range = BMI270_ACC_RANGE_4_G;
            ic.gyro_odr = BMI270_GYR_ODR_100_HZ;
            ic.gyro_range = BMI270_GYR_RANGE_1000_DPS;
            b.ready.imu = bmi270_start( b.imu, &ic ) == ESP_OK;
        }

        b.ready.rtc = add_i2c( b.rtc, 0x32 );
        b.ready.power = add_i2c( b.ina, 0x41 );
    }

    b.sd_lock = xSemaphoreCreateMutex();
    b.ready.sd = b.sd_lock && bsp_sdcard_mount() == ESP_OK;

    if ( b.ready.sd ) {
        const sdmmc_card_t* card = bsp_sdcard_get_handle();
        if ( card )
            b.sd_mib = s->storage_mb = capacity_mib( card->csd.capacity, card->csd.sector_size );
        else
            b.ready.sd = false;
    }

    esp_codec_dev_sample_info_t fmt{};
    fmt.sample_rate = AudioRate;
    fmt.channel = 2;
    fmt.bits_per_sample = 16;
    b.speaker = bsp_audio_codec_speaker_init();

    const bool speaker_open = b.speaker && esp_codec_dev_open( b.speaker, &fmt ) == ESP_CODEC_DEV_OK;
    bool mic_open = false;
#if CONFIG_POCKETOS_TAB5_MIC_ON_BOOT
    b.mic = bsp_audio_codec_microphone_init();
    mic_open = b.mic && esp_codec_dev_open( b.mic, &fmt ) == ESP_CODEC_DEV_OK;
#endif
    // Both codecs share clocks/I2S: finish configuring before either worker runs.
    if ( speaker_open ) {
        b.tones = xQueueCreate( 4, sizeof( AudioCommand ) );
        b.pcm_out = xQueueCreate( 8, sizeof( hw::PcmBlock ) );

        if ( b.tones ) {
            b.speaker_healthy = true;
            b.ready.speaker = xTaskCreate( speaker_worker, "tab5_spk", 4096, nullptr, 3, nullptr ) == pdPASS;
            if ( !b.ready.speaker ) b.speaker_healthy = false;
        }
    }

    if ( mic_open ) {
        b.pcm_in = xQueueCreate( 32, sizeof( hw::PcmBlock ) );
        b.mic_healthy = true;
        b.ready.mic = xTaskCreate( mic_worker, "tab5_mic", 4096, nullptr, 3, nullptr ) == pdPASS;
        if ( !b.ready.mic ) b.mic_healthy = false;
    }

    b.ready.wifi = wifi_init();
#if !CONFIG_POCKETOS_TAB5_WIFI
    ESP_LOGI( TAG, "C6 radio intentionally disabled in this profile" );
#endif
    usb_serial_jtag_driver_config_t serial_cfg{};
    serial_cfg.rx_buffer_size = 256;
    serial_cfg.tx_buffer_size = 1024;
    b.serial = usb_serial_jtag_driver_install( &serial_cfg ) == ESP_OK;
    log_status( "USB serial/JTAG", b.serial );
    shared_init();
    extended_init();
    log_status( "touch", b.ready.touch );
    log_status( "BMI270", b.ready.imu );
    log_status( "SD", b.ready.sd );
    log_status( "speaker", b.ready.speaker );
    log_status( "mic", b.ready.mic );
    log_status( "WiFi scan", b.ready.wifi );
    log_status( "USB host", b.ready.usb );
    log_status( "RS485", b.ready.rs485 );
    s->video_ready = true;
    s->touch_ready = b.ready.touch;
    s->storage_ready = b.ready.sd;
    s->audio_ready = b.ready.speaker;
    s->network_ready = b.ready.wifi;
    s->serial_ready = b.serial;
    s->cpu_cores = 2;
    s->cpu_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
    s->battery_percent = -1;
    s->battery_mv = -1;
    update( nullptr, s );
    return true;
}

void update( void*, PocketOSPlatformState* s ) {
    const uint32_t start = us( nullptr ), now = ms( nullptr );

    if ( now - b.last_refresh_log >= 1000 ) {
        b.last_refresh_log = now;

        const auto& p = b.refresh_pacing;
        diag(
            "VSYNC locked=%u seq=%lu period_us=%lu stride=%u target_hz=%u effective_millihz=%lu work_us=%lu lead_us=%lu late_starts=%lu missed_frames=%lu missed_refreshes=%lu",
            unsigned( p.planned && p.ready( start ) ), (unsigned long)read_refresh().sequence,
            (unsigned long)p.period, p.stride, p.rate,
            (unsigned long)( p.period && p.stride ? 1000000000u / ( p.period * p.stride ) : 0 ),
            (unsigned long)p.work_us, (unsigned long)p.lead_us(), (unsigned long)p.late_starts,
            (unsigned long)p.missed_frames, (unsigned long)p.missed_refreshes );
    }

    auto& profile = b.poll_profile;
    if ( !profile.loops ) profile.since = now;
    ++profile.loops;
    s->video_ready = b.ready.video && !b.video_fault;
    s->touching = false;

    if ( b.ready.touch ) {
        const uint32_t irq =
            b.touch_irq_registered ? b.touch_irq_pending.exchange( 0, std::memory_order_relaxed ) : 0;
        profile.irqs += irq;

        const bool line_active = b.touch_irq_registered &&
            gpio_get_level( b.touchscreen->config.int_gpio_num ) ==
                int( b.touchscreen->config.levels.interrupt );

        if ( b.touch_poll.due( now, irq != 0, line_active ) ) {
            ++profile.reads;

            uint16_t x = 0, y = 0, strength = 0;
            uint8_t count = 0;
            Point point{};
            const bool ok = read_touch_data();

            s->touching = ok &&
                esp_lcd_touch_get_coordinates( b.touchscreen, &x, &y, &strength, &count, 1 ) && count &&
                touch( b.rotation, { x, y }, point );
            b.touch_poll.sampled( now, ok, s->touching );

            if ( s->touching ) {
                s->touch_x = uint16_t( point.x );
                s->touch_y = uint16_t( point.y );
            }
        }

        s->touch_ready = b.touch_poll.healthy;
    }

    const uint32_t after_touch = us( nullptr );
    profile.touch_us += after_touch - start;
    if ( after_touch - start > profile.touch_max ) profile.touch_max = after_touch - start;

    if ( now - b.last_sensor >= 50 || b.last_sensor == 0 ) {
        b.last_sensor = now;
        if ( b.ready.imu ) {
            float ax, ay, az, gx, gy, gz;
            s->imu_ready = bmi270_get_acce_data( b.imu, &ax, &ay, &az ) == ESP_OK &&
                bmi270_get_gyro_data( b.imu, &gx, &gy, &gz ) == ESP_OK;

            if ( s->imu_ready ) {
                s->accel_x = ax;
                s->accel_y = ay;
                s->accel_z = az;
                s->gyro_x = gx;
                s->gyro_y = gy;
                s->gyro_z = gz;
            }
        }
    }

    if ( now - b.last_heap >= 5000 || b.last_heap == 0 ) {
        b.last_heap = now;

        const size_t total = heap_caps_get_total_size( MALLOC_CAP_8BIT );
        const size_t free = heap_caps_get_free_size( MALLOC_CAP_8BIT );

        s->heap_total_bytes = total <= INT32_MAX ? static_cast<int32_t>( total ) : -1;
        s->heap_free_bytes = free <= INT32_MAX ? static_cast<int32_t>( free ) : -1;
        diag(
            "HEAP internal_free=%u internal_largest=%u psram_free=%u psram_largest=%u psram_min=%u dropped=%lu",
            unsigned( heap_caps_get_free_size( MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT ) ),
            unsigned( heap_caps_get_largest_free_block( MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT ) ),
            unsigned( heap_caps_get_free_size( MALLOC_CAP_SPIRAM ) ),
            unsigned( heap_caps_get_largest_free_block( MALLOC_CAP_SPIRAM ) ),
            unsigned( heap_caps_get_minimum_free_size( MALLOC_CAP_SPIRAM ) ),
            (unsigned long)b.diagnostics.dropped );
    }

    // Stagger the RTC and power reads rather than bunch both with the IMU.
    if ( now - b.last_slow >= 1000 || b.last_slow == 0 ) {
        b.last_slow = now;

        hw::Clock c{};
        s->rtc_ready = read_calendar( c );
        b.rtc_valid = s->rtc_ready;

        if ( s->rtc_ready ) {
            s->rtc_hour = c.hour;
            s->rtc_minute = c.minute;
            s->rtc_second = c.second;
            s->rtc_year = c.year;
            s->rtc_month = c.month;
            s->rtc_day = c.day;
        }
    } else if ( ( !b.last_power && now - b.last_slow >= 250 ) ||
        ( b.last_power && now - b.last_power >= 1000 ) ) {
        b.last_power = now;

        int mv, uv;
        s->power_ready = power_read( mv, uv );
        b.battery_mv = s->power_ready ? mv : -1;
        b.shunt_uv = s->power_ready ? uv : 0;
        s->battery_mv = s->power_ready ? mv : -1;
        s->battery_percent = -1; // INA226 voltage/current monitor, not a fuel gauge.

        // Neither the supply source nor the battery state of charge can be
        // inferred reliably from rail voltage alone. Report the raw sample.
        if ( s->power_ready ) ESP_LOGD( TAG, "INA226 bus %d mV, shunt %d uV", mv, uv );
    }

    const uint32_t after_sensors = us( nullptr );
    profile.sensor_us += after_sensors - after_touch;
    if ( after_sensors - after_touch > profile.sensor_max ) profile.sensor_max = after_sensors - after_touch;
    s->audio_ready = b.speaker_healthy.load();
    s->microphone_level = b.mic_healthy.load() ? float( b.mic_level.load() ) / 32768.f : 0;
    s->network_ready = radio_ready();

    if ( b.radio.failed() ) {
        b.wifi_online = false;
        b.wifi_joining = false;
        b.scan_running = false;
        b.wifi_result = 0;
        b.ble_ready = false;
        b.ble_scanning = false;
        b.ble_connecting = false;
        b.ble_conn = 0xffff;
        b.gatt_busy = false;
        b.gatt_error = true;
        s->wifi_count = 0;
        s->wifi_rssi = 0;
        snprintf( s->wifi_ssid, sizeof( s->wifi_ssid ), "-" );
        b.wifi_list = {};
    }

    if ( radio_ready() && b.wifi_result.exchange( 0 ) ) {
        uint16_t count = 0;

        if ( esp_wifi_scan_get_ap_num( &count ) == ESP_OK ) {
            s->wifi_count = count;

            wifi_ap_record_t records[12]{};
            uint16_t n = count > 12 ? 12 : count;

            b.wifi_list = {};

            if ( n && esp_wifi_scan_get_ap_records( &n, records ) == ESP_OK ) {
                b.wifi_list.count = uint8_t( n );

                for ( unsigned i = 0; i < n; ++i ) {
                    auto& a = b.wifi_list.entries[i];
                    snprintf(
                        a.ssid, sizeof( a.ssid ), "%.32s", reinterpret_cast<const char*>( records[i].ssid ) );
                    a.rssi = records[i].rssi;
                    a.auth = uint8_t( records[i].authmode );
                }

                s->wifi_rssi = records[0].rssi;
                snprintf( s->wifi_ssid, sizeof( s->wifi_ssid ), "%.31s",
                    reinterpret_cast<const char*>( records[0].ssid ) );
            } else {
                s->wifi_rssi = 0;
                snprintf( s->wifi_ssid, sizeof( s->wifi_ssid ), "-" );
            }

            esp_wifi_clear_ap_list();
        }

        b.scan_running = false;
    }

    s->wifi_scanning = b.scan_running.load();

    if ( radio_ready() && b.wifi_joining && now - b.wifi_join_started > 20000 ) {
        esp_wifi_disconnect();
        b.wifi_joining = false;
    }

    if ( b.serial ) {
        uint8_t chunk[32];
        const int n = usb_serial_jtag_read_bytes( chunk, sizeof( chunk ), 0 );

        for ( int i = 0; i < n; ++i ) {
            const uint8_t ch = chunk[i];
            if ( ch == 13 || ch == 10 ) {
                if ( ch == 13 || !s->console_submit_count ) ++s->console_submit_count;
            } else if ( ch == 8 || ch == 127 )
                ++s->console_backspace_count;
            else if ( ch >= 32 && s->console_text_length < sizeof( s->console_text ) - 1 ) {
                s->console_text[s->console_text_length++] = char( ch );
                s->console_text[s->console_text_length] = 0;
            }
        }
    }

    const uint32_t after_io = us( nullptr );
    profile.radio_serial_us += after_io - after_sensors;
    extended_update( s );

    const uint32_t extended_us = us( nullptr ) - after_io;
    profile.extended_us += extended_us;
    if ( extended_us > profile.extended_max ) profile.extended_max = extended_us;

    if ( now - profile.since >= 1000u ) {
        const uint32_t n = profile.loops;
        diag(
            "POLL loops=%lu touch_reads=%lu irq_events=%lu irq_verified=%d touch_fast=%d touch_avg_us=%llu touch_max_us=%lu sensor_avg_us=%llu sensor_max_us=%lu radio_serial_avg_us=%llu extended_avg_us=%llu extended_max_us=%lu",
            (unsigned long)n, (unsigned long)profile.reads, (unsigned long)profile.irqs,
            int( b.touch_poll.irq_verified ), int( b.touch_fast_active ),
            (unsigned long long)( profile.touch_us / n ), (unsigned long)profile.touch_max,
            (unsigned long long)( profile.sensor_us / n ), (unsigned long)profile.sensor_max,
            (unsigned long long)( profile.radio_serial_us / n ),
            (unsigned long long)( profile.extended_us / n ), (unsigned long)profile.extended_max );
        diag(
            "LOG_IO format_us=%llu format_max_us=%lu write_us=%llu write_max_us=%lu bytes=%lu blocked=%lu dropped=%lu queued=%u",
            (unsigned long long)b.diag_format_us, (unsigned long)b.diag_format_max,
            (unsigned long long)b.diag_write_us, (unsigned long)b.diag_write_max,
            (unsigned long)b.diagnostics.bytes, (unsigned long)b.diagnostics.blocked,
            (unsigned long)b.diagnostics.dropped, b.diagnostics.count );
        profile = {};
    }
}

uint16_t* fb( void*, size_t* n ) {
    if ( n ) *n = b.frame ? Pixels : 0;
    return b.frame;
}

void damage_tiles( void*, const PocketOSDamageTiles* tiles ) {
    b.damage_tiles = tiles;
}

void blit( void*, int x, int y, int w, int h, const uint16_t* p, int stride ) {
    const auto* tiles = b.damage_tiles;
    b.damage_tiles = nullptr;
    b.present_telemetry.begin();

    if ( !b.ready.video || b.video_fault || !b.frame || !b.stage || !p ||
        !logical_valid( b.rotation, { x, y, w, h } ) || stride != width( b.rotation ) )
        return;

    // The Core contract passes a pointer into its own registered framebuffer.
    size_t off = size_t( y ) * stride + x;
    if ( p != b.frame + off ) return;

    Rect damage{ x, y, w, h }, physical_damage{};
    auto& costs = b.rotation_costs[b.rotation / 90];
    const bool ppa_available = b.accelerator.rotate && !b.accelerator.disabled;

    // With panel-owned pages the IDF detects the address and skips its
    // CPU copy. A rotated frame needs one physical transform, directly
    // into the inactive panel page, never a further staging-to-LCD copy.
    if ( b.scanout.ready() ) {
        const uint32_t start = us( nullptr );
        uint16_t* page = b.scanout.writable();

        if ( !page ) return;

        auto route = PresentPath::Software;
        uint32_t rotate_us = 0, diff_us = 0, shadow_us = 0;
        size_t partial_budget = 0, direct_budget = 0;
        RotationPlan plan{};

        if ( b.rotation != 0 ) {
            // b.stage is otherwise unused on the panel-owned path; reuse
            // it as the last fenced logical shadow, no extra framebuffer.
            const uint32_t diff_start = us( nullptr );
            partial_budget = costs.budget( size_t( damage.w ) * damage.h, ppa_available );
            direct_budget = costs.direct_budget( ppa_available );

            const bool crop_ok = ppa_available && ( b.crop_verified & ( 1u << ( b.rotation / 90 ) ) );

            // At most half a frame: ~22 ms at the measured active-DMA rate.
            // A crop is optional and never affects scanout page ownership.
            const size_t crop_budget = crop_ok ? Pixels / 2 : 0;

            plan = tiles ? b.rotated_scanout.plan_tiles(
                               b.rotation, damage, tiles, b.force_full, direct_budget, crop_budget )
                         : b.rotated_scanout.plan( b.rotation, damage, b.frame, b.stage, b.force_full,
                               partial_budget, direct_budget );
            diff_us = us( nullptr ) - diff_start;
            costs.compare( diff_us, plan.compared_pixels );

            if ( plan.work == RotationWork::Skip ) {
                ++b.skipped_present;
                b.present_telemetry.skip( diff_us );
                return;
            }

            const uint32_t rotate_start = us( nullptr );
            b.last_damage_pixels = plan.changed.area( width( b.rotation ), height( b.rotation ) );
            b.last_repair_pixels = plan.repair_pixels;

            bool partial_done = false;
#if CONFIG_POCKETOS_TAB5_PPA
            if ( plan.cropped ) {
                bool ok = true;
                plan.repair.blocks( width( b.rotation ), height( b.rotation ), [&]( Rect a ) {
                    if ( ok ) ok = ppa_crop( page, b.frame, b.rotation, a );
                } );

                if ( ok ) {
                    route = PresentPath::Accelerated;
                    partial_done = true;
                    ++b.crop_rotates;
                } else
                    b.crop_verified &= uint8_t( ~( 1u << ( b.rotation / 90 ) ) );
                // A failed hardware operation may have modified its output;
                // overwrite the complete inactive page before submission.
            }
#endif
            if ( !plan.cropped && plan.work == RotationWork::Partial &&
                b.rotated_scanout.rotate_partial( plan, b.rotation, page, b.frame ) ) {
                route = PresentPath::Software;
                partial_done = true;
            }

            if ( !partial_done ) {
                plan.work = RotationWork::Full;
                plan.rotated_pixels = Pixels;
                route = present( b.accelerator, page, Pixels, b.rotation,
                    { 0, 0, width( b.rotation ), height( b.rotation ) }, b.frame, Pixels, width( b.rotation ),
                    physical_damage, costs.prefer_ppa( ppa_available ) );
            }

            rotate_us = us( nullptr ) - rotate_start;

            if ( route == PresentPath::Rejected ) {
                b.rotated_scanout.reset();
                b.force_full = true;
                return;
            }

            b.rotated_pixels += plan.rotated_pixels;
            b.compared_pixels += plan.compared_pixels;
            b.shadow_pixels += plan.shadow_pixels;

            if ( route == PresentPath::Accelerated ) {
                ++b.ppa_rotates;
                b.ppa_rotate_us += rotate_us;
            } else {
                ++b.cpu_rotates;
                b.cpu_rotate_us += rotate_us;
            }
        } else if ( page != b.frame )
            return;

        wait_refresh_submit_window();

        const uint32_t submit_start = us( nullptr );
        if ( !b.scanout.submit( page ) ) return;

        // Full cache writeback is intentional: a deferred logical restore
        // may have written pixels outside the app damage on this back page.
        const bool ok = esp_lcd_panel_draw_bitmap( b.lcd.panel, 0, 0, PW, PH, page ) == ESP_OK;
        const uint32_t submitted = us( nullptr );

        // Discard any event from BEFORE or DURING draw_bitmap; wait for a
        // subsequent DMA completion that has selected the submitted page.
        // ISR and the app run on the installing core (CPU0).
        if ( ok ) xSemaphoreTake( b.refresh_done, 0 );

        if ( !ok || xSemaphoreTake( b.refresh_done, pdMS_TO_TICKS( 150 ) ) != pdTRUE ||
            !b.scanout.complete() ) {
            b.scanout.fault();
            b.video_fault = true;
            b.frame = b.scratch;
            ESP_LOGE( TAG, "SCANOUT fence failed; pages quarantined, restart to recover" );
            return;
        }

        const uint32_t fenced = us( nullptr );
        b.refresh_pacing.presented( read_refresh() );

        if ( b.rotation != 0 ) {
            b.rotated_scanout.commit( plan, b.rotation, b.frame, b.stage );

            if ( !plan.direct )
                shadow_us = us( nullptr ) - fenced;
            else
                ++b.damage_direct_count;

            if ( plan.work == RotationWork::Full )
                costs.full( route, rotate_us );
            else if ( route == PresentPath::Software )
                costs.partial( rotate_us, plan.rotated_pixels );

            costs.shadow( shadow_us, plan.shadow_pixels );
        }

        const uint32_t end = us( nullptr );
        b.present_telemetry.finish(
            true, b.rotation, route, rotate_us, submitted - submit_start, fenced - submitted );

        if ( b.rotation != 0 )
            b.present_telemetry.work( diff_us, shadow_us, plan.changed_pixels, plan.rotated_pixels );

        if ( b.rotation == 0 ) b.frame = b.scanout.writable();
        ++b.flip_count;
        b.fence_us += fenced - submitted;

        const bool full = b.rotation != 0 ? plan.work == RotationWork::Full
                                          : b.force_full || size_t( damage.w ) * damage.h == Pixels;
        b.force_full = false;
        b.prepare_us += submit_start - start;
        b.submit_us += submitted - submit_start;
        if ( b.rotation == 0 ) ++b.direct_count;
        if ( route == PresentPath::Accelerated ) ++b.ppa_count;

        if ( full ) {
            ++b.full_count;
            b.full_us += end - start;
        } else {
            ++b.partial_count;
            b.partial_us += end - start;
        }

        if ( ( b.full_count + b.partial_count ) % 120 == 0 ) {
            diag(
                "PRESENT count full=%lu partial=%lu ppa=%lu avg_full_us=%llu avg_partial_us=%llu direct=%lu avg_prepare_us=%llu avg_submit_us=%llu flips=%lu avg_fence_us=%llu skipped=%lu",
                (unsigned long)b.full_count, (unsigned long)b.partial_count, (unsigned long)b.ppa_count,
                (unsigned long long)( b.full_count ? b.full_us / b.full_count : 0 ),
                (unsigned long long)( b.partial_count ? b.partial_us / b.partial_count : 0 ),
                (unsigned long)b.direct_count, (unsigned long long)( b.prepare_us / b.flip_count ),
                (unsigned long long)( b.submit_us / b.flip_count ), (unsigned long)b.flip_count,
                (unsigned long long)( b.fence_us / b.flip_count ), (unsigned long)b.skipped_present );

            // Logical traffic estimate, not a PSRAM bus transaction counter.
            // Each transform/compare/shadow pixel reads or writes 2 RGB565
            // bytes on each side. Scanout/cache effects are separate.
            diag(
                "MOVE pixels_rot=%llu pixels_compare=%llu pixels_shadow=%llu logical_bytes=%llu cpu_n=%lu cpu_us=%llu ppa_n=%lu ppa_us=%llu",
                (unsigned long long)b.rotated_pixels, (unsigned long long)b.compared_pixels,
                (unsigned long long)b.shadow_pixels,
                (unsigned long long)( 4 * ( b.rotated_pixels + b.compared_pixels + b.shadow_pixels ) ),
                (unsigned long)b.cpu_rotates, (unsigned long long)b.cpu_rotate_us,
                (unsigned long)b.ppa_rotates, (unsigned long long)b.ppa_rotate_us );

            if ( b.rotation != 0 )
                diag(
                    "ROTATE_COST r=%d cpu_full_us=%lu ppa_full_us=%lu cpu_partial_equiv_us=%lu diff_equiv_us=%lu shadow_equiv_us=%lu budget_pixels=%lu direct_budget_pixels=%lu direct_damage=%lu crop_n=%lu damage_pixels=%lu repair_pixels=%lu",
                    b.rotation, (unsigned long)costs.cpu_us, (unsigned long)costs.ppa_us,
                    (unsigned long)costs.partial_cpu_us, (unsigned long)costs.diff_us,
                    (unsigned long)costs.shadow_us, (unsigned long)partial_budget,
                    (unsigned long)direct_budget, (unsigned long)b.damage_direct_count,
                    (unsigned long)b.crop_rotates, (unsigned long)b.last_damage_pixels,
                    (unsigned long)b.last_repair_pixels );
        }

        return;
    }

    if ( b.force_full ) {
        damage = { 0, 0, width( b.rotation ), height( b.rotation ) };
        p = b.frame;
        off = 0;
    }

    const uint32_t start = us( nullptr );
    const uint16_t* band = portrait_band( b.frame, Pixels, b.rotation, damage, physical_damage );
    const bool direct = band != nullptr;
    auto route = PresentPath::Software;
    uint32_t rotate_us = 0;

    if ( !direct ) {
        const uint32_t rotate_start = us( nullptr );
        route = present( b.accelerator, b.stage, Pixels, b.rotation, damage, p, Pixels - off, stride,
            physical_damage, costs.prefer_ppa( ppa_available ) );
        rotate_us = us( nullptr ) - rotate_start;
        if ( route == PresentPath::Rejected ) return;
        band = b.stage + size_t( physical_damage.y ) * PW;
    }

    const bool full = size_t( damage.w ) * damage.h == Pixels;

    // Full-width band is contiguous. Non-DMA2D IDF copies synchronously;
    // the frame/staging source stays immutable for the duration of this call.
    // A rotation always forces full staging rebuild before partial updates.
    const int top = physical_damage.y, bottom = top + physical_damage.h;
    const uint32_t submit_start = us( nullptr );

    if ( esp_lcd_panel_draw_bitmap( b.lcd.panel, 0, top, PW, bottom, band ) != ESP_OK ) {
        b.video_fault = true;
        ESP_LOGE( TAG, "DSI present failed; restart to recover" );
        return;
    }

    b.force_full = false;

    const uint32_t end = us( nullptr ), elapsed = end - start;
    if ( b.rotation != 0 && full ) costs.full( route, rotate_us );
    b.present_telemetry.finish( false, b.rotation, route, rotate_us, end - submit_start, 0 );
    b.prepare_us += submit_start - start;
    b.submit_us += end - submit_start;
    if ( direct ) ++b.direct_count;
    if ( route == PresentPath::Accelerated ) ++b.ppa_count;

    if ( full ) {
        ++b.full_count;
        b.full_us += elapsed;
    } else {
        ++b.partial_count;
        b.partial_us += elapsed;
    }

    if ( ( b.full_count + b.partial_count ) % 120 == 0 ) {
        diag(
            "PRESENT count full=%lu partial=%lu ppa=%lu avg_full_us=%llu avg_partial_us=%llu direct=%lu avg_prepare_us=%llu avg_submit_us=%llu",
            (unsigned long)b.full_count, (unsigned long)b.partial_count, (unsigned long)b.ppa_count,
            (unsigned long long)( b.full_count ? b.full_us / b.full_count : 0 ),
            (unsigned long long)( b.partial_count ? b.partial_us / b.partial_count : 0 ),
            (unsigned long)b.direct_count,
            (unsigned long long)( b.prepare_us / ( uint64_t( b.full_count ) + b.partial_count ) ),
            (unsigned long long)( b.submit_us / ( uint64_t( b.full_count ) + b.partial_count ) ) );
    }
}

bool present_profile( void*, PocketOSPresentProfile* out ) {
    return b.present_telemetry.take( out );
}

void orientation( void*, int r ) {
    if ( !rotation_ok( r ) ) return;

    const int panel = panel_rotation( r );
    if ( panel == b.rotation ) return;

    if ( b.scanout.ready() ) {
        // Core materialized the last logical frame before asking us to
        // change its layout. These copies occur only on orientation changes.
        if ( b.rotation == 0 && panel != 0 ) {
            memcpy( b.scratch, b.frame, Pixels * 2 );
            b.frame = b.scratch;
        } else if ( b.rotation != 0 && panel == 0 ) {
            b.frame = b.scanout.writable();
            memcpy( b.frame, b.scratch, Pixels * 2 );
        }
    }

    b.rotation = panel;
    b.force_full = true;
    b.rotated_scanout.reset();
}

void brightness( void*, int n ) {
    if ( b.ready.video ) bsp_display_brightness_set( n < 0 ? 0 : n > 100 ? 100 : n );
}

void tone( void*, int hz, int duration ) {
    Tone t;
    if ( b.speaker_healthy && b.tones && tone_begin( t, hz, duration ) ) {
        AudioCommand c{ hz, duration };
        xQueueSend( b.tones, &c, 0 );
    }
}

void volume( void*, int v ) {
    b.volume = v < 0 ? 0 : v > 100 ? 100 : v;
}

void scan( void* ) {
    if ( !radio_ready() || b.scan_running.exchange( true ) ) return;
    if ( esp_wifi_scan_start( nullptr, false ) != ESP_OK ) b.scan_running = false;
}

struct UsbGuard {
    bool locked = false, usb = false;
    SemaphoreHandle_t lock = nullptr;

    explicit UsbGuard( const char* path ) : usb( path && strncmp( path, "/usb/", 5 ) == 0 ) {
        lock = usb ? b.usb_lock : b.sd_lock;
        if ( lock ) locked = xSemaphoreTake( lock, pdMS_TO_TICKS( 100 ) ) == pdTRUE;
    }

    ~UsbGuard() {
        if ( locked ) xSemaphoreGive( lock );
    }
};

const char* storage_root( const UsbGuard& guard, const char*& path ) {
    if ( guard.usb ) {
        if ( !guard.locked || !b.usb_mib.load() ) return nullptr;
        path += 5;
        return "/usb/pocketos";
    }
    return guard.locked && b.ready.sd ? SDROOT : nullptr;
}

bool storage_read( void*, const char* path, void* out, size_t cap, size_t* n ) {
    if ( n ) *n = 0;

    char resolved[256];
    UsbGuard guard( path );
    const char* root = storage_root( guard, path );

    if ( !root || !out || !storage_path( root, path, resolved, sizeof( resolved ) ) ) return false;

    FILE* f = fopen( resolved, "rb" );
    if ( !f ) return false;

    const long length = fseek( f, 0, SEEK_END ) == 0 ? ftell( f ) : -1;
    const bool fits = length >= 0 && uint64_t( length ) <= cap && fseek( f, 0, SEEK_SET ) == 0;
    size_t len = fits ? fread( out, 1, size_t( length ), f ) : 0;
    const bool read_ok = fits && len == size_t( length ) && !ferror( f );
    const bool closed = fclose( f ) == 0;

    if ( read_ok && closed && n ) *n = len;
    return read_ok && closed;
}

bool storage_write( void*, const char* path, const void* data, size_t n ) {
    char resolved[256];
    UsbGuard guard( path );
    const char* root = storage_root( guard, path );

    if ( !root || ( !data && n ) || !storage_path( root, path, resolved, sizeof( resolved ) ) ) return false;

    // Make directories only inside PocketOS' dedicated folder. No card format.
    for ( char* q = resolved + ( guard.usb ? strlen( "/usb" ) : strlen( BSP_SD_MOUNT_POINT ) ) + 1; *q; ++q )
        if ( *q == '/' ) {
            *q = 0;
            mkdir( resolved, 0770 );
            *q = '/';
        }

    FILE* f = fopen( resolved, "wb" );
    if ( !f ) return false;

    const bool written = !n || fwrite( data, 1, n, f ) == n;
    const bool flushed = fflush( f ) == 0;
    const bool closed = fclose( f ) == 0;

    return written && flushed && closed;
}

void serial_write( void*, const char* text ) {
    if ( text ) queue_diag( "%s", text );
}

void console_write( void*, const char* text ) {
    if ( text ) queue_diag( "%s", text );
}

void restart( void* ) {
    esp_restart();
}
#include "extended.hpp"
}


PocketOSPlatform pocket_os_platform_default() {
    PocketOSPlatform p{};
    p.user = &b;
    p.video_width = tab5::PW;
    p.video_height = tab5::PH;
    p.button_count = 0;
    p.init = init;
    p.update = update;
    p.millis = ms;
    p.micros = us;
    p.monotonic_micros = us64;
    p.delay_ms = delay_ms;
    p.video_framebuffer = fb;
    p.video_unpreserved_pages = true;
    p.video_blit_rgb565 = blit;
    p.video_orientation = orientation;
    p.video_brightness = brightness;
    p.video_present_profile = present_profile;
    p.video_frame_pacing = video_frame_pacing;
    p.video_damage_tiles = damage_tiles;
    p.diagnostic_enable = diagnostic_enable;
    p.storage_read = storage_read;
    p.storage_write = storage_write;
    p.audio_tone = tone;
    p.audio_volume = volume;
    p.network_scan = scan;
    p.network_http = network_http;
    p.serial_write = serial_write;
    p.console_write = console_write;
    p.restart = restart;
    return p;
}

extern "C" void app_main() {
    auto platform = pocket_os_platform_default();
    void* mem = heap_caps_aligned_alloc(
        alignof( PocketOS ), sizeof( PocketOS ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT );

    if ( !mem ) {
        ESP_LOGE( TAG, "PocketOS state allocation failed" );
        return;
    }

    auto* os = new ( mem )
        PocketOS( platform, hw::Provider{ hw::Version, &b, peripheral_call, peripheral_release } );

    if ( !os->init() ) {
        ESP_LOGE( TAG, "PocketOS native boot failed" );
        os->~PocketOS();
        heap_caps_free( mem );
        return;
    }

    ESP_LOGI( TAG, "PocketOS native ESP-IDF boot; no RAITH or Arduino" );

    // app_main runs on CPU0. A successful page flip already waited for
    // refresh, and SleepyCore applies its own frame budget. Do not pay a
    // second RTOS tick on top of it. Keep yielding on non-scanout loops and
    // periodically even during sustained rendering for lower-priority tasks.
    for ( ;; ) {
        const uint32_t before = b.flip_count, yields = b.yield_count;
        os->loop();

        if ( b.yield_count == yields && ( b.flip_count == before || ( b.flip_count % 16u ) == 0 ) ) {
            const uint32_t idle_start = us( nullptr );
            platform.delay_ms( platform.user, 1 );
            os->note_idle_us( us( nullptr ) - idle_start );
        }
    }
}
