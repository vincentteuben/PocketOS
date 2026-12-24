//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - alarm model
//

// Includes
#include "apps/alarm/model.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace pocketos_alarm;

int main() {
    assert( day_number( 1970, 1, 1 ) == 0 );
    assert( day_number( 2000, 2, 29 ) >= 0 );
    assert( day_number( 2100, 2, 29 ) == -1 );
    assert( day_number( 2026, 4, 31 ) == -1 );

    const int friday = day_number( 2026, 12, 18 );
    assert( weekday( friday ) == 4 );

    Schedule s;
    assert( s.add( { 390, weekdays, true, -1 } ) );
    assert( s.add( { 400, daily, false, -1 } ) );

    int delta = 0;
    assert( s.next( { friday, 389, 59 }, delta ) == 0 && delta == 1 );
    assert( !s.poll( { friday, 389, 59 } ) );
    assert( s.poll( { friday, 390, 2 } ) );
    assert( !s.poll( { friday, 390, 30 } ) );
    assert( s.next( { friday, 390, 30 }, delta ) == 0 && delta == 3 * 1440 );
    assert( !s.poll( { friday + 1, 390, 0 } ) );
    assert( !s.poll( { friday + 2, 390, 0 } ) );
    assert( s.poll( { friday + 3, 390, 20 } ) );
    assert( !s.poll( { friday, 390, 0 } ) );
    assert( !s.poll( { -1, 390, 0 } ) );

    uint8_t data[Schedule::bytes];
    s.encode( data );

    Schedule other;
    assert( other.decode( data, sizeof data ) );
    assert( other.count == 2 && other.entries[0].minute == 390 && other.entries[0].enabled &&
        other.entries[0].days == weekdays );
    data[6] = 0;
    assert( !other.decode( data, sizeof data ) && other.count == 2 );
    other.remove( 0 );
    assert( other.count == 1 && other.entries[0].minute == 400 );

    while ( other.count < capacity ) {
        assert( other.add( { 0, daily, true, -1 } ) );
    }

    assert( !other.add( { 0, daily, true, -1 } ) );
    assert( other.poll( { friday, 0, 0 } ) );
    assert( !other.poll( { friday, 0, 1 } ) );

    Counter c;
    c.toggle( 0xfffffff0u );
    assert( c.elapsed( 0x10u ) == 32 );
    c.toggle( 0x10u );
    assert( c.elapsed( 50 ) == 32 );
    c.reset();
    assert( !c.running && c.elapsed( 50 ) == 0 );
    std::puts( "Alarm calendar, repeat, duplicate suppression, storage, countdown clock PASS" );
}
