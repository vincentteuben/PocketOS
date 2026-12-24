//
//   ###  #   #  ###  #     ##### ####
//  #   # ## ## #   # #     #     #   #
//  ##### # # # #   # #     ####  #   #
//  #   # #   # #   # #     #     #   #
//  #   # #   #  ###  ##### ##### ####
//
//  PocketOS - waveshare amoled 18 - rtc
//

#pragma once
// Includes
#include <stdint.h>

// PCF85063A, NXP register map. No Arduino dependency in the codec.
namespace waveshare_rtc {
constexpr uint8_t address = 0x51, control1 = 0x00, seconds = 0x04;
constexpr uint8_t oscillator_stopped = 0x80, stop = 0x20, mode12 = 0x02;

struct Clock {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
};

inline int bcd( uint8_t v ) {
    if ( ( v & 15 ) > 9 || ( v >> 4 ) > 9 ) return -1;
    return ( v >> 4 ) * 10 + ( v & 15 );
}

inline uint8_t encode( int n ) {
    return uint8_t( ( n / 10 ) * 16 + n % 10 );
}

inline int month_days( int year, int month ) {
    if ( month < 1 || month > 12 ) return 0;
    constexpr int days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return days[month - 1] + ( month == 2 && year % 4 == 0 && ( ( year % 100 ) != 0 || year % 400 == 0 ) );
}

inline bool valid( const Clock& c ) {
    return c.year >= 2000 && c.year <= 2099 && c.day >= 1 && c.day <= month_days( c.year, c.month ) &&
        c.hour >= 0 && c.hour < 24 && c.minute >= 0 && c.minute < 60 && c.second >= 0 && c.second < 60;
}

inline bool decode( uint8_t ctrl, const uint8_t ( &r )[7], Clock& out ) {
    if ( ( ctrl & ( stop | 0x80 ) ) || ( r[0] & oscillator_stopped ) ) return false;

    const int yy = bcd( r[6] );
    Clock c{ yy < 0 ? 0 : 2000 + yy, bcd( r[5] & 0x1f ), bcd( r[3] & 0x3f ), bcd( r[2] & 0x3f ),
        bcd( r[1] & 0x7f ), bcd( r[0] & 0x7f ) };

    if ( ctrl & mode12 ) {
        const int h = bcd( r[2] & 0x1f );
        if ( h < 1 || h > 12 ) return false;
        c.hour = h % 12 + ( ( r[2] & 0x20 ) ? 12 : 0 );
    }

    if ( !valid( c ) ) return false;
    out = c;
    return true;
}

inline int decimal2( const char* p ) {
    return p[0] >= '0' && p[0] <= '9' && p[1] >= '0' && p[1] <= '9' ? ( p[0] - '0' ) * 10 + p[1] - '0' : -1;
}

inline bool build_clock( const char ( &date )[12], const char ( &time )[9], Clock& out ) {
    constexpr char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int month = 0;

    for ( int i = 0; i < 12; ++i )
        if ( date[0] == months[3 * i] && date[1] == months[3 * i + 1] && date[2] == months[3 * i + 2] )
            month = i + 1;

    const int y1 = decimal2( date + 7 ), y2 = decimal2( date + 9 );
    const int day = date[4] == ' ' && date[5] >= '0' && date[5] <= '9' ? date[5] - '0' : decimal2( date + 4 );
    Clock c{ y1 < 0 || y2 < 0 ? 0 : y1 * 100 + y2, month, day, decimal2( time ), decimal2( time + 3 ),
        decimal2( time + 6 ) };

    if ( !valid( c ) ) return false;
    out = c;
    return true;
}

inline void encode_clock( const Clock& c, uint8_t ( &r )[7] ) {
    int weekday = 6; // 2000-01-01 was Saturday, Sunday=0.

    for ( int y = 2000; y < c.year; ++y )
        weekday += 365 + ( month_days( y, 2 ) == 29 );

    for ( int m = 1; m < c.month; ++m )
        weekday += month_days( c.year, m );

    weekday += c.day - 1;
    r[0] = encode( c.second );
    r[1] = encode( c.minute );
    r[2] = encode( c.hour );
    r[3] = encode( c.day );
    r[4] = uint8_t( weekday % 7 );
    r[5] = encode( c.month );
    r[6] = encode( c.year - 2000 );
}
}
