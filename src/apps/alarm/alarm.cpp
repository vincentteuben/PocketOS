//
//   ###  #      ###  ####  #   #
//  #   # #     #   # #   # ## ##
//  ##### #     ##### ####  # # #
//  #   # #     #   # #  #  #   #
//  #   # ##### #   # #   # #   #
//
//  PocketOS - alarm
//

// Includes
#include "apps/app_support.h"
#include "apps/alarm/runtime.h"

#if POCKET_OS_APP_ALARM
#include "apps/alarm/model.h"

namespace {
using namespace pocketos_app;

// Native PocketGUI app; uses the public theme palette, not the test palette.
using pocketos_alarm::Entry;
using pocketos_alarm::Schedule;
using pocketos_alarm::Counter;
using pocketos_alarm::Clock;
static constexpr const char* alarm_file = "apps/alarm.dat";
#if defined( POCKETOS_RAITH_LINUX ) || defined( POCKETOS_NATIVE_TOUCH_UI )
static constexpr const char* alarm_clock_label = "Local time";
#else
static constexpr const char* alarm_clock_label = "System time (UTC)";
#endif
struct AlarmState {
    Schedule schedule;
    pocketos::PocketGUIToggle switches[pocketos_alarm::capacity] = {};
    Clock clock;
    Counter stopwatch, timer;
    Entry draft;
    int tab = 0, page = 0, edit = -1, year = 0, month = 0, day = 0;
    uint32_t timer_minutes = 5, ring_started = 0, last_beep = 0, snooze_started = 0;
    bool loaded = false, storage_error = false, editing = false, ringing = false, timer_ring = false,
         snoozing = false;
};

static AlarmState alarm;

static void alarm_reset() {
    alarm = AlarmState{};
}

static void alarm_sync_switches( PocketOSAppContext& c ) {
    // Synchronize without transitions before reusing indices (load/add/delete/edit).
    for ( int i = 0; i < pocketos_alarm::capacity; ++i )
        alarm.switches[i].set_value(
            c, i < alarm.schedule.count && alarm.schedule.entries[i].enabled, false );
}

static void alarm_load( PocketOSAppContext& c ) {
    if ( alarm.loaded ) return;
    alarm.loaded = true;

    uint8_t bytes[Schedule::bytes];
    size_t n = 0;

    if ( c.read_file( alarm_file, bytes, sizeof bytes, n ) )
        alarm.storage_error = !alarm.schedule.decode( bytes, n );

    alarm_sync_switches( c );
}

static void alarm_save( PocketOSAppContext& c ) {
    uint8_t bytes[Schedule::bytes];
    alarm.schedule.encode( bytes );
    alarm.storage_error = !c.write_file( alarm_file, bytes, sizeof bytes );
}

static void alarm_ring( PocketOSAppContext& c, bool timer ) {
    alarm.ringing = true;
    alarm.timer_ring = timer;
    alarm.ring_started = c.millis();
    alarm.last_beep = alarm.ring_started;
    c.beep( 880, 450 );
    c.alert( timer ? "Timer finished" : "Alarm", "Open Alarm to dismiss", 5000, c.theme_color( ACC0 ) );
}

static void alarm_tick(
    PocketOSAppContext& c, bool ready, int year, int month, int day, int hour, int minute, int second ) {
    alarm_load( c );
    alarm.clock = { ready ? pocketos_alarm::day_number( year, month, day ) : -1,
        hour >= 0 && hour < 24 && minute >= 0 && minute < 60 ? hour * 60 + minute : -1, second };
    alarm.year = year;
    alarm.month = month;
    alarm.day = day;

    const uint32_t now = c.millis();
    if ( alarm.schedule.poll( alarm.clock ) ) alarm_ring( c, false );

    if ( alarm.snoozing && now - alarm.snooze_started >= 300000u ) {
        alarm.snoozing = false;
        alarm_ring( c, false );
    }

    if ( alarm.timer.running && alarm.timer.elapsed( now ) >= alarm.timer_minutes * 60000u ) {
        alarm.timer.reset();
        if ( !alarm.ringing ) alarm_ring( c, true );
    }

    if ( alarm.ringing ) {
        if ( now - alarm.ring_started >= 60000u )
            alarm.ringing = false;
        else if ( now - alarm.last_beep >= 1000u ) {
            alarm.last_beep = now;
            c.beep( 880, 450 );
        }
    }
}

struct AlarmRect {
    int x, y, w, h;

