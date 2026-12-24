//
//   #### #      ###   #### #   #
//  #     #     #   # #     #  #
//  #     #     #   # #     ###
//  #     #     #   # #     #  #
//   #### #####  ###   #### #   #
//
//  PocketOS - clock contract
//
//  Keep calendar time in UTC, independent of the platform.
//
//               +------------------+
//               |     DateTime     |
//               +--------+---------+
//                        |
//               +--------+---------+
//               |                  |
//          +----v-----+       +----v-----+
//          |   Date   |       |   Time   |
//          |  Y/M/D   |       |  H:M:S   |
//          +----------+       +----------+
//
//      UTC is UTC; no timezone wizardry here ;-)
//

#pragma once

// Includes
#include <stdint.h>

class Clock {
public:
    // UTC Gregorian calendar. No timezone or daylight-saving conversion.
    // The time of day.
    struct Time {
        uint8_t hour, minute, second; // Hours, minutes and seconds.
    };

    // The calendar date.
    struct Date {
        uint16_t year; // The Gregorian year.
        uint8_t month, day; // The month and day of the month.
    };

    // A complete date and time.
    struct DateTime {
        Date date; // The date part.
        Time time; // The time part.
    };

    // Destroy the clock.
    virtual ~Clock() = default;

    // False means unavailable or invalid input; failed setters change nothing.
    // Read the current time of day.
    virtual bool get_time( Time& value ) const = 0;

    // Set the time of day.
    virtual bool set_time( const Time& value ) = 0;

    // Read the current calendar date.
    virtual bool get_date( Date& value ) const = 0;

    // Set the calendar date.
    virtual bool set_date( const Date& value ) = 0;

    // Atomic read/write of the date and time together.
    // Read the date and time together.
    virtual bool get( DateTime& value ) const = 0;

    // Set the date and time together.
    virtual bool set( const DateTime& value ) = 0;

    // Unix seconds in UTC; -1 when unavailable or before the Unix epoch.
    // Get the Unix timestamp.
    virtual int64_t now() const = 0;
};
