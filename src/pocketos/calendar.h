//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - calendar
//

#pragma once

namespace pocketos_calendar {
// Gregorian civil days since 1970-01-01. No timezone arithmetic is performed.
inline int day_number( int year, int month, int day ) {
    if ( year < 1970 || year > 9999 || month < 1 || month > 12 || day < 1 ) return -1;

    const bool leap = year % 4 == 0 && ( year % 100 != 0 || year % 400 == 0 );
    constexpr int lengths[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

    if ( day > lengths[month - 1] + ( month == 2 && leap ? 1 : 0 ) ) return -1;

    const int y = year - 1;
    int n = ( year - 1970 ) * 365 + y / 4 - y / 100 + y / 400 - ( 1969 / 4 - 1969 / 100 + 1969 / 400 );

    for ( int i = 1; i < month; ++i )
        n += lengths[i - 1] + ( i == 2 && leap ? 1 : 0 );

    return n + day - 1;
}
}