    bool contains( int px, int py ) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

static int alarm_min( int a, int b ) {
    return a < b ? a : b;
}

static int alarm_max( int a, int b ) {
    return a > b ? a : b;
}

struct AlarmLayout {
    int w, h, top, pad, footer, body, list_x, list_y, list_w, row, action_y, action_h, left_w;
    bool wide;

    explicit AlarmLayout( PocketOSAppContext& c ) : w( c.width() ), h( c.height() ) {
        top = pocketos::display_tokens( w, h ).titlebar;
        pad = alarm_max( 8, alarm_min( w, h ) / 36 );
        footer = h - alarm_max( 36, h / 10 );
        body = footer - top;
        wide = w >= h;
        left_w = wide ? w * 35 / 100 : w;
        list_x = wide ? left_w + pad : pad;
        list_y = wide ? top + pad : top + body / 3;
        list_w = w - list_x - pad;
        action_h = alarm_max( 30, body / 10 );
        action_y = footer - pad - action_h;
        row = ( action_y - list_y - pad ) / 4;
    }

    AlarmRect nav( int i ) const { return { i * w / 4, footer, ( i + 1 ) * w / 4 - i * w / 4, h - footer }; }

    AlarmRect item( int i ) const { return { list_x, list_y + i * row, list_w, row - pad / 2 }; }

    AlarmRect add() const { return { list_x + list_w / 2, action_y, list_w - list_w / 2, action_h }; }

    AlarmRect page_button() const { return { list_x, action_y, list_w / 2 - pad / 2, action_h }; }

