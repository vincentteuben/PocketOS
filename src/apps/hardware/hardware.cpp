//
//  #   #  ###  ####  ####  #   #  ###  ####  #####
//  #   # #   # #   # #   # #   # #   # #   # #
//  ##### ##### ####  #   # # # # ##### ####  ####
//  #   # #   # #  #  #   # ## ## #   # #  #  #
//  #   # #   # #   # ####  #   # #   # #   # #####
//
//  PocketOS - hardware
//

// Includes
#include "apps/app_support.h"
#include "apps/hardware/runtime.h"
#if POCKET_OS_APP_HARDWARE
// Native device workstation. Only the optional Core service is visible here.
// No ESP-IDF or board headers. All operations are explicit user gestures.
namespace hardware_app {
using pocketos_app::STD0;
using pocketos_app::STD1;
namespace hw = pocketos_peripheral;
using hw::Op;
using hw::Status;

enum Page {
    Overview,
    Audio,
    Camera,
    Wifi,
    Bluetooth,
    Usb,
    Serial,
    Grove,
    Clock,
    Power,
    Storage,
    Expansion,
    Count
};

const char* const names[] = { "HARDWARE", "PCM AUDIO", "CAMERA", "WI-FI", "BLUETOOTH", "USB HOST", "RS485",
    "GROVE I2C", "RTC", "POWER / PPA", "STORAGE", "M5-BUS" };
constexpr size_t ClipFrames = 8192;

struct State {
    int page = 0, ap = 0, peer = 0, characteristic = 0, clock_field = 0, grove_address = 0x40, keyboard = 0;
    bool gatt = false;
    hw::Status status = Status::NotReady;
    hw::Snapshot s{};
    hw::Clock time{ 2026, 1, 1, 12, 0, 0 };
    hw::DailyAlarm alarm{};
    hw::WifiCredentials wifi{};
    hw::WifiList aps{};
    hw::BleList peers{};
    hw::GattList characteristics{};
    hw::Bytes bytes{};
    hw::HidReport hid{};
    hw::PpaBenchmark bench{};
    hw::CameraFrame frame{};
    hw::CameraPhoto photo{};
    hw::Notification notification{};
    int expansion_pin = 0;
    hw::Switch pin_level{};
    size_t recorded = 0, played = 0;
    bool recording = false, playing = false, camera = false, shift = false;
    char serial[129] = "POCKETOS";
    char grove_hex[65] = "";
    char notice[40] = "";
    // Reused for the PCM WAV or RGB PPM export. No allocation or unbounded file.
    alignas( 4 ) uint8_t scratch[44 + ClipFrames * 4 > 32 + hw::CameraWidth* hw::CameraHeight * 3
            ? 44 + ClipFrames * 4
            : 32 + hw::CameraWidth* hw::CameraHeight * 3] = {};
};

static State d;

static hw::Result call( PocketOSAppContext& c, const hw::Request& r ) {
    auto res = c.peripheral( r );
    d.status = res.status;
    return res;
}

static bool action( PocketOSAppContext& c, Op op ) {
    return call( c, hw::action( op ) ).status == Status::Ok;
}

template <class T> static bool get( PocketOSAppContext& c, Op op, T& o ) {
    return call( c, hw::read( op, o ) ).status == Status::Ok;
}

template <class T> static bool put( PocketOSAppContext& c, Op op, const T& o ) {
    return call( c, hw::write( op, o ) ).status == Status::Ok;
}

static void stop( PocketOSAppContext& c ) {
    if ( d.recording || d.playing ) action( c, Op::PcmStop );
    if ( d.camera ) action( c, Op::CameraStop );
    d.recording = d.playing = d.camera = false;
    d.keyboard = 0;
    memset( d.wifi.password, 0, sizeof( d.wifi.password ) );
    d.frame.sequence = 0;
    memset( d.frame.pixels, 0, sizeof( d.frame.pixels ) );
    d.photo = {};
}

static void init( PocketOSAppContext& c ) {
    // Clearing large static state in place avoids a big temporary on the MCU stack.
    d.page = Overview;
    d.ap = d.peer = d.characteristic = 0;
    d.gatt = false;
    d.recorded = d.played = 0;
    d.camera = d.recording = d.playing = false;
    d.keyboard = 0;
    d.aps = {};
    d.peers = {};
    d.wifi = {};
    d.notice[0] = 0;
    get( c, Op::Snapshot, d.s );
}

static void exit( PocketOSAppContext& c ) {
    stop( c );
    if ( d.s.busy & hw::Ble ) action( c, Op::BleStop );
    memset( d.scratch, 0, sizeof( d.scratch ) );
    d.recorded = 0;
}

static void change( PocketOSAppContext& c, int p ) {
    stop( c );

    if ( d.page == Bluetooth ) {
        action( c, Op::BleStop );
        action( c, Op::BleDisconnect );
        d.gatt = false;
    }

    d.page = ( p + Count ) % Count;
    d.notice[0] = 0;
    d.status = Status::Ok;

    if ( d.page == Clock ) {
        hw::Clock time{};
        if ( get( c, Op::ClockRead, time ) ) d.time = time;
    }
}

static void le16( uint8_t* p, uint16_t v ) {
    p[0] = uint8_t( v );
    p[1] = uint8_t( v >> 8 );
}

static void le32( uint8_t* p, uint32_t v ) {
    le16( p, uint16_t( v ) );
    le16( p + 2, uint16_t( v >> 16 ) );
}

static void wav_header() {
    const uint32_t bytes = uint32_t( d.recorded * 4 );
    auto* p = d.scratch;

    memcpy( p, "RIFF", 4 );
    le32( p + 4, 36 + bytes );
    memcpy( p + 8, "WAVEfmt ", 8 );
    le32( p + 16, 16 );
    le16( p + 20, 1 );
    le16( p + 22, 2 );
    le32( p + 24, hw::PcmRate );
    le32( p + 28, hw::PcmRate * 4 );
    le16( p + 32, 4 );
    le16( p + 34, 16 );
    memcpy( p + 36, "data", 4 );
    le32( p + 40, bytes );
}

static void audio_tick( PocketOSAppContext& c ) {
    if ( d.recording ) {
        for ( int i = 0; i < 8 && d.recorded < ClipFrames; ++i ) {
            hw::PcmBlock block{};
            const auto r = c.peripheral( hw::read( Op::PcmRead, block ) );

            if ( r.status == Status::Busy ) break;

            if ( r.status != Status::Ok || !block.frames || block.frames > hw::PcmFrames ) {
                d.status = r.status == Status::Ok ? Status::IoError : r.status;
                d.recording = false;
                action( c, Op::PcmStop );
                snprintf( d.notice, sizeof( d.notice ), "Capture failed" );
                break;
            }

            const size_t n = block.frames > ClipFrames - d.recorded ? ClipFrames - d.recorded : block.frames;

            for ( size_t j = 0; j < n * 2; ++j )
                le16( d.scratch + 44 + d.recorded * 4 + j * 2, uint16_t( block.samples[j] ) );

            d.recorded += n;
        }
        if ( d.recorded == ClipFrames ) {
            d.recording = false;
            action( c, Op::PcmStop );
            wav_header();
            snprintf( d.notice, sizeof( d.notice ), "PCM captured" );
        }
    }
    if ( d.playing ) {
        for ( int i = 0; i < 4 && d.played < d.recorded; ++i ) {
            hw::PcmBlock block{};
            block.frames =
                uint16_t( d.recorded - d.played > hw::PcmFrames ? hw::PcmFrames : d.recorded - d.played );

            for ( size_t j = 0; j < size_t( block.frames ) * 2; ++j ) {
                const auto* p = d.scratch + 44 + d.played * 4 + j * 2;
                block.samples[j] = int16_t( uint16_t( p[0] ) | uint16_t( p[1] ) << 8 );
            }

            const auto r = c.peripheral( hw::write( Op::PcmWrite, block ) );
            if ( r.status == Status::Busy ) break;

            if ( r.status != Status::Ok ) {
                d.status = r.status;
                d.playing = false;
                break;
            }

            d.played += block.frames;
        }
        if ( d.played == d.recorded ) {
            d.playing = false;
            snprintf( d.notice, sizeof( d.notice ), "PCM queued" );
        }
    }
}

static int ybase() {
    return 94;
}

static int row_height( PocketOSAppContext& c ) {
    return c.height() > 650 ? 64 : 44;
}

static int rw( PocketOSAppContext& c ) {
    return c.width() - 24;
}

static void line( PocketOSAppContext& c, int row, const char* text ) {
    c.text( 14, ybase() + row * row_height( c ) + 7, PocketOSTextSize::Small, c.theme_color( STD1 ), text );
}

static void button( PocketOSAppContext& c, int row, const char* left, const char* right = nullptr ) {
    int h = row_height( c ) - 4, y = ybase() + row * row_height( c ), w = rw( c );
    if ( right ) {
        c.gui_button( 12, y, ( w - 8 ) / 2, h, left );
        c.gui_button( 12 + ( w + 8 ) / 2, y, ( w - 8 ) / 2, h, right );
    } else
        c.gui_button( 12, y, w, h, left );
}

static void status_line( PocketOSAppContext& c, const char* extra = nullptr ) {
    char text[80];
    snprintf(
        text, sizeof( text ), "%s%s%s", hw::status_name( d.status ), extra ? "  " : "", extra ? extra : "" );
    c.text( 14, c.height() - 76, PocketOSTextSize::Small, c.theme_color( STD0 ), text );
}

static const char* known( int v ) {
    return v < 0 ? "unknown" : v ? "high" : "low";
}

static void save_photo( PocketOSAppContext& c ) {
    if ( !d.frame.sequence ) {
        d.status = Status::NotReady;
        return;
    }

    const int n = snprintf( reinterpret_cast<char*>( d.scratch ), 32, "P6\n%u %u\n255\n",
        unsigned( hw::CameraWidth ), unsigned( hw::CameraHeight ) );
    if ( n <= 0 || n >= 32 ) return;

    for ( size_t i = 0; i < hw::CameraWidth * hw::CameraHeight; ++i ) {
        uint16_t p = d.frame.pixels[i];
        d.scratch[n + 3 * i] = uint8_t( ( ( p >> 11 ) & 31 ) * 255 / 31 );
        d.scratch[n + 3 * i + 1] = uint8_t( ( ( p >> 5 ) & 63 ) * 255 / 63 );
        d.scratch[n + 3 * i + 2] = uint8_t( ( p & 31 ) * 255 / 31 );
    }

    d.recorded = 0;
    d.status =
        c.write_file( "/rc4/camera.ppm", d.scratch, size_t( n ) + hw::CameraWidth * hw::CameraHeight * 3 )
        ? Status::Ok
        : Status::IoError;
}

static char* edit_buffer( size_t& cap ) {
    if ( d.keyboard == 1 ) {
        cap = sizeof( d.wifi.ssid );
        return d.wifi.ssid;
    }

    if ( d.keyboard == 2 ) {
        cap = sizeof( d.wifi.password );
        return d.wifi.password;
    }

    if ( d.keyboard == 3 ) {
        cap = sizeof( d.serial );
        return d.serial;
    }

    cap = sizeof( d.grove_hex );
    return d.grove_hex;
}

static const char* keyboard_chars() {
    return d.shift ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()-+=_.:/? "
                   : "abcdefghijklmnopqrstuvwxyz0123456789-_.:/@+ ";
}

static void keyboard_draw( PocketOSAppContext& c ) {
    size_t cap;
    const char* p = edit_buffer( cap );

    (void)cap;

    char masked[65] = {};

    if ( d.keyboard == 2 ) {
        for ( size_t i = 0; i < strlen( p ) && i < 64; ++i )
            masked[i] = '*';
        p = masked;
    }

    char value[47];
    const size_t n = strlen( p );

    snprintf( value, sizeof( value ), "%.45s", p + ( n > 45 ? n - 45 : 0 ) );
    line( c, 0, value );

    int w = ( c.width() - 24 ) / 8, h = ( c.height() - 230 ) / 6;
    if ( h < 22 ) h = 22;
    if ( h > 60 ) h = 60;

    const char* keys = keyboard_chars();

    for ( int i = 0; keys[i] && i < 48; ++i ) {
        char k[] = { keys[i], 0 };
        c.gui_button( 12 + ( i % 8 ) * w, 138 + ( i / 8 ) * h, w - 2, h - 2, k );
    }

    c.gui_button( 12, c.height() - 106, ( c.width() - 28 ) / 3, 40, "SHIFT" );
    c.gui_button( 12 + ( c.width() - 28 ) / 3, c.height() - 106, ( c.width() - 28 ) / 3, 40, "DEL" );
    c.gui_button( 12 + 2 * ( ( c.width() - 28 ) / 3 ), c.height() - 106, ( c.width() - 28 ) / 3, 40, "DONE" );
}

static constexpr uint8_t pin_choices[] = { 2, 3, 4, 16, 35, 45, 47, 48, 51 };

static void draw( PocketOSAppContext& c ) {
    auto r = c.peripheral( hw::read( Op::Snapshot, d.s ) );
    if ( r.status != Status::Ok ) d.status = r.status;
    if ( d.page == Audio ) audio_tick( c );

    if ( d.page == Camera && d.camera ) {
        c.peripheral( hw::read( Op::CameraPhotoInfo, d.photo ) );
        auto result = c.peripheral( hw::read( Op::CameraRead, d.frame ) );
        if ( result.status != Status::Ok && result.status != Status::Busy ) d.status = result.status;
    }

    if ( d.page == Wifi ) {
        hw::WifiList tmp{};
        if ( c.peripheral( hw::read( Op::WifiList, tmp ) ).status == Status::Ok ) d.aps = tmp;
    }

    if ( d.page == Bluetooth ) {
        hw::BleList tmp{};
        if ( c.peripheral( hw::read( Op::BleList, tmp ) ).status == Status::Ok ) d.peers = tmp;

        if ( d.gatt ) {
            hw::GattList l{};
            if ( c.peripheral( hw::read( Op::BleGattList, l ) ).status == Status::Ok ) d.characteristics = l;

            hw::Bytes v{};
            if ( c.peripheral( hw::read( Op::BleGattValue, v ) ).status == Status::Ok ) d.bytes = v;

            hw::Notification n{};
            if ( c.peripheral( hw::read( Op::BleNotification, n ) ).status == Status::Ok ) d.notification = n;
        }
    }

    if ( d.page == Serial && d.s.ready & hw::Rs485 ) {
        hw::Bytes v{};
        if ( c.peripheral( hw::read( Op::RsRead, v ) ).status == Status::Ok && v.count ) d.bytes = v;
    }

    if ( d.page == Usb ) {
        hw::HidReport h{};
        if ( c.peripheral( hw::read( Op::UsbRead, h ) ).status == Status::Ok ) d.hid = h;
    }

    c.gui_page( names[d.page], "NATIVE DEVICE SERVICE" );

    if ( d.keyboard ) {
        keyboard_draw( c );
        return;
    }

    char t[96];

    switch ( d.page ) {
    case Overview:
        snprintf( t, sizeof( t ), "Available %08lX", (unsigned long)d.s.available );
        line( c, 0, t );
        snprintf( t, sizeof( t ), "Ready     %08lX", (unsigned long)d.s.ready );
        line( c, 1, t );
        button( c, 2, "AUDIO", "CAMERA" );
        button( c, 3, "WI-FI", "BLE" );
        button( c, 4, "USB", "RS485" );
        button( c, 5, "GROVE", "RTC" );
        button( c, 6, "POWER", "STORAGE" );
        button( c, 7, "M5-BUS" );
        break;
    case Audio:
        snprintf( t, sizeof( t ), "PCM: %u frames / %u Hz", (unsigned)d.recorded, (unsigned)hw::PcmRate );
        line( c, 0, t );
        snprintf( t, sizeof( t ), "MIC peak %d", int( d.s.mic_peak ) );
        line( c, 1, t );
        button( c, 2, d.recording ? "STOP" : "RECORD 0.5s", "PLAY" );
        button( c, 3, "SAVE WAV", "TONE" );
        button( c, 4, "STOP PCM" );
        break;
    case Camera: {
        button( c, 0, d.camera ? "STOP" : "START", "SAVE THUMB" );
        button( c, 1, "SAVE FULL PHOTO" );

        if ( d.photo.state == 2 ) {
            snprintf( t, sizeof( t ), "%ux%u %s", unsigned( d.photo.width ), unsigned( d.photo.height ),
                d.photo.path );
            line( c, 2, t );
        } else if ( d.photo.state == 1 )
            line( c, 2, "Saving full frame..." );
        else if ( d.photo.state == 3 )
            line( c, 2, "Full frame save failed" );

        if ( d.camera && d.frame.sequence ) {
            PocketOSSurface surface{ PocketOSSurfaceFormat::RGB565, uint16_t( hw::CameraWidth ),
                uint16_t( hw::CameraHeight ), sizeof( d.frame.pixels ), d.frame.pixels };
            PocketOSImage image{ PocketOSImageType::RGB565, &surface };
            int w = rw( c ), h = w * 3 / 4;
            int max = c.height() - ybase() - 3 * row_height( c ) - 145;

            if ( h > max ) {
                h = max;
                w = h * 4 / 3;
            }

            if ( w > 0 && h > 0 )
                c.draw_image_scaled( image, ( c.width() - w ) / 2, ybase() + 3 * row_height( c ), w, h );
        } else
            line( c, 3, "No captured frame" );

        break;
    }
    case Wifi: {
        snprintf( t, sizeof( t ), "Link: %s %s", d.s.wifi_online == 1 ? "online" : "offline", d.s.ip );
        line( c, 0, t );
        if ( d.ap >= d.aps.count ) d.ap = 0;
        snprintf( t, sizeof( t ), "AP %d/%d: %.32s", d.aps.count ? d.ap + 1 : 0, d.aps.count,
            d.aps.count ? d.aps.entries[d.ap].ssid : "-" );
        line( c, 1, t );
        button( c, 2, "SCAN", "NEXT AP" );
        button( c, 3, "SSID", "PASSWORD" );
        button( c, 4, "JOIN", "LEAVE" );
        snprintf( t, sizeof( t ), "SSID: %.32s", d.wifi.ssid );
        line( c, 5, t );
        break;
    }
    case Bluetooth:
        if ( !d.gatt ) {
            button( c, 0, "SCAN 5s", "STOP" );
            if ( d.peer >= d.peers.count ) d.peer = 0;

            if ( d.peers.count ) {
                auto& p = d.peers.entries[d.peer];
                snprintf( t, sizeof( t ), "%d/%d %02X:%02X:%02X:%02X:%02X:%02X %d", d.peer + 1, d.peers.count,
                    p.address[5], p.address[4], p.address[3], p.address[2], p.address[1], p.address[0],
                    p.rssi );
                line( c, 1, t );
                line( c, 2, p.name );
            }

            button( c, 3, "NEXT PEER", "CONNECT" );
            button( c, 4, "GATT", "DISCONNECT" );
        } else {
            button( c, 0, "DISCOVER", "SCAN PAGE" );
            if ( d.characteristic >= d.characteristics.count ) d.characteristic = 0;

            if ( d.characteristics.count ) {
                auto& v = d.characteristics.entries[d.characteristic];
                snprintf( t, sizeof( t ), "%d/%d H=%04X %.36s", d.characteristic + 1, d.characteristics.count,
                    v.handle, v.uuid );
                line( c, 1, t );
            }

            button( c, 2, "NEXT CHAR", "READ" );
            button( c, 3, "EDIT HEX", "WRITE" );
            snprintf( t, sizeof( t ), "RX %u: %02X %02X %02X %02X", d.bytes.count, d.bytes.data[0],
                d.bytes.data[1], d.bytes.data[2], d.bytes.data[3] );
            line( c, 4, t );
            button( c, 5, "PAIR", "DISCONNECT" );
            snprintf( t, sizeof( t ), "NOTIFY H=%04X N=%u", d.notification.handle, d.notification.count );
            line( c, 6, t );
            button( c, 7, "CCCD HEX", "SUBSCRIBE" );
        }
        break;
    case Usb:
        snprintf( t, sizeof( t ), "HID reports: %lu", (unsigned long)d.s.hid_reports );
        line( c, 0, t );
        snprintf( t, sizeof( t ), "Disk: %lu MiB", (unsigned long)d.s.usb_mib );
        line( c, 1, t );
        snprintf( t, sizeof( t ), "Report kind %u bytes %u", d.hid.kind, d.hid.count );
        line( c, 2, t );
        snprintf( t, sizeof( t ), "%02X %02X %02X %02X", d.hid.data[0], d.hid.data[1], d.hid.data[2],
            d.hid.data[3] );
        line( c, 3, t );
        button( c, 4, "USB FILE TEST" );
        line( c, 5, "Keyboard -> REPL; mouse -> touch" );
        break;
    case Serial:
        snprintf( t, sizeof( t ), "RX %lu / TX %lu", (unsigned long)d.s.rs_rx, (unsigned long)d.s.rs_tx );
        line( c, 0, t );
        snprintf( t, sizeof( t ), "RX %u: %02X %02X %02X", d.bytes.count, d.bytes.data[0], d.bytes.data[1],
            d.bytes.data[2] );
        line( c, 1, t );
        button( c, 2, "EDIT TX", "SEND" );
        line( c, 3, d.serial );
        line( c, 4, "115200 8N1 / half duplex" );
        break;
    case Grove:
        snprintf( t, sizeof( t ), "I2C address 0x%02X", d.grove_address );
        line( c, 0, t );
        button( c, 1, "ADDR -", "ADDR +" );
        button( c, 2, "PROBE", "READ 4" );
        button( c, 3, "EDIT HEX", "WRITE" );
        snprintf( t, sizeof( t ), "RX %u: %02X %02X %02X %02X", d.bytes.count, d.bytes.data[0],
            d.bytes.data[1], d.bytes.data[2], d.bytes.data[3] );
        line( c, 4, t );
        break;
    case Clock: {
        snprintf( t, sizeof( t ), "%04u-%02u-%02u %02u:%02u:%02u", d.time.year, d.time.month, d.time.day,
            d.time.hour, d.time.minute, d.time.second );
        line( c, 0, t );

        const char* fields[] = { "YEAR", "MONTH", "DAY", "HOUR", "MINUTE", "SECOND" };
        line( c, 1, fields[d.clock_field] );
        button( c, 2, "FIELD", "READ" );
        button( c, 3, "-", "+" );
        button( c, 4, "SET RTC" );
        snprintf( t, sizeof( t ), "DAILY ALARM %02u:%02u %s %s", d.alarm.hour, d.alarm.minute,
            d.alarm.enabled ? "ON" : "OFF", d.alarm.fired ? "FIRED" : "" );
        line( c, 5, t );
        button( c, 6, "READ ALARM", "CLEAR FLAG" );
        button( c, 7, "ALARM OFF", "ALARM AT HH:MM" );
        break;
    }
    case Power:
        snprintf( t, sizeof( t ), "%ld mV / %ld uV shunt", (long)d.s.battery_mv, (long)d.s.shunt_uv );
        line( c, 0, t );
        snprintf(
            t, sizeof( t ), "Charge pin: %s / HP pin: %s", known( d.s.charge_pin ), known( d.s.headphones ) );
        line( c, 1, t );
        button( c, 2, "EXT 5V OFF", "EXT 5V ON" );
        button( c, 3, "CHARGE OFF", "CHARGE ON" );
        button( c, 4, "ANT INT", "ANT EXT" );
        button( c, 5, "PPA RESULT" );
        snprintf( t, sizeof( t ), "Rotate %lu/%lu us FILL:%s BLIT:%s", (unsigned long)d.bench.software_us,
            (unsigned long)d.bench.accelerated_us, d.bench.fill_verified ? "OK" : "-",
            d.bench.blit_verified ? "OK" : "-" );
        line( c, 6, t );
        break;
    case Storage:
        snprintf( t, sizeof( t ), "SD %lu MiB / USB %lu MiB", (unsigned long)d.s.sd_mib,
            (unsigned long)d.s.usb_mib );
        line( c, 0, t );
        button( c, 1, "SD FILE TEST", "REMOUNT SD" );
        button( c, 2, "USB FILE TEST" );
        line( c, 3, "Test writes only /rc4/probe.bin" );
        break;
    case Expansion:
        snprintf(
            t, sizeof( t ), "GPIO %u / last level %u", pin_choices[d.expansion_pin], d.pin_level.enabled );
        line( c, 0, t );
        button( c, 1, "NEXT PIN", "READ" );
        button( c, 2, "LOW", "HIGH" );
        button( c, 3, "SPI 4B", "UART RX" );
        button( c, 4, "EDIT UART", "UART TX" );
        snprintf( t, sizeof( t ), "RX %u: %02X %02X %02X %02X", d.bytes.count, d.bytes.data[0],
            d.bytes.data[1], d.bytes.data[2], d.bytes.data[3] );
        line( c, 5, t );
        line( c, 6, "SPI CS=G16, 1MHz; UART 115200" );
        break;
    default:
        break;
    }

    status_line( c, d.notice[0] ? d.notice : nullptr );
    c.gui_button( 12, c.height() - 47, ( c.width() - 32 ) / 2, 42, "PREVIOUS" );
    c.gui_button( 20 + ( c.width() - 32 ) / 2, c.height() - 47, ( c.width() - 32 ) / 2, 42, "NEXT" );
}

static void file_test( PocketOSAppContext& c, bool usb ) {
    uint8_t data[64], out[64];

    for ( unsigned i = 0; i < sizeof( data ); ++i )
        data[i] = uint8_t( i * 13 + 1 );

    const char* path = usb ? "/usb/rc4/probe.bin" : "/rc4/probe.bin";
    size_t got = 0;
    const bool ok = c.write_file( path, data, sizeof( data ) ) &&
        c.read_file( path, out, sizeof( out ), got ) && got == sizeof( out ) &&
        !memcmp( data, out, sizeof( out ) );

    d.status = ok ? Status::Ok : Status::IoError;
    snprintf( d.notice, sizeof( d.notice ), "%s readback %s", usb ? "USB" : "SD", ok ? "PASS" : "FAIL" );
}

static int hexval( char ch ) {
    return ch >= '0' && ch <= '9' ? ch - '0'
        : ch >= 'a' && ch <= 'f'  ? ch - 'a' + 10
        : ch >= 'A' && ch <= 'F'  ? ch - 'A' + 10
                                  : -1;
}

static void grove_call( PocketOSAppContext& c, int mode ) {
    hw::GroveTransfer g{};
    g.address = uint8_t( d.grove_address );
    if ( mode == 1 ) g.read_size = 4;

    if ( mode == 2 ) {
        size_t n = strlen( d.grove_hex );

        if ( !n || n % 2 || n > 64 ) {
            d.status = Status::Invalid;
            return;
        }

        g.write_size = uint8_t( n / 2 );

        for ( size_t i = 0; i < n; i += 2 ) {
            int a = hexval( d.grove_hex[i] ), b = hexval( d.grove_hex[i + 1] );

            if ( a < 0 || b < 0 ) {
                d.status = Status::Invalid;
                return;
            }

            g.data[i / 2] = uint8_t( a * 16 + b );
        }
    }

    call( c, hw::transfer( Op::GroveTransfer, g, d.bytes ) );
}

static void clock_adjust( int delta ) {
    auto& t = d.time;
    auto wrap = [&]( int v, int lo, int hi ) {
        v += delta;
        return v < lo ? hi : v > hi ? lo : v;
    };

    switch ( d.clock_field ) {
    case 0:
        t.year = uint16_t( wrap( t.year, 2000, 2099 ) );
        break;
    case 1:
        t.month = uint8_t( wrap( t.month, 1, 12 ) );
        break;
    case 2:
        t.day = uint8_t( wrap( t.day, 1, hw::days( t.year, t.month ) ) );
        break;
    case 3:
        t.hour = uint8_t( wrap( t.hour, 0, 23 ) );
        break;
    case 4:
        t.minute = uint8_t( wrap( t.minute, 0, 59 ) );
        break;
    case 5:
        t.second = uint8_t( wrap( t.second, 0, 59 ) );
        break;
    }

    if ( t.day > hw::days( t.year, t.month ) ) t.day = uint8_t( hw::days( t.year, t.month ) );
}

static bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap ) return false;

    const bool right = e.x >= c.width() / 2;

    if ( d.keyboard ) {
        size_t cap;
        char* p = edit_buffer( cap );
        size_t n = strlen( p );

        if ( e.y >= c.height() - 106 ) {
            int third = ( c.width() - 28 ) / 3;
            int col = ( e.x - 12 ) / third;

            if ( col == 0 )
                d.shift = !d.shift;
            else if ( col == 1 ) {
                if ( n ) p[n - 1] = 0;
            } else
                d.keyboard = 0;
        } else if ( e.y >= 138 ) {
            int w = ( c.width() - 24 ) / 8, h = ( c.height() - 230 ) / 6;
            if ( h < 22 ) h = 22;
            if ( h > 60 ) h = 60;

            int col = ( e.x - 12 ) / w, row = ( e.y - 138 ) / h, index = row * 8 + col;
            const char* keys = keyboard_chars();

            if ( col >= 0 && col < 8 && row >= 0 && row < 6 && index < int( strlen( keys ) ) &&
                n + 1 < cap ) {
                p[n++] = keys[index];
                p[n] = 0;
            }
        }

        c.invalidate();
        return true;
    }

    if ( e.y >= c.height() - 47 ) {
        change( c, d.page + ( right ? 1 : -1 ) );
        c.invalidate();
        return true;
    }

    if ( e.y < ybase() ) return false;

    const int row = ( e.y - ybase() ) / row_height( c );

    switch ( d.page ) {
    case Overview:
        if ( row >= 2 && row <= 6 )
            change( c, 1 + ( row - 2 ) * 2 + ( right ? 1 : 0 ) );
        else if ( row == 7 )
            change( c, Expansion );
        break;
    case Audio:
        if ( row == 2 && !right ) {
            if ( d.recording ) {
                d.recording = false;
                action( c, Op::PcmStop );
                wav_header();
            } else {
                d.recorded = d.played = 0;
                d.playing = false;
                d.recording = action( c, Op::PcmStart );
            }
        }
        if ( row == 2 && right && !d.recording && d.recorded ) {
            d.playing = true;
            d.played = 0;
        }
        if ( row == 3 && !right && !d.recording && d.recorded ) {
            wav_header();
            d.status = c.write_file( "/rc4/clip.wav", d.scratch, 44 + d.recorded * 4 ) ? Status::Ok
                                                                                       : Status::IoError;
        }
        if ( row == 3 && right ) c.beep( 440, 250 );
        if ( row == 4 ) {
            d.playing = d.recording = false;
            action( c, Op::PcmStop );
        }
        break;
    case Camera:
        if ( row == 0 ) {
            if ( right )
                save_photo( c );
            else if ( d.camera ) {
                action( c, Op::CameraStop );
                d.camera = false;
            } else
                d.camera = action( c, Op::CameraStart );
        } else if ( row == 1 )
            action( c, Op::CameraCapture );
        break;
    case Wifi:
        if ( row == 2 ) {
            if ( !right )
                action( c, Op::WifiScan );
            else if ( d.aps.count ) {
                d.ap = ( d.ap + 1 ) % d.aps.count;
                snprintf( d.wifi.ssid, sizeof( d.wifi.ssid ), "%s", d.aps.entries[d.ap].ssid );
            }
        }
        if ( row == 3 ) {
            d.keyboard = right ? 2 : 1;
        }
        if ( row == 4 ) {
            if ( right )
                action( c, Op::WifiLeave );
            else {
                if ( !d.wifi.ssid[0] && d.aps.count )
                    snprintf( d.wifi.ssid, sizeof( d.wifi.ssid ), "%s", d.aps.entries[d.ap].ssid );

                put( c, Op::WifiJoin, d.wifi );
                memset( d.wifi.password, 0, sizeof( d.wifi.password ) );
            }
        }
        break;
    case Bluetooth:
        if ( !d.gatt ) {
            if ( row == 0 ) action( c, right ? Op::BleStop : Op::BleScan );

            if ( row == 3 && d.peers.count ) {
                if ( right )
                    put( c, Op::BleConnect, d.peers.entries[d.peer] );
                else
                    d.peer = ( d.peer + 1 ) % d.peers.count;
            }

            if ( row == 4 ) {
                if ( right )
                    action( c, Op::BleDisconnect );
                else
                    d.gatt = true;
            }
        } else {
            if ( row == 0 ) {
                if ( right )
                    d.gatt = false;
                else
                    action( c, Op::BleDiscover );
            }

            if ( row == 2 && d.characteristics.count ) {
                if ( right ) {
                    hw::GattHandle h{ d.characteristics.entries[d.characteristic].handle };
                    put( c, Op::BleGattRead, h );
                } else
                    d.characteristic = ( d.characteristic + 1 ) % d.characteristics.count;
            }

            if ( row == 3 ) {
                if ( !right )
                    d.keyboard = 4;
                else if ( d.characteristics.count ) {
                    hw::GattWrite w{};
                    w.handle = d.characteristics.entries[d.characteristic].handle;

                    size_t n = strlen( d.grove_hex );
                    bool ok = n && n % 2 == 0 && n <= sizeof( w.bytes ) * 2;

                    for ( size_t i = 0; ok && i < n; i += 2 ) {
                        int a = hexval( d.grove_hex[i] ), b = hexval( d.grove_hex[i + 1] );
                        if ( a < 0 || b < 0 )
                            ok = false;
                        else
                            w.bytes[w.count++] = uint8_t( a * 16 + b );
                    }

                    if ( ok )
                        put( c, Op::BleGattWrite, w );
                    else
                        d.status = Status::Invalid;
                }
            }

            if ( row == 5 ) action( c, right ? Op::BleDisconnect : Op::BleSecure );

            if ( row == 7 ) {
                if ( !right ) {
                    d.keyboard = 4;
                    d.grove_hex[0] = 0;
                } else {
                    // Explicit CCCD handle (hex), never assume value handle+1.
                    size_t n = strlen( d.grove_hex );
                    uint16_t handle = 0;
                    bool ok = n > 0 && n <= 4;

                    for ( size_t i = 0; ok && i < n; ++i ) {
                        int v = hexval( d.grove_hex[i] );
                        if ( v < 0 )
                            ok = false;
                        else
                            handle = uint16_t( handle * 16 + v );
                    }

                    if ( ok && handle ) {
                        hw::GattWrite w{};
                        w.handle = handle;
                        w.count = 2;
                        w.bytes[0] = 1;
                        put( c, Op::BleGattWrite, w );
                    } else
                        d.status = Status::Invalid;
                }
            }
        }
        break;
    case Usb:
        if ( row == 4 ) file_test( c, true );
        break;
    case Serial:
        if ( row == 2 ) {
            if ( !right )
                d.keyboard = 3;
            else {
                hw::Bytes out{};
                out.count = uint16_t( strlen( d.serial ) );
                memcpy( out.data, d.serial, out.count );
                put( c, Op::RsWrite, out );
            }
        }
        break;
    case Grove:
        if ( row == 1 )
            d.grove_address = right ? ( d.grove_address >= 0x77 ? 0x08 : d.grove_address + 1 )
                                    : ( d.grove_address <= 0x08 ? 0x77 : d.grove_address - 1 );
        if ( row == 2 ) grove_call( c, right ? 1 : 0 );
        if ( row == 3 ) {
            if ( right )
                grove_call( c, 2 );
            else
                d.keyboard = 4;
        }
        break;
    case Clock:
        if ( row == 2 ) {
            if ( right )
                get( c, Op::ClockRead, d.time );
            else
                d.clock_field = ( d.clock_field + 1 ) % 6;
        }
        if ( row == 3 ) clock_adjust( right ? 1 : -1 );
        if ( row == 4 ) put( c, Op::ClockSet, d.time );
        if ( row == 6 ) {
            if ( right ) action( c, Op::RtcAlarmClear );
            get( c, Op::RtcAlarmRead, d.alarm );
        }
        if ( row == 7 ) {
            hw::DailyAlarm a{ d.time.hour, d.time.minute, uint8_t( right ), 0 };
            if ( put( c, Op::RtcAlarmSet, a ) ) get( c, Op::RtcAlarmRead, d.alarm );
        }
        break;
    case Power: {
        hw::Switch value{ uint8_t( right ) };
        if ( row == 2 ) put( c, Op::ExpansionPower, value );
        if ( row == 3 ) put( c, Op::ChargeEnable, value );
        if ( row == 4 ) put( c, Op::AntennaSelect, value );
        if ( row == 5 ) get( c, Op::PpaBenchmark, d.bench );
        break;
    }
    case Storage:
        if ( row == 1 ) {
            if ( right )
                action( c, Op::SdRemount );
            else
                file_test( c, false );
        }
        if ( row == 2 ) file_test( c, true );
        break;
    case Expansion: {
        hw::ExpansionPin pin{ pin_choices[d.expansion_pin], uint8_t( right ) };

        if ( row == 1 ) {
            if ( right ) {
                pin.level = 0;
                call( c, hw::transfer( Op::ExpansionPinRead, pin, d.pin_level ) );
            } else
                d.expansion_pin = ( d.expansion_pin + 1 ) % int( sizeof( pin_choices ) );
        }

        if ( row == 2 ) put( c, Op::ExpansionPinWrite, pin );

        if ( row == 3 ) {
            if ( right )
                get( c, Op::ExpansionUartRead, d.bytes );
            else {
                hw::SpiTransfer s{};
                s.count = 4;
                s.bytes[0] = 0x55;
                s.bytes[1] = 0xaa;
                s.bytes[2] = 0x12;
                s.bytes[3] = 0x34;
                call( c, hw::transfer( Op::ExpansionSpiTransfer, s, d.bytes ) );
            }
        }

        if ( row == 4 ) {
            if ( !right )
                d.keyboard = 3;
            else {
                hw::Bytes out{};
                out.count = uint16_t( strlen( d.serial ) );
                memcpy( out.data, d.serial, out.count );
                put( c, Op::ExpansionUartWrite, out );
            }
        }

        break;
    }
    default:
        break;
    }

    c.invalidate();
    return true;
}
}


PocketOSApp pocket_os_hardware_app() {
    return pocketos_app::make_descriptor( "HARDWARE", "Native hardware workstation",
        pocket_os_icon( PocketOSIcon::Sensors ), hardware_app::init, hardware_app::draw, hardware_app::exit,
        hardware_app::event, nullptr, 0, nullptr, 0, 0x04BF, false, false,
        PocketOSPermissionPeripherals | PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}
#endif
