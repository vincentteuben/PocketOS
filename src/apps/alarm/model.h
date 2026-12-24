//
//   ###  #      ###  ####  #   #
//  #   # #     #   # #   # ## ##
//  ##### #     ##### ####  # # #
//  #   # #     #   # #  #  #   #
//  #   # ##### #   # #   # #   #
//
//  PocketOS - alarm - model
//

#pragma once
// Includes
#include <stdint.h>
#include <stddef.h>
#include "pocketos/calendar.h"

namespace pocketos_alarm {
constexpr int capacity = 8;
constexpr uint8_t daily = 0x7f;
constexpr uint8_t weekdays = 0x1f;
constexpr int minutes_per_day = 1440;

using pocketos_calendar::day_number;

inline int weekday( int day ) {
    return ( day + 3 ) % 7;
} // Monday = 0

struct Clock {
    int day = -1;
    int minute = -1;
    int second = 0;

    bool valid() const {
        return day >= 0 && minute >= 0 && minute < minutes_per_day && second >= 0 && second < 60;
    }
};

struct Entry {
    uint16_t minute = 390;
    uint8_t days = weekdays;
    bool enabled = false;
    int last_day = -1;
};

struct Schedule {
    Entry entries[capacity] = {};
    int count = 0;

    int next( const Clock& c, int& delta ) const {
        delta = -1;
        if ( !c.valid() ) return -1;

        int result = -1;

        for ( int i = 0; i < count; ++i ) {
            const auto& e = entries[i];
            if ( !e.enabled ) continue;

            for ( int d = 0; d <= 7; ++d ) {
                const int target_day = c.day + d;
                const int diff = d * minutes_per_day + e.minute - c.minute;

                if ( diff < 0 || target_day <= e.last_day || !( e.days & ( 1u << weekday( target_day ) ) ) )
                    continue;

                if ( delta < 0 || diff < delta ) {
                    delta = diff;
                    result = i;
                }

                break;
            }
        }

        return result;
    }

    bool poll( const Clock& c ) {
        bool fired = false;
        if ( !c.valid() ) return false;

        for ( int i = 0; i < count; ++i ) {
            auto& e = entries[i];
            if ( e.enabled && e.minute == c.minute && c.day > e.last_day &&
                ( e.days & ( 1u << weekday( c.day ) ) ) ) {
                e.last_day = c.day;
                fired = true;
            }
        }

        return fired;
    }

    bool add( const Entry& e ) {
        if ( count >= capacity || e.minute >= minutes_per_day || !e.days || e.days > daily ) return false;
        entries[count++] = e;
        return true;
    }

    void remove( int i ) {
        if ( i < 0 || i >= count ) return;

        for ( ; i + 1 < count; ++i )
            entries[i] = entries[i + 1];

        entries[--count] = {};
    }

    // Fixed portable storage format: magic/version/count, 4 bytes per entry.
    static constexpr size_t bytes = 4 + capacity * 4;

    void encode( uint8_t ( &out )[bytes] ) const {
        for ( size_t i = 0; i < bytes; ++i )
            out[i] = 0;

        out[0] = 'A';
        out[1] = 'L';
        out[2] = 1;
        out[3] = static_cast<uint8_t>( count );

        for ( int i = 0; i < count; ++i ) {
            auto p = out + 4 + 4 * i;
            p[0] = static_cast<uint8_t>( entries[i].minute );
            p[1] = static_cast<uint8_t>( entries[i].minute >> 8 );
            p[2] = entries[i].days;
            p[3] = entries[i].enabled ? 1 : 0;
        }
    }

    bool decode( const uint8_t* in, size_t size ) {
        if ( !in || size != bytes || in[0] != 'A' || in[1] != 'L' || in[2] != 1 || in[3] > capacity )
            return false;

        Schedule candidate;

        for ( int i = 0; i < in[3]; ++i ) {
            const auto p = in + 4 + 4 * i;
            if ( p[3] > 1 ||
                !candidate.add( { static_cast<uint16_t>( p[0] | ( p[1] << 8 ) ), p[2], p[3] != 0, -1 } ) )
                return false;
        }

        *this = candidate;
        return true;
    }
};

// Unsigned subtraction keeps short elapsed intervals safe across millis wrap.
struct Counter {
    uint32_t started = 0, accumulated = 0;
    bool running = false;

    uint32_t elapsed( uint32_t now ) const { return accumulated + ( running ? now - started : 0 ); }

    void toggle( uint32_t now ) {
        if ( running )
            accumulated = elapsed( now );
        else
            started = now;
        running = !running;
    }

    void reset() {
        running = false;
        accumulated = 0;
        started = 0;
    }
};
}