    AlarmRect control( int col, int n, int y, int height ) const {
        return { pad + col * ( w - 2 * pad ) / n, y, ( w - 2 * pad ) / n - pad / 2, height };
    }
};

static void alarm_label( PocketOSAppContext& c, AlarmRect r, const char* text, uint16_t ink,
    PocketOSTextSize s = PocketOSTextSize::Normal ) {
    while (
        ( c.text_width( text, s ) > r.w - 4 || c.text_height( s ) > r.h ) && s != PocketOSTextSize::Small )
        s = s == PocketOSTextSize::Big ? PocketOSTextSize::Normal : PocketOSTextSize::Small;

    const int tw = c.text_width( text, s ), th = c.text_height( s );
    if ( tw <= r.w - 4 && th <= r.h ) c.text( r.x + ( r.w - tw ) / 2, r.y + ( r.h - th ) / 2, s, ink, text );
}

static void alarm_button( PocketOSAppContext& c, AlarmRect r, const char* text, bool accent = false ) {
    c.gui_button( r.x, r.y, r.w, r.h, text, accent, false );
}

static void alarm_format( int minute, char ( &text )[8] ) {
    if ( minute < 0 || minute >= 1440 ) {
        snprintf( text, sizeof text, "--:--" );
        return;
    }
    snprintf( text, sizeof text, "%02d:%02d", minute / 60, minute % 60 );
}

// Use the shared PocketOS SemiBold atlas at a fitted display height.
static void alarm_large_time( PocketOSAppContext& c, AlarmRect r, const char* text, uint16_t ink ) {
    constexpr auto style = PocketOSTextSize::Big;
    int h = r.h * 4 / 5;
#if defined( POCKETOS_RAITH_LINUX )
    // Keep large desktop clocks within the native outline cache range.
    h = alarm_min( h, 512 );
#endif
    while ( h > 0 && c.text_width_at_height( text, style, h ) > r.w - 4 )
        --h;

    if ( h < 1 ) return;

    const int w = c.text_width_at_height( text, style, h );
    c.text_at_height( r.x + ( r.w - w ) / 2, r.y + ( r.h - h ) / 2, style, h, ink, text );
}

static const char* const alarm_weekdays[] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
static const char* const alarm_day_letters[] = { "M", "T", "W", "T", "F", "S", "S" };

static void alarm_days( PocketOSAppContext& c, AlarmRect r, uint8_t days, bool enabled ) {
    if ( days == pocketos_alarm::daily ) {
        alarm_label( c, r, "Daily", c.theme_color( STD0 ) );
        return;
    }

    if ( days == pocketos_alarm::weekdays ) {
        alarm_label( c, r, "Mon - Fri", c.theme_color( enabled ? ACC0 : STD0 ) );
        return;
    }

    for ( int i = 0; i < 7; ++i )
        alarm_label( c, { r.x + i * r.w / 7, r.y, r.w / 7, r.h }, alarm_day_letters[i],
            c.theme_color( enabled && ( days & ( 1u << i ) ) ? ACC0 : STD0 ), PocketOSTextSize::Small );
}

static void alarm_switch( PocketOSAppContext& c, AlarmRect r, int index ) {
    auto& toggle = alarm.switches[index];
    toggle.set_bounds( { r.x, r.y, r.w, r.h } );
    toggle.render_on( c, c.theme_color( BG1 ) );
}

static void alarm_nav( PocketOSAppContext& c, const AlarmLayout& l ) {
    static const char* labels[] = { "Alarm", "Clock", "Stopwatch", "Timer" };
    c.line( 0, l.footer, l.w - 1, l.footer, c.theme_color( STD0 ) );

    for ( int i = 0; i < 4; ++i ) {
        auto r = l.nav( i );
        alarm_label( c, r, labels[i], c.theme_color( i == alarm.tab ? ACC0 : STD0 ) );

        if ( i == alarm.tab )
            c.fill_rect( r.x + l.pad, l.h - 4, r.w - 2 * l.pad, 4, 0, c.theme_color( ACC0 ) );
    }
}

static void alarm_summary( PocketOSAppContext& c, const AlarmLayout& l ) {
    int delta = -1;
    const int i = alarm.schedule.next( alarm.clock, delta );
    const int height = l.wide ? l.body : l.body / 3, y = l.top, w = l.left_w;

    if ( l.wide ) c.line( w, y, w, l.footer - 1, c.theme_color( BG1 ) );

    char time[8];
    alarm_format( i >= 0 ? alarm.schedule.entries[i].minute : -1, time );

    if ( l.wide ) {
        const int cx = w / 2, horizon = y + height / 10, radius = alarm_max( 6, alarm_min( w, height ) / 13 );
        const auto blue = c.theme_color( ACC0 );

        for ( int i = 0; i < 3; ++i )
            c.circle( cx, horizon, radius - i, blue );

        c.fill_rect( cx - radius - 3, horizon, w / 3, radius + 4, 0, c.theme_color( BG0 ) );
        c.fill_rect( cx - radius * 2, horizon, radius * 4, 3, 0, blue );
        c.line( cx, horizon - radius - 5, cx, horizon - radius - 13, blue );
        c.line( cx - radius - 5, horizon - radius - 5, cx - radius - 12, horizon - radius - 12, blue );
        c.line( cx + radius + 5, horizon - radius - 5, cx + radius + 12, horizon - radius - 12, blue );
        alarm_label( c, { 0, y + height / 10, w, height / 10 }, "Next alarm", c.theme_color( STD0 ) );
    } else
        alarm_label( c, { 0, y, w, height / 5 }, "Next alarm", c.theme_color( ACC0 ) );

    alarm_large_time(
        c, { l.pad, y + height / 5, w - 2 * l.pad, height * 2 / 5 }, time, c.theme_color( STD1 ) );

    char detail[40];

    if ( !alarm.clock.valid() )
        snprintf( detail, sizeof detail, "Clock unavailable" );
    else if ( i < 0 )
        snprintf( detail, sizeof detail, "No enabled alarm" );
    else {
        const int day = ( alarm.clock.minute + delta ) / 1440;
        snprintf( detail, sizeof detail, "%s  |  In %dh %02dm",
            alarm_weekdays[pocketos_alarm::weekday( alarm.clock.day + day )], delta / 60, delta % 60 );
    }

    alarm_label( c, { 0, y + height * 3 / 5, w, height / 5 }, detail, c.theme_color( STD0 ) );
    alarm_label( c, { 0, y + height * 4 / 5, w, height / 6 }, alarm_clock_label, c.theme_color( STD0 ),
        PocketOSTextSize::Small );
}

static int alarm_edit_y( const AlarmLayout& l, int row ) {
    return l.top + l.pad + row * ( l.body - 2 * l.pad ) / 5;
}

static int alarm_edit_h( const AlarmLayout& l ) {
    return ( l.body - 2 * l.pad ) / 5 - l.pad / 2;
}

static void alarm_edit_view( PocketOSAppContext& c, const AlarmLayout& l ) {
    const auto ink = c.theme_color( STD1 );
    const int h = alarm_edit_h( l );
    char time[8];

    alarm_format( alarm.draft.minute, time );
    alarm_label( c, { 0, alarm_edit_y( l, 0 ), l.w, h }, alarm.edit < 0 ? "Add alarm" : "Edit alarm", ink,
        PocketOSTextSize::Big );
    alarm_label( c, { 0, alarm_edit_y( l, 1 ), l.w, h }, time, ink, PocketOSTextSize::Big );

    const char* keys[] = { "Hour -", "Hour +", "Min -", "Min +" };

    for ( int i = 0; i < 4; ++i )
        alarm_button( c, l.control( i, 4, alarm_edit_y( l, 2 ), h ), keys[i] );

    for ( int i = 0; i < 7; ++i )
        alarm_button( c, l.control( i, 7, alarm_edit_y( l, 3 ), h ), alarm_weekdays[i],
            ( alarm.draft.days & ( 1u << i ) ) != 0 );

    alarm_button( c, l.control( 0, 3, alarm_edit_y( l, 4 ), h ), "Cancel" );
    if ( alarm.edit >= 0 ) alarm_button( c, l.control( 1, 3, alarm_edit_y( l, 4 ), h ), "Delete" );
    alarm_button( c, l.control( 2, 3, alarm_edit_y( l, 4 ), h ), alarm.draft.days ? "Save" : "Select day",
        alarm.draft.days != 0 );
}

static void alarm_update( PocketOSAppContext& c ) {
    alarm_load( c );

    const AlarmLayout l( c );
    const auto ink = c.theme_color( STD1 );

    c.clear( c.theme_color( BG0 ) );
    if ( l.row < 12 || l.body < 120 ) return;
    alarm_nav( c, l );

    if ( alarm.ringing ) {
        alarm_label( c, { 0, l.top, l.w, l.body / 3 }, alarm.timer_ring ? "Timer finished" : "Alarm ringing",
            ink, PocketOSTextSize::Big );

        if ( !alarm.timer_ring )
            alarm_button( c, l.control( 0, 2, l.top + l.body / 2, l.body / 4 ), "Snooze 5 min" );

        alarm_button( c, l.control( 1, 2, l.top + l.body / 2, l.body / 4 ), "Dismiss", true );
        return;
    }

    if ( alarm.tab == 0 ) {
        if ( alarm.editing ) {
            alarm_edit_view( c, l );
            return;
        }

        alarm_summary( c, l );

        for ( int i = 0; i < 4 && alarm.page * 4 + i < alarm.schedule.count; ++i ) {
            const auto& e = alarm.schedule.entries[alarm.page * 4 + i];
            auto r = l.item( i );
            char time[8];

            alarm_format( e.minute, time );
            pocketos::gui_rounded_fill( c, { r.x, r.y, r.w, r.h }, alarm_min( r.w, r.h ) / 5,
                c.theme_color( BG1 ), c.theme_color( BG0 ) );
            alarm_label( c, { r.x, r.y, r.w * 4 / 10, r.h }, time, c.theme_color( e.enabled ? STD1 : STD0 ),
                PocketOSTextSize::Big );
            alarm_days( c, { r.x + r.w * 4 / 10, r.y, r.w * 4 / 10, r.h }, e.days, e.enabled );
            alarm_switch( c, { r.x + r.w * 8 / 10, r.y, r.w - r.w * 8 / 10, r.h }, alarm.page * 4 + i );
        }

        if ( !alarm.schedule.count )
            alarm_label( c, { l.list_x, l.list_y, l.list_w, l.row * 3 }, "Add your first alarm",
                c.theme_color( STD0 ) );

        if ( alarm.schedule.count > 4 )
            alarm_button( c, l.page_button(), alarm.page ? "Page 2 / 2" : "Page 1 / 2" );

        if ( alarm.schedule.count < pocketos_alarm::capacity )
            alarm_button( c, l.add(), "+ Add alarm", true );

        if ( alarm.storage_error )
            alarm_label( c, { l.list_x, l.action_y - l.pad * 2, l.list_w, l.pad * 2 },
                "Storage error - changes may not survive restart", c.theme_color( STD0 ),
                PocketOSTextSize::Small );

        return;
    }

    if ( alarm.tab == 1 ) {
        char time[8];
        alarm_format( alarm.clock.valid() ? alarm.clock.minute : -1, time );
        alarm_label( c, { 0, l.top, l.w, l.body / 5 }, alarm_clock_label, c.theme_color( STD0 ) );
        alarm_large_time( c, { l.pad, l.top + l.body / 5, l.w - 2 * l.pad, l.body / 2 }, time, ink );

        char date[40];

        if ( alarm.clock.valid() )
            snprintf( date, sizeof date, "%s  %04d-%02d-%02d",
                alarm_weekdays[pocketos_alarm::weekday( alarm.clock.day )], alarm.year, alarm.month,
                alarm.day );
        else
            snprintf( date, sizeof date, "Clock unavailable" );

        alarm_label( c, { 0, l.top + l.body * 3 / 4, l.w, l.body / 5 }, date, c.theme_color( STD0 ) );
        return;
    }

    const bool timer = alarm.tab == 3;
    auto& counter = timer ? alarm.timer : alarm.stopwatch;
    uint32_t ms = counter.elapsed( c.millis() );

    if ( timer ) {
        const uint32_t duration = alarm.timer_minutes * 60000u;
        ms = ms >= duration ? 0 : duration - ms;
        ms = ( ms + 999u ) / 1000u;
    } else
        ms /= 1000u;

    char time[16];
    snprintf( time, sizeof time, "%02u:%02u:%02u", unsigned( ( ms / 3600 ) % 100 ),
        unsigned( ( ms / 60 ) % 60 ), unsigned( ms % 60 ) );
    alarm_label(
        c, { 0, l.top, l.w, l.body / 6 }, timer ? "Countdown" : "Elapsed time", c.theme_color( STD0 ) );
    alarm_large_time( c, { l.pad, l.top + l.body / 6, l.w - 2 * l.pad, l.body * 2 / 5 }, time, ink );

    const int y = l.top + l.body * 3 / 5, h = l.body / 7;

    if ( timer && !counter.running && !counter.accumulated ) {
        alarm_button( c, l.control( 0, 2, y, h ), "- 1 min" );
        alarm_button( c, l.control( 1, 2, y, h ), "+ 1 min" );
    }

    alarm_button( c, l.control( 0, 2, y + h + l.pad / 2, h ), counter.running ? "Pause" : "Start", true );
    alarm_button( c, l.control( 1, 2, y + h + l.pad / 2, h ), "Reset" );
}

static bool alarm_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap ) return false;

