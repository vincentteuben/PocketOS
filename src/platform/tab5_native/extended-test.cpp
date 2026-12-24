//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - extended test
//

// Includes
#include "tab5_extended_logic.h"
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <vector>
namespace h = pocketos_peripheral;
static int checks = 0;
#define CHECK( x ) do{++checks;if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);abort();}}while(0)
struct Mock {
    int calls = 0;
    int mode = 0;
};

static h::Result backend( void* p, const h::Request& r ) {
    auto& m = *static_cast<Mock*>( p );
    ++m.calls;

    if ( m.mode == 1 ) {
        memset( r.output, 0xff, r.output_capacity );
        return { h::Status::IoError, 0 };
    }

    if ( m.mode == 2 ) return { h::Status::Ok, 1 };

    if ( m.mode == 3 ) {
        h::WifiList v{};
        v.count = 255;
        return h::output( r, v );
    }

    if ( m.mode == 4 ) {
        h::Snapshot v{};
        v.ready = h::PcmIn;
        return h::output( r, v );
    }

    if ( m.mode == 5 ) return { static_cast<h::Status>( 255 ), 0 };

    if ( m.mode == 6 ) {
        h::Switch v{ 2 };
        return h::output( r, v );
    }

    if ( m.mode == 7 ) {
        h::Bytes v{};
        v.count = 3;
        return h::output( r, v );
    }

    if ( m.mode == 8 ) {
        h::CameraPhoto v{};
        v.state = 2;
        return h::output( r, v );
    }

    if ( m.mode == 9 ) {
        h::Notification v{};
        v.handle = 1;
        v.count = 129;
        return h::output( r, v );
    }

    h::Snapshot v{};
    v.available = h::Rtc;
    v.ready = h::Rtc;
    return h::output( r, v );
}

struct Sink {
    std::vector<uint8_t> bytes;
    size_t max = SIZE_MAX;
};

static bool sink_write( void* ptr, const void* bytes, size_t n ) {
    auto& s = *static_cast<Sink*>( ptr );
    if ( n > s.max - s.bytes.size() ) return false;

    auto* p = static_cast<const uint8_t*>( bytes );
    s.bytes.insert( s.bytes.end(), p, p + n );
    return true;
}

