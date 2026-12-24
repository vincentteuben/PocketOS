//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - tab5 extended logic
//

#pragma once
// Includes
#include "pocketos/peripheral.h"
#include "tab5_logic.h"
namespace tab5 {
namespace hw = pocketos_peripheral;

inline uint8_t to_bcd( unsigned x ) {
    return uint8_t( ( x / 10 ) * 16 + x % 10 );
}

inline unsigned weekday( hw::Clock c ) {
    // 2000-01-01 was Saturday; Sunday=0 (RX8130 one-hot register).
    unsigned n = 6;

    for ( unsigned y = 2000; y < c.year; ++y )
        n += hw::leap( y ) ? 366 : 365;

    for ( unsigned m = 1; m < c.month; ++m )
        n += hw::days( c.year, m );

    return ( n + c.day - 1 ) % 7;
}

inline bool encode_clock( const hw::Clock& c, uint8_t ( &dst )[7] ) {
    if ( !hw::valid_clock( c ) ) return false;
    dst[0] = to_bcd( c.second );
    dst[1] = to_bcd( c.minute );
    dst[2] = to_bcd( c.hour );
    dst[3] = uint8_t( 1u << weekday( c ) );
    dst[4] = to_bcd( c.day );
    dst[5] = to_bcd( c.month );
    dst[6] = to_bcd( c.year - 2000 );
    return true;
}

inline bool decode_clock( const uint8_t ( &d )[7], uint8_t flag, hw::Clock& out ) {
    tab5::Clock t{};
    int m, day, y;

    if ( !clock_decode( d, flag, t ) || !bcd( d[4], 31, day ) || !bcd( d[5], 12, m ) || !bcd( d[6], 99, y ) )
        return false;

    hw::Clock v{
        uint16_t( y + 2000 ), uint8_t( m ), uint8_t( day ), uint8_t( t.h ), uint8_t( t.m ), uint8_t( t.s ) };
    if ( !hw::valid_clock( v ) || d[3] != uint8_t( 1u << weekday( v ) ) ) return false;
    out = v;
    return true;
}

// RGB565 little-endian, nearest-neighbour bounded resize. Refuse truncated
// input and unsupported stride instead of showing uninitialized pixels.
inline bool thumbnail(
    const uint8_t* src, size_t len, unsigned w, unsigned h, size_t stride, hw::CameraFrame& out ) {
    if ( !src || !w || !h || w > 8192 || h > 8192 || stride < size_t( w ) * 2 || stride > len ||
        h > len / stride )
        return false;

    for ( unsigned y = 0; y < hw::CameraHeight; ++y )
        for ( unsigned x = 0; x < hw::CameraWidth; ++x ) {
            size_t off = size_t( y * h / hw::CameraHeight ) * stride + size_t( x * w / hw::CameraWidth ) * 2;
            out.pixels[y * hw::CameraWidth + x] = uint16_t( src[off] ) | uint16_t( src[off + 1] ) << 8;
        }

    return true;
}

// USB boot keyboard subset US layout, reports only new key-downs.
// Modifiers and unsupported usages never synthesize extra keys.
inline char boot_key( uint8_t key, uint8_t mod ) {
    if ( mod & 0xDD ) return 0;

    const bool shift = mod & 0x22;
    if ( key >= 4 && key <= 29 ) return char( ( shift ? 'A' : 'a' ) + key - 4 );
    if ( key >= 30 && key <= 39 ) return ( shift ? "!@#$%^&*()" : "1234567890" )[key - 30];
    if ( key == 40 ) return '\n';
    if ( key == 42 ) return '\b';
    if ( key == 44 ) return ' ';
    if ( key == 41 ) return 27;
    if ( key == 80 ) return 1;
    if ( key == 79 ) return 2;
    if ( key >= 45 && key <= 56 ) return ( shift ? "_+{}|~:\"~<>?" : "-=[]\\#;'\x60,./" )[key - 45];
    return 0;
}

inline size_t fresh_keys( const uint8_t* report, size_t n, uint8_t ( &previous )[6], char* out, size_t cap ) {
    if ( !report || n != 8 || !out ) return 0;

    for ( int i = 2; i < 8; ++i )
        if ( report[i] >= 1 && report[i] <= 3 ) return 0; // HID rollover

    size_t count = 0;

    for ( int i = 2; i < 8; ++i ) {
        uint8_t k = report[i];
        if ( !k ) continue;

        bool repeated = false;

        for ( auto old : previous )
            if ( old == k ) repeated = true;

        for ( int j = 2; j < i; ++j )
            if ( report[j] == k ) repeated = true;

        char c = boot_key( k, report[0] );
        if ( !repeated && c && count < cap ) out[count++] = c;
    }

    for ( int i = 0; i < 6; ++i )
        previous[i] = report[i + 2];

    return count;
}

// Manufacturer M5-Bus GPIOs only. PB_IN/PB_OUT, internal I2C, console,
// RS485, DSI, SD, C6 and USB signals are intentionally not general GPIO.
inline bool expansion_gpio( unsigned pin ) {
    switch ( pin ) {
    case 2:
    case 3:
    case 4:
    case 16:
    case 35:
    case 45:
    case 47:
    case 48:
    case 51:
        return true;
    default:
        return false;
    }
}

inline bool expansion_spi( SharedPort port ) {
    return port != SharedPort::UsbHost;
}

// Stream a full RGB565 frame as portable P6 RGB888; no full-frame conversion
// allocation. On short write / cancellation return false, never "success".
using PhotoWrite = bool ( * )( void*, const void*, size_t );

inline bool full_ppm(
    const uint8_t* src, size_t len, unsigned w, unsigned h, size_t stride, PhotoWrite write, void* arg ) {
    if ( !src || !write || !w || !h || w > 8192 || h > 8192 || stride < size_t( w ) * 2 || stride > len ||
        h > len / stride )
        return false;

    char header[40];
    int n = snprintf( header, sizeof( header ), "P6\n%u %u\n255\n", w, h );

    if ( n <= 0 || size_t( n ) >= sizeof( header ) || !write( arg, header, size_t( n ) ) ) return false;

    uint8_t buf[384];

    for ( unsigned y = 0; y < h; ++y )
        for ( unsigned x = 0; x < w; ) {
            unsigned count = w - x;
            if ( count > sizeof( buf ) / 3 ) count = sizeof( buf ) / 3;

            for ( unsigned j = 0; j < count; ++j ) {
                size_t off = size_t( y ) * stride + size_t( x + j ) * 2;
                uint16_t p = src[off] | uint16_t( src[off + 1] ) << 8;

                buf[j * 3] = uint8_t( ( ( p >> 11 ) & 31 ) * 255 / 31 );
                buf[j * 3 + 1] = uint8_t( ( ( p >> 5 ) & 63 ) * 255 / 63 );
                buf[j * 3 + 2] = uint8_t( ( p & 31 ) * 255 / 31 );
            }

            if ( !write( arg, buf, size_t( count ) * 3 ) ) return false;
            x += count;
        }

    return true;
}

// RX8130CE daily alarm ignores day/week comparison (AE bit 7).
constexpr uint8_t AlarmEnable = 0x08, AlarmFlag = 0x08, VoltageLost = 0x02;

inline bool encode_daily_alarm( const hw::DailyAlarm& a, uint8_t ( &raw )[3] ) {
    if ( a.hour >= 24 || a.minute >= 60 || a.enabled > 1 || a.fired ) return false;
    raw[0] = to_bcd( a.minute );
    raw[1] = to_bcd( a.hour );
    raw[2] = 0x80;
    return true;
}

inline bool decode_daily_alarm( const uint8_t ( &raw )[3], uint8_t flag, uint8_t ctrl, hw::DailyAlarm& out ) {
    if ( flag & VoltageLost ) return false;

    hw::DailyAlarm a{};
    a.enabled = ( ctrl & AlarmEnable ) != 0;
    a.fired = ( flag & AlarmFlag ) != 0;

    int m, h;

    if ( ( raw[2] & 0x80 ) && !( raw[0] & 0x80 ) && !( raw[1] & 0xc0 ) && bcd( raw[0], 59, m ) &&
        bcd( raw[1], 23, h ) ) {
        a.minute = uint8_t( m );
        a.hour = uint8_t( h );
    } else if ( a.enabled )
        return false; // non-daily or corrupt active configuration

    out = a;
    return true;
}

}