    const AlarmLayout l( c );
    const int x = e.x, y = e.y;

    if ( l.row < 12 || l.body < 120 ) return false;

    if ( alarm.ringing ) {
        if ( l.control( 1, 2, l.top + l.body / 2, l.body / 4 ).contains( x, y ) ) {
            alarm.ringing = false;
            return true;
        }

        if ( !alarm.timer_ring && l.control( 0, 2, l.top + l.body / 2, l.body / 4 ).contains( x, y ) ) {
            alarm.ringing = false;
            alarm.snoozing = true;
            alarm.snooze_started = c.millis();
            return true;
        }

        return false;
    }

    for ( int i = 0; i < 4; ++i )
        if ( l.nav( i ).contains( x, y ) ) {
            alarm.tab = i;
            alarm.editing = false;
            return true;
        }

    if ( alarm.tab == 0 ) {
        if ( alarm.editing ) {
            const int h = alarm_edit_h( l );
            const int steps[] = { -60, 60, -1, 1 };

            for ( int i = 0; i < 4; ++i )
                if ( l.control( i, 4, alarm_edit_y( l, 2 ), h ).contains( x, y ) ) {
                    alarm.draft.minute =
                        static_cast<uint16_t>( ( alarm.draft.minute + steps[i] + 1440 ) % 1440 );
                    alarm.draft.last_day = -1;
                    return true;
                }

            for ( int i = 0; i < 7; ++i )
                if ( l.control( i, 7, alarm_edit_y( l, 3 ), h ).contains( x, y ) ) {
                    alarm.draft.days ^= static_cast<uint8_t>( 1u << i );
                    return true;
                }

            if ( l.control( 0, 3, alarm_edit_y( l, 4 ), h ).contains( x, y ) ) {
                alarm.editing = false;
                return true;
            }

            if ( alarm.edit >= 0 && l.control( 1, 3, alarm_edit_y( l, 4 ), h ).contains( x, y ) ) {
                alarm.schedule.remove( alarm.edit );
                alarm_sync_switches( c );
                alarm.page = 0;
                alarm.editing = false;
                alarm_save( c );
                return true;
            }

            if ( alarm.draft.days && l.control( 2, 3, alarm_edit_y( l, 4 ), h ).contains( x, y ) ) {
                if ( alarm.edit < 0 ) {
                    if ( alarm.schedule.add( alarm.draft ) ) alarm.page = ( alarm.schedule.count - 1 ) / 4;
                } else
                    alarm.schedule.entries[alarm.edit] = alarm.draft;

                alarm_sync_switches( c );
                alarm.editing = false;
                alarm_save( c );
                return true;
            }

            return false;
        }

        if ( l.add().contains( x, y ) && alarm.schedule.count < pocketos_alarm::capacity ) {
            alarm.editing = true;
            alarm.edit = -1;
            alarm.draft = { 390, pocketos_alarm::weekdays, true, -1 };
            return true;
        }

        if ( l.page_button().contains( x, y ) && alarm.schedule.count > 4 ) {
            alarm.page = 1 - alarm.page;
            return true;
        }

        for ( int i = 0; i < 4 && alarm.page * 4 + i < alarm.schedule.count; ++i ) {
            const auto r = l.item( i );
            if ( !r.contains( x, y ) ) continue;

            const int j = alarm.page * 4 + i;
            auto& entry = alarm.schedule.entries[j];

            if ( x >= r.x + r.w * 8 / 10 ) {
                // The logical state and storage change immediately; only pixels animate.
                auto& toggle = alarm.switches[j];
                toggle.set_bounds( { r.x + r.w * 8 / 10, r.y, r.w - r.w * 8 / 10, r.h } );

                if ( toggle.event( c, e ) ) {
                    entry.enabled = toggle.value();
                    alarm_save( c );
                }
            } else {
                alarm.editing = true;
                alarm.edit = j;
                alarm.draft = entry;
            }

            return true;
        }

        return false;
    }

