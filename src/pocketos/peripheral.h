//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - peripheral
//

#pragma once
// Includes
#include <stddef.h>
#include <stdint.h>

// Optional native device service, version 1. No SDK types or borrowed buffers.
// All requests are synchronous and bounded; long operations return Busy and
// complete in platform workers. Caller owns buffers for the duration of invoke.
namespace pocketos_peripheral {
constexpr uint16_t Version = 1;

enum Feature : uint32_t {
    Rtc = 1u << 0,
    PcmOut = 1u << 1,
    PcmIn = 1u << 2,
    Camera = 1u << 3,
    Wifi = 1u << 4,
    Ble = 1u << 5,
    Rs485 = 1u << 6,
    UsbHid = 1u << 7,
    UsbDisk = 1u << 8,
    Grove = 1u << 9,
    Power = 1u << 10,
    Headphone = 1u << 11,
    Expansion = 1u << 12,
    Ppa = 1u << 13,
    Sd = 1u << 14,
    ExpansionGpio = 1u << 15,
    ExpansionSpi = 1u << 16,
    ExpansionUart = 1u << 17,
    CameraStill = 1u << 18,
    RtcAlarm = 1u << 19
};

enum class Status : uint8_t { Ok, Unsupported, Denied, Invalid, Busy, NotReady, IoError };

enum class Op : uint8_t {
    Snapshot,
    ClockRead,
    ClockSet,
    PcmStart,
    PcmStop,
    PcmRead,
    PcmWrite,
    CameraStart,
    CameraStop,
    CameraRead,
    WifiScan,
    WifiList,
    WifiJoin,
    WifiLeave,
    BleScan,
    BleList,
    BleStop,
    RsRead,
    RsWrite,
    UsbRead,
    GroveTransfer,
    ExpansionPower,
    ChargeEnable,
    AntennaSelect,
    SdRemount,
    PpaBenchmark,
    BleConnect,
    BleDisconnect,
    BleDiscover,
    BleGattList,
    BleGattRead,
    BleGattWrite,
    BleGattValue,
    ExpansionPinRead,
    ExpansionPinWrite,
    ExpansionSpiTransfer,
    ExpansionUartRead,
    ExpansionUartWrite,
    CameraCapture,
    CameraPhotoInfo,
    BleSecure,
    BleNotification,
    RtcAlarmRead,
    RtcAlarmSet,
    RtcAlarmClear
};

struct Snapshot {
    uint32_t available = 0, ready = 0, busy = 0; // implemented/configured, responsive, active
    uint32_t sd_mib = 0, usb_mib = 0, rs_rx = 0, rs_tx = 0, hid_reports = 0;
    int32_t battery_mv = -1, shunt_uv = 0, mic_peak = -1;
    int8_t headphones = -1, charge_pin = -1, charge_enabled = -1, expansion_enabled = -1;
    int8_t wifi_online = -1, antenna_external = -1, shared_mode = 0, battery_soc = -1, ble_connected = -1;
    char ip[16] = {};
};

struct Clock {
    uint16_t year = 2000;
    uint8_t month = 1, day = 1, hour = 0, minute = 0, second = 0;
};

constexpr size_t PcmFrames = 256;
constexpr uint32_t PcmRate = 16000;

struct PcmBlock {
    uint16_t frames = 0;
    int16_t samples[PcmFrames * 2] = {};
};

constexpr size_t CameraWidth = 128, CameraHeight = 96;

struct CameraFrame {
    uint32_t sequence = 0;
    uint16_t pixels[CameraWidth * CameraHeight] = {};
};

struct WifiCredentials {
    char ssid[33] = {};
    char password[65] = {};
};

struct WifiAP {
    char ssid[33] = {};
    int8_t rssi = 0;
    uint8_t auth = 0;
};

struct WifiList {
    uint8_t count = 0;
    WifiAP entries[12] = {};
};

struct BlePeer {
    uint8_t address[6] = {};
    uint8_t address_type = 0;
    int8_t rssi = 0;
    char name[24] = {};
};

struct BleList {
    uint8_t count = 0;
    BlePeer entries[12] = {};
};

struct Bytes {
    uint16_t count = 0;
    uint8_t data[128] = {};
};

struct HidReport {
    uint8_t kind = 0, count = 0;
    uint8_t data[32] = {};
};

struct GroveTransfer {
    uint8_t address = 0, write_size = 0, read_size = 0;
    uint8_t data[32] = {};
};

struct GattCharacteristic {
    uint16_t handle = 0;
    uint8_t properties = 0;
    char uuid[37] = {};
};

struct GattList {
    uint8_t count = 0;
    GattCharacteristic entries[16] = {};
};

struct GattHandle {
    uint16_t handle = 0;
};

struct GattWrite {
    uint16_t handle = 0, count = 0;
    uint8_t bytes[128] = {};
};

struct Switch {
    uint8_t enabled = 0;
};

// Connector pin numbers are target-dependent. The backend maps only its
// documented, unclaimed expansion pins; never allow unrestricted SoC access.
struct ExpansionPin {
    uint8_t pin = 0, level = 0;
};

struct SpiTransfer {
    uint8_t count = 0;
    uint8_t bytes[64] = {};
};

struct CameraPhoto {
    uint16_t width = 0, height = 0;
    uint8_t state = 0; // 0 idle, 1 pending, 2 saved, 3 error
    char path[80] = {};
};

struct DailyAlarm {
    uint8_t hour = 0, minute = 0, enabled = 0, fired = 0;
};

struct Notification {
    uint16_t handle = 0, count = 0;
    uint8_t bytes[128] = {};
};

struct PpaBenchmark {
    uint32_t software_us = 0, accelerated_us = 0;
    uint8_t verified = 0;
    uint32_t fill_cpu_us = 0, fill_ppa_us = 0, blit_cpu_us = 0, blit_ppa_us = 0;
    uint8_t fill_verified = 0, blit_verified = 0;
};

struct Request {
    Op op;
    const void* input = nullptr;
    size_t input_size = 0;
    void* output = nullptr;
    size_t output_capacity = 0;
};

struct Result {
    Status status = Status::Unsupported;
    size_t bytes = 0;
};

struct Provider {
    uint16_t version = Version;
    void* user = nullptr;
    Result ( *invoke )( void*, const Request& ) = nullptr;
    // Called on app exit for exclusive inputs (mic recording, camera, BLE scan).
    void ( *release )( void* ) = nullptr;
};

constexpr bool leap( unsigned year ) {
    return year % 4 == 0 && ( year % 100 != 0 || year % 400 == 0 );
}

constexpr unsigned days( unsigned year, unsigned month ) {
    return month == 2                                           ? ( leap( year ) ? 29 : 28 )
        : month == 4 || month == 6 || month == 9 || month == 11 ? 30
                                                                : 31;
}

constexpr bool valid_clock( const Clock& c ) {
    return c.year >= 2000 && c.year <= 2099 && c.month >= 1 && c.month <= 12 && c.day >= 1 &&
        c.day <= days( c.year, c.month ) && c.hour < 24 && c.minute < 60 && c.second < 60;
}

inline const char* status_name( Status s ) {
    switch ( s ) {
    case Status::Ok:
        return "OK";
    case Status::Unsupported:
        return "UNSUPPORTED";
    case Status::Denied:
        return "DENIED";
    case Status::Invalid:
        return "INVALID";
    case Status::Busy:
        return "BUSY";
    case Status::NotReady:
        return "NOT READY";
    case Status::IoError:
        return "I/O ERROR";
    }
    return "INVALID";
}

template <class T> inline Request read( Op op, T& out ) {
    return { op, nullptr, 0, &out, sizeof( T ) };
}

template <class T> inline Request write( Op op, const T& in ) {
    return { op, &in, sizeof( T ), nullptr, 0 };
}

template <class T, class U> inline Request transfer( Op op, const T& in, U& out ) {
    return { op, &in, sizeof( T ), &out, sizeof( U ) };
}

inline Request action( Op op ) {
    return { op };
}

inline bool terminated( const char* p, size_t n ) {
    for ( size_t i = 0; i < n; ++i )
        if ( !p[i] ) return true;
    return false;
}

template <class T> inline T unpack( const void* ptr ) {
    T x{};
    const auto* p = static_cast<const unsigned char*>( ptr );
    auto* q = reinterpret_cast<unsigned char*>( &x );

    for ( size_t i = 0; i < sizeof( T ); ++i )
        q[i] = p[i];

    return x;
}

template <class T> inline Result output( const Request& r, const T& value ) {
    if ( !r.output || r.output_capacity != sizeof( T ) ) return { Status::Invalid, 0 };

    auto* p = static_cast<unsigned char*>( r.output );
    const auto* q = reinterpret_cast<const unsigned char*>( &value );

    for ( size_t i = 0; i < sizeof( T ); ++i )
        p[i] = q[i];

    return { Status::Ok, sizeof( T ) };
}

inline bool shape( const Request& r, size_t in, size_t out ) {
    return r.input_size == in && r.output_capacity == out && bool( r.input ) == bool( in ) &&
        bool( r.output ) == bool( out );
}

inline bool validate( const Request& r ) {
    switch ( r.op ) {
    case Op::Snapshot:
        return shape( r, 0, sizeof( Snapshot ) );
    case Op::ClockRead:
        return shape( r, 0, sizeof( Clock ) );
    case Op::ClockSet:
        return shape( r, sizeof( Clock ), 0 ) && valid_clock( unpack<Clock>( r.input ) );
    case Op::PcmStart:
    case Op::PcmStop:
    case Op::CameraStart:
    case Op::CameraStop:
    case Op::WifiScan:
    case Op::WifiLeave:
    case Op::BleScan:
    case Op::BleStop:
    case Op::SdRemount:
        return shape( r, 0, 0 );
    case Op::PcmRead:
        return shape( r, 0, sizeof( PcmBlock ) );
    case Op::PcmWrite:
        return shape( r, sizeof( PcmBlock ), 0 ) && unpack<PcmBlock>( r.input ).frames > 0 &&
            unpack<PcmBlock>( r.input ).frames <= PcmFrames;
    case Op::CameraRead:
        return shape( r, 0, sizeof( CameraFrame ) );
    case Op::WifiList:
        return shape( r, 0, sizeof( WifiList ) );
    case Op::WifiJoin: {
        if ( !shape( r, sizeof( WifiCredentials ), 0 ) ) return false;

        auto c = unpack<WifiCredentials>( r.input );
        return c.ssid[0] && terminated( c.ssid, sizeof( c.ssid ) ) &&
            terminated( c.password, sizeof( c.password ) );
    }
    case Op::BleList:
        return shape( r, 0, sizeof( BleList ) );
    case Op::RsRead:
        return shape( r, 0, sizeof( Bytes ) );
    case Op::RsWrite:
        return shape( r, sizeof( Bytes ), 0 ) && unpack<Bytes>( r.input ).count > 0 &&
            unpack<Bytes>( r.input ).count <= sizeof( Bytes::data );
    case Op::UsbRead:
        return shape( r, 0, sizeof( HidReport ) );
    case Op::GroveTransfer: {
        if ( !shape( r, sizeof( GroveTransfer ), sizeof( Bytes ) ) ) return false;

        auto g = unpack<GroveTransfer>( r.input );
        return g.address >= 0x08 && g.address <= 0x77 && g.write_size <= sizeof( g.data ) &&
            g.read_size <= sizeof( g.data );
    }
    case Op::ExpansionPower:
    case Op::ChargeEnable:
    case Op::AntennaSelect:
        return shape( r, sizeof( Switch ), 0 ) && unpack<Switch>( r.input ).enabled <= 1;
    case Op::PpaBenchmark:
        return shape( r, 0, sizeof( PpaBenchmark ) );
    case Op::BleConnect:
        return shape( r, sizeof( BlePeer ), 0 ) && unpack<BlePeer>( r.input ).address_type <= 3;
    case Op::BleDisconnect:
    case Op::BleDiscover:
        return shape( r, 0, 0 );
    case Op::BleGattList:
        return shape( r, 0, sizeof( GattList ) );
    case Op::BleGattRead:
        return shape( r, sizeof( GattHandle ), 0 ) && unpack<GattHandle>( r.input ).handle != 0;
    case Op::BleGattWrite: {
        if ( !shape( r, sizeof( GattWrite ), 0 ) ) return false;
        auto w = unpack<GattWrite>( r.input );
        return w.handle && w.count && w.count <= sizeof( w.bytes );
    }
    case Op::BleGattValue:
        return shape( r, 0, sizeof( Bytes ) );
    case Op::ExpansionPinRead:
        return shape( r, sizeof( ExpansionPin ), sizeof( Switch ) ) &&
            unpack<ExpansionPin>( r.input ).level == 0;
    case Op::ExpansionPinWrite:
        return shape( r, sizeof( ExpansionPin ), 0 ) && unpack<ExpansionPin>( r.input ).level <= 1;
    case Op::ExpansionSpiTransfer: {
        if ( !shape( r, sizeof( SpiTransfer ), sizeof( Bytes ) ) ) return false;
        auto t = unpack<SpiTransfer>( r.input );
        return t.count && t.count <= sizeof( t.bytes );
    }
    case Op::ExpansionUartRead:
        return shape( r, 0, sizeof( Bytes ) );
    case Op::ExpansionUartWrite:
        return shape( r, sizeof( Bytes ), 0 ) && unpack<Bytes>( r.input ).count > 0 &&
            unpack<Bytes>( r.input ).count <= sizeof( Bytes::data );
    case Op::CameraCapture:
    case Op::BleSecure:
        return shape( r, 0, 0 );
    case Op::CameraPhotoInfo:
        return shape( r, 0, sizeof( CameraPhoto ) );
    case Op::BleNotification:
        return shape( r, 0, sizeof( Notification ) );
    case Op::RtcAlarmRead:
        return shape( r, 0, sizeof( DailyAlarm ) );
    case Op::RtcAlarmSet: {
        if ( !shape( r, sizeof( DailyAlarm ), 0 ) ) return false;
        auto a = unpack<DailyAlarm>( r.input );
        return a.hour < 24 && a.minute < 60 && a.enabled <= 1 && a.fired == 0;
    }
    case Op::RtcAlarmClear:
        return shape( r, 0, 0 );
    }
    return false;
}

inline void zero_output( const Request& r ) {
    auto* p = static_cast<unsigned char*>( r.output );
    if ( p )
        for ( size_t i = 0; i < r.output_capacity; ++i )
            p[i] = 0;
}

inline bool output_valid( const Request& r ) {
    switch ( r.op ) {
    case Op::Snapshot: {
        auto s = unpack<Snapshot>( r.output );
        return terminated( s.ip, sizeof( s.ip ) ) && !( s.ready & ~s.available ) &&
            !( s.busy & ~s.available );
    }
    case Op::ClockRead:
        return valid_clock( unpack<Clock>( r.output ) );
    case Op::PcmRead: {
        auto p = unpack<PcmBlock>( r.output );
        return p.frames > 0 && p.frames <= PcmFrames;
    }
    case Op::WifiList: {
        auto l = unpack<WifiList>( r.output );
        if ( l.count > 12 ) return false;

        for ( unsigned i = 0; i < l.count; ++i )
            if ( !terminated( l.entries[i].ssid, sizeof( l.entries[i].ssid ) ) ) return false;

        return true;
    }
    case Op::BleList: {
        auto l = unpack<BleList>( r.output );
        if ( l.count > 12 ) return false;

        for ( unsigned i = 0; i < l.count; ++i )
            if ( !terminated( l.entries[i].name, sizeof( l.entries[i].name ) ) ) return false;

        return true;
    }
    case Op::BleGattList: {
        auto l = unpack<GattList>( r.output );
        if ( l.count > 16 ) return false;

        for ( unsigned i = 0; i < l.count; ++i )
            if ( !l.entries[i].handle || !terminated( l.entries[i].uuid, sizeof( l.entries[i].uuid ) ) )
                return false;

        return true;
    }
    case Op::RsRead:
    case Op::GroveTransfer:
    case Op::BleGattValue:
    case Op::ExpansionUartRead:
        return unpack<Bytes>( r.output ).count <= sizeof( Bytes::data );
    case Op::ExpansionSpiTransfer:
        return unpack<Bytes>( r.output ).count == unpack<SpiTransfer>( r.input ).count;
    case Op::ExpansionPinRead:
        return unpack<Switch>( r.output ).enabled <= 1;
    case Op::CameraPhotoInfo: {
        auto f = unpack<CameraPhoto>( r.output );
        return f.state <= 3 && terminated( f.path, sizeof( f.path ) ) &&
            ( f.state != 2 ||
                ( f.path[0] == '/' && f.width && f.height && f.width <= 8192 && f.height <= 8192 ) );
    }
    case Op::BleNotification: {
        auto n = unpack<Notification>( r.output );
        return n.handle && n.count <= sizeof( n.bytes );
    }
    case Op::RtcAlarmRead: {
        auto a = unpack<DailyAlarm>( r.output );
        return a.hour < 24 && a.minute < 60 && a.enabled <= 1 && a.fired <= 1;
    }
    case Op::UsbRead:
        return unpack<HidReport>( r.output ).count <= sizeof( HidReport::data );
    case Op::PpaBenchmark:
        return unpack<PpaBenchmark>( r.output ).verified == 1;
    default:
        return true;
    }
}

inline bool nonoverlap( const Request& r ) {
    if ( !r.input_size || !r.output_capacity ) return true;

    auto a = reinterpret_cast<uintptr_t>( r.input ), b = reinterpret_cast<uintptr_t>( r.output );
    if ( a > UINTPTR_MAX - r.input_size || b > UINTPTR_MAX - r.output_capacity ) return false;
    return a + r.input_size <= b || b + r.output_capacity <= a;
}

inline Result dispatch( const Provider& p, const Request& r, bool allowed ) {
    if ( !validate( r ) || !nonoverlap( r ) ) return { Status::Invalid, 0 }; // don't touch untrusted size
    zero_output( r );
    if ( !allowed ) return { Status::Denied, 0 };
    if ( p.version != Version || !p.invoke ) return { Status::Unsupported, 0 };

    auto result = p.invoke( p.user, r );

    if ( result.status == Status::Ok && result.bytes == r.output_capacity && output_valid( r ) )
        return result;

    zero_output( r );

    if ( result.status == Status::Ok || result.bytes ||
        uint8_t( result.status ) > uint8_t( Status::IoError ) )
        return { Status::IoError, 0 };

    return result;
}
}
