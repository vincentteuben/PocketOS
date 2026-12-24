//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - datetime
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/calendar.h"
#if POCKET_OS_APP_TODO
#include "apps/todo/runtime.h"
#endif
#if POCKET_OS_APP_ALARM
#include "apps/alarm/runtime.h"
#endif
namespace pocketos {
bool service_datetime_init( ServiceContext& c ) {
    c.push( "ready", PocketOSValue::boolean( false ) );
    c.push( "hhmm", PocketOSValue::string( "--:--" ) );
    c.push( "hhmmss", PocketOSValue::string( "--:--:--" ) );
#if POCKET_OS_APP_ALARM
    pocket_os_alarm_reset();
#endif
    c.push( "calendar_day", PocketOSValue::integer( -1 ) );
    c.push( "calendar_ready", PocketOSValue::boolean( false ) );
#if POCKET_OS_APP_TODO
    pocket_os_todo_reset();
#endif
    return true;
}

void service_datetime_update( ServiceContext& c ) {
    int h = c.driver_int( "SENSORS", "hour" ), m = c.driver_int( "SENSORS", "minute" ),
        s = c.driver_int( "SENSORS", "second" );
    c.push( "ready", PocketOSValue::boolean( c.hw().rtc_ready && h >= 0 && h < 24 && m >= 0 && m < 60 ) );

    char b[12];
    snprintf( b, sizeof( b ), "%02d:%02d", h, m );
    c.push( "hhmm", PocketOSValue::string( b ) );
    snprintf( b, sizeof( b ), "%02d:%02d:%02d", h, m, s );
    c.push( "hhmmss", PocketOSValue::string( b ) );
    c.push( "hour", PocketOSValue::integer( h ) );
    c.push( "minute", PocketOSValue::integer( m ) );
    c.push( "second", PocketOSValue::integer( s ) );

    const auto& calendar = c.hw();
    const int day = calendar.rtc_ready
        ? pocketos_calendar::day_number( calendar.rtc_year, calendar.rtc_month, calendar.rtc_day )
        : -1;

    c.push( "calendar_day", PocketOSValue::integer( day ) );
    c.push( "calendar_ready", PocketOSValue::boolean( day >= 0 ) );
    c.push( "year", PocketOSValue::integer( day < 0 ? 0 : calendar.rtc_year ) );
    c.push( "month", PocketOSValue::integer( day < 0 ? 0 : calendar.rtc_month ) );
    c.push( "day", PocketOSValue::integer( day < 0 ? 0 : calendar.rtc_day ) );
#if POCKET_OS_APP_TODO
    PocketOSAppContext todo( c.os(), "TODO" );
    pocket_os_todo_tick( todo );
#endif
#if POCKET_OS_APP_ALARM
    // The alarm is serviced even when another app owns the display.
    // RTC date and time originate in one platform snapshot, not render time.
    const auto& hw = c.hw();
    PocketOSAppContext app( c.os(), "ALARM" );
    pocket_os_alarm_tick( app, hw.rtc_ready, hw.rtc_year, hw.rtc_month, hw.rtc_day, hw.rtc_alarm_hour,
        hw.rtc_alarm_minute, hw.rtc_alarm_second );
#endif
}
}