    if ( alarm.tab < 2 ) return false;

    const bool timer = alarm.tab == 3;
    auto& counter = timer ? alarm.timer : alarm.stopwatch;
    const int by = l.top + l.body * 3 / 5, h = l.body / 7;

    if ( timer && !counter.running && !counter.accumulated ) {
        if ( l.control( 0, 2, by, h ).contains( x, y ) ) {
            if ( alarm.timer_minutes > 1 ) --alarm.timer_minutes;
            return true;
        }
        if ( l.control( 1, 2, by, h ).contains( x, y ) ) {
            if ( alarm.timer_minutes < 99 ) ++alarm.timer_minutes;
            return true;
        }
    }

    if ( l.control( 0, 2, by + h + l.pad / 2, h ).contains( x, y ) ) {
        counter.toggle( c.millis() );
        return true;
    }

    if ( l.control( 1, 2, by + h + l.pad / 2, h ).contains( x, y ) ) {
        counter.reset();
        return true;
    }

    return false;
}

} // namespace


PocketOSApp pocket_os_alarm_app() {
    return pocketos_app::make_descriptor( "ALARM", "Alarm, clock, stopwatch and timer",
        pocket_os_app_icon( "ALARM" ), nullptr, alarm_update, nullptr, alarm_event, nullptr, 0, nullptr, 0,
        0x1B3F, true, false, PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

void pocket_os_alarm_reset() {
    alarm_reset();
}

void pocket_os_alarm_tick(
    PocketOSAppContext& c, bool ready, int year, int month, int day, int hour, int minute, int second ) {
    alarm_tick( c, ready, year, month, day, hour, minute, second );
}
#endif
