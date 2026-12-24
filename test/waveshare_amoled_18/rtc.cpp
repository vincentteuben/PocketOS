//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - waveshare amoled 18 - rtc
//

// Includes
#include "rtc.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace waveshare_rtc;
    Clock c;

    assert( build_clock( "Dec 19 2026", "12:48:59", c ) );

    uint8_t r[7] = {};
    encode_clock( c, r );
    assert( r[0] == 0x59 && r[1] == 0x48 && r[2] == 0x12 && r[3] == 0x19 && r[4] == 6 && r[5] == 0x12 &&
        r[6] == 0x26 );
    assert( decode( 0, r, c ) && c.hour == 12 && c.minute == 48 );
    r[0] |= 0x80;
    assert( !decode( 0, r, c ) );
    r[0] &= 0x7f;
    assert( !decode( stop, r, c ) );
    r[2] = 0x32;
    assert( decode( mode12, r, c ) && c.hour == 12 );
    r[2] = 0x12;
    assert( decode( mode12, r, c ) && c.hour == 0 );
    r[2] = 0x21;
    assert( decode( mode12, r, c ) && c.hour == 13 );
    r[2] = 0x23;
    r[1] = 0x60;
    assert( !decode( 0, r, c ) );
    r[1] = 0x59;
    r[0] = 0x59;
    assert( decode( 0, r, c ) && c.hour == 23 && c.minute == 59 );
    assert( build_clock( "Feb 29 2028", "00:00:00", c ) );
    encode_clock( c, r );
    assert( decode( 0, r, c ) && c.month == 2 && c.day == 29 && c.hour == 0 );
    assert( !build_clock( "Feb 29 2026", "00:00:00", c ) );
    assert( build_clock( "Jan  1 2000", "00:00:00", c ) );
    encode_clock( c, r );
    assert( r[4] == 6 );
    std::puts( "PCF85063 RTC: BCD, stopped oscillator, 12/24 hour, leap year and build seed PASS" );
}