int main() {
    using namespace h;
    Mock m{};
    Provider p{ Version, &m, backend, nullptr };
    Snapshot s{};

    CHECK( dispatch( p, read( Op::Snapshot, s ), true ).status == Status::Ok );
    CHECK( s.ready == Rtc );
    CHECK( m.calls == 1 );

    for ( auto error : { Status::Denied, Status::Unsupported } ) {
        Provider provider = error == Status::Denied ? p : Provider{};
        s.ready = 123;
        CHECK( dispatch( provider, read( Op::Snapshot, s ), error != Status::Denied ).status == error );
        CHECK( s.ready == 0 );
        CHECK( m.calls == 1 );
    }

    p.version = 99;
    CHECK( dispatch( p, read( Op::Snapshot, s ), true ).status == Status::Unsupported );
    p.version = Version;
    memset( &s.ip, 0xff, sizeof( s.ip ) );

    auto invalid = read( Op::Snapshot, s );
    invalid.output_capacity--;
    CHECK( dispatch( p, invalid, true ).status == Status::Invalid );
    CHECK( m.calls == 1 );
    m.mode = 1;
    CHECK( dispatch( p, read( Op::Snapshot, s ), true ).status == Status::IoError );
    CHECK( s.ready == 0 );
    m.mode = 2;
    CHECK( dispatch( p, read( Op::Snapshot, s ), true ).status == Status::IoError );
    CHECK( s.ready == 0 );
    m.mode = 3;

    WifiList list{};
    CHECK( dispatch( p, read( Op::WifiList, list ), true ).status == Status::IoError );
    CHECK( list.count == 0 );
    m.mode = 4;
    CHECK( dispatch( p, read( Op::Snapshot, s ), true ).status == Status::IoError );
    CHECK( s.ready == 0 );

    unsigned char overlap[sizeof( Bytes ) + sizeof( GroveTransfer )] = {};
    GroveTransfer g{};

    g.address = 0x40;
    memcpy( overlap, &g, sizeof( g ) );
    CHECK( !nonoverlap( { Op::GroveTransfer, overlap, sizeof( g ), overlap, sizeof( Bytes ) } ) );
    CHECK(
        dispatch( p, { Op::GroveTransfer, overlap, sizeof( g ), overlap, sizeof( Bytes ) }, true ).status ==
        Status::Invalid );

    Clock rtc{ 2024, 2, 29, 23, 59, 59 };
    uint8_t raw[7];
    Clock decoded{};

    CHECK( valid_clock( rtc ) );
    CHECK( tab5::encode_clock( rtc, raw ) );
    CHECK( raw[0] == 0x59 && raw[3] == 0x10 );
    CHECK( tab5::decode_clock( raw, 0, decoded ) );
    CHECK( decoded.year == 2024 && decoded.day == 29 && decoded.hour == 23 );
    CHECK( !tab5::decode_clock( raw, 2, decoded ) );
    raw[3] = 0;
    CHECK( !tab5::decode_clock( raw, 0, decoded ) );

    for ( unsigned year = 2000; year <= 2099; ++year )
        for ( unsigned month = 1; month <= 12; ++month )
            for ( unsigned day = 1; day <= days( year, month ); ++day ) {
                rtc = { uint16_t( year ), uint8_t( month ), uint8_t( day ), 12, 34, 56 };
                CHECK( tab5::encode_clock( rtc, raw ) );
                CHECK( tab5::decode_clock( raw, 0, decoded ) );
                CHECK( decoded.year == year && decoded.month == month && decoded.day == day );
            }

    rtc = { 2023, 2, 29, 0, 0, 0 };
    CHECK( !valid_clock( rtc ) );
    CHECK( !validate( write( Op::ClockSet, rtc ) ) );
    rtc = { 2099, 12, 31, 23, 59, 59 };
    CHECK( validate( write( Op::ClockSet, rtc ) ) );
    rtc.hour = 24;
    CHECK( !validate( write( Op::ClockSet, rtc ) ) );

    PcmBlock pcm{};
    CHECK( !validate( write( Op::PcmWrite, pcm ) ) );
    pcm.frames = 256;
    CHECK( validate( write( Op::PcmWrite, pcm ) ) );
    pcm.frames = 257;
    CHECK( !validate( write( Op::PcmWrite, pcm ) ) );

    WifiCredentials wifi{};
    CHECK( !validate( write( Op::WifiJoin, wifi ) ) );
    strcpy( wifi.ssid, "test" );
    CHECK( validate( write( Op::WifiJoin, wifi ) ) );
    memset( wifi.password, 'a', sizeof( wifi.password ) );
    CHECK( !validate( write( Op::WifiJoin, wifi ) ) );

    Bytes rs{};
    CHECK( !validate( write( Op::RsWrite, rs ) ) );
    rs.count = 128;
    CHECK( validate( write( Op::RsWrite, rs ) ) );
    rs.count = 129;
    CHECK( !validate( write( Op::RsWrite, rs ) ) );
    g.address = 7;
    CHECK( !validate( transfer( Op::GroveTransfer, g, rs ) ) );
    g.address = 0x40;
    CHECK( validate( transfer( Op::GroveTransfer, g, rs ) ) );
    g.write_size = 33;
    CHECK( !validate( transfer( Op::GroveTransfer, g, rs ) ) );

    Switch sw{ 2 };
    CHECK( !validate( write( Op::ChargeEnable, sw ) ) );
    sw.enabled = 1;
    CHECK( validate( write( Op::ExpansionPower, sw ) ) );
    CHECK( !validate( { static_cast<Op>( 255 ) } ) );

    BlePeer peer{};
    peer.address_type = 4;
    CHECK( !validate( write( Op::BleConnect, peer ) ) );
    peer.address_type = 1;
    CHECK( validate( write( Op::BleConnect, peer ) ) );

    GattHandle gh{};
    CHECK( !validate( write( Op::BleGattRead, gh ) ) );
    gh.handle = 1;
    CHECK( validate( write( Op::BleGattRead, gh ) ) );

    GattWrite gw{};
    gw.handle = 1;
    gw.count = 129;
    CHECK( !validate( write( Op::BleGattWrite, gw ) ) );
    gw.count = 128;
    CHECK( validate( write( Op::BleGattWrite, gw ) ) );

    CameraFrame f{};
    const uint8_t rgb[] = { 0, 0xf8, 0xe0, 7, 0xba, 0xdc, 0x1f, 0, 0xff, 0xff, 0xab, 0xcd };

    CHECK( tab5::thumbnail( rgb, sizeof( rgb ), 2, 2, 6, f ) );
    CHECK( f.pixels[0] == 0xf800 );
    CHECK( f.pixels[CameraWidth - 1] == 0x07e0 );
    CHECK( f.pixels[( CameraHeight - 1 ) * CameraWidth] == 0x001f );
    CHECK( f.pixels[CameraWidth * CameraHeight - 1] == 0xffff );
    CHECK( !tab5::thumbnail( rgb, 11, 2, 2, 6, f ) );
    CHECK( !tab5::thumbnail( rgb, sizeof( rgb ), 2, 2, 3, f ) );
    CHECK( !tab5::thumbnail( nullptr, sizeof( rgb ), 2, 2, 6, f ) );

    uint8_t prev[6] = {}, report[8] = { 0, 0, 4, 5, 0, 0, 0, 0 };
    char keys[6] = {};

    CHECK(
        tab5::fresh_keys( report, 8, prev, keys, sizeof( keys ) ) == 2 && keys[0] == 'a' && keys[1] == 'b' );
    CHECK( tab5::fresh_keys( report, 8, prev, keys, sizeof( keys ) ) == 0 );
    report[2] = 6;
    report[0] = 2;
    CHECK( tab5::fresh_keys( report, 8, prev, keys, sizeof( keys ) ) == 1 && keys[0] == 'C' );
    report[2] = 1;
    CHECK( tab5::fresh_keys( report, 8, prev, keys, sizeof( keys ) ) == 0 );
    CHECK(
        tab5::boot_key( 40, 0 ) == '\n' && tab5::boot_key( 42, 0 ) == '\b' && tab5::boot_key( 4, 1 ) == 0 );
    CHECK( tab5::boot_key( 41, 0 ) == 27 && tab5::boot_key( 80, 0 ) == 1 && tab5::boot_key( 79, 0 ) == 2 );

    // Exhaustively check Tab5 user expansion GPIO whitelist and conflict rules.
    for ( unsigned i = 0; i < 256; ++i ) {
        const bool expected =
            i == 2 || i == 3 || i == 4 || i == 16 || i == 35 || i == 45 || i == 47 || i == 48 || i == 51;
        CHECK( tab5::expansion_gpio( i ) == expected );
    }

    CHECK( tab5::expansion_spi( tab5::SharedPort::Idle ) );
    CHECK( tab5::expansion_spi( tab5::SharedPort::Rs485 ) );
    CHECK( !tab5::expansion_spi( tab5::SharedPort::UsbHost ) );

    ExpansionPin pin{ 2, 0 };
    Switch level{};

    CHECK( validate( transfer( Op::ExpansionPinRead, pin, level ) ) );
    pin.level = 1;
    CHECK( !validate( transfer( Op::ExpansionPinRead, pin, level ) ) );
    CHECK( validate( write( Op::ExpansionPinWrite, pin ) ) );
    pin.level = 2;
    CHECK( !validate( write( Op::ExpansionPinWrite, pin ) ) );

    SpiTransfer spi{};
    CHECK( !validate( transfer( Op::ExpansionSpiTransfer, spi, rs ) ) );
    spi.count = 64;
    CHECK( validate( transfer( Op::ExpansionSpiTransfer, spi, rs ) ) );
    spi.count = 65;
    CHECK( !validate( transfer( Op::ExpansionSpiTransfer, spi, rs ) ) );
    spi.count = 4;
    m.mode = 5;
    CHECK( dispatch( p, read( Op::Snapshot, s ), true ).status == Status::IoError );
    m.mode = 6;
    pin.level = 0;
    CHECK( dispatch( p, transfer( Op::ExpansionPinRead, pin, level ), true ).status == Status::IoError &&
        level.enabled == 0 );
    m.mode = 7;
    CHECK( dispatch( p, transfer( Op::ExpansionSpiTransfer, spi, rs ), true ).status == Status::IoError &&
        rs.count == 0 );

    CameraPhoto photo{};
    m.mode = 8;
    CHECK( dispatch( p, read( Op::CameraPhotoInfo, photo ), true ).status == Status::IoError &&
        photo.state == 0 );

    Notification note{};
    m.mode = 9;
    CHECK(
        dispatch( p, read( Op::BleNotification, note ), true ).status == Status::IoError && note.count == 0 );
    CHECK( validate( action( Op::CameraCapture ) ) );
    CHECK( validate( action( Op::BleSecure ) ) );

    Sink full{};
    CHECK( tab5::full_ppm( rgb, sizeof( rgb ), 2, 2, 6, sink_write, &full ) );

    const uint8_t expected[] = { 'P', '6', '\n', '2', ' ', '2', '\n', '2', '5', '5', '\n', 255, 0, 0, 0, 255,
        0, 0, 0, 255, 255, 255, 255 };
    CHECK( full.bytes.size() == sizeof( expected ) &&
        !memcmp( full.bytes.data(), expected, sizeof( expected ) ) );
    CHECK( !tab5::full_ppm( rgb, 11, 2, 2, 6, sink_write, &full ) );
    CHECK( !tab5::full_ppm( rgb, sizeof( rgb ), 2, 2, 3, sink_write, &full ) );

    for ( size_t limit = 0; limit < sizeof( expected ); ++limit ) {
        Sink cut{};
        cut.max = limit;
        CHECK( !tab5::full_ppm( rgb, sizeof( rgb ), 2, 2, 6, sink_write, &cut ) );
        CHECK( cut.bytes.size() <= limit );
    }

    const unsigned w = 1600, h = 1200;
    std::vector<uint8_t> frame( size_t( w ) * h * 2, 255 );
    Sink large{};

    CHECK( tab5::full_ppm( frame.data(), frame.size(), w, h, size_t( w ) * 2, sink_write, &large ) );
    CHECK( large.bytes.size() == strlen( "P6\n1600 1200\n255\n" ) + size_t( w ) * h * 3 );
    CHECK( large.bytes.back() == 255 );

    DailyAlarm alarm{ 23, 59, 1, 0 }, aout{};
    uint8_t araw[3];

    for ( unsigned hour = 0; hour < 24; ++hour )
        for ( unsigned minute = 0; minute < 60; ++minute ) {
            alarm.hour = uint8_t( hour );
            alarm.minute = uint8_t( minute );
            CHECK( tab5::encode_daily_alarm( alarm, araw ) );
            CHECK( araw[2] == 0x80 );
            CHECK( tab5::decode_daily_alarm( araw, 8, 8, aout ) && aout.hour == hour &&
                aout.minute == minute && aout.enabled && aout.fired );
        }

    CHECK( !tab5::decode_daily_alarm( araw, 2, 8, aout ) );
    araw[2] = 1;
    CHECK( !tab5::decode_daily_alarm( araw, 0, 8, aout ) );
    CHECK( tab5::decode_daily_alarm( araw, 0, 0, aout ) && !aout.enabled );
    alarm.hour = 24;
    CHECK( !validate( write( Op::RtcAlarmSet, alarm ) ) );
    alarm.hour = 23;
    CHECK( validate( write( Op::RtcAlarmSet, alarm ) ) );
    printf( "RC4 peripheral contract / RTC / RGB565 thumbnail / HID: PASS (%d assertions)\n", checks );
}
