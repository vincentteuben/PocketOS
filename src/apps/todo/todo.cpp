//
//  #####  ###  ####   ###
//    #   #   # #   # #   #
//    #   #   # #   # #   #
//    #   #   # #   # #   #
//    #    ###  ####   ###
//
//  PocketOS - todo
//

// Includes
#include "apps/app_support.h"
// TODO is a deliberately small GTD application for PocketOS.
// Capture first. Decide later. Keep Today clean.

#include "pocketos/gui.h"
#include "pocketos/display_profile.h"
#include "apps/todo/model.h"
#include "apps/todo/runtime.h"
#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#include <stdio.h>
#include <string.h>
#endif

#if POCKET_OS_APP_TODO

namespace {

constexpr uint16_t TODO_ACCENT = 0x35DF;
constexpr int TODO_MAX_ITEMS = pocketos_todo::capacity;
constexpr int TODO_TEXT_BYTES = pocketos_todo::text_bytes;
constexpr int TODO_WHO_BYTES = pocketos_todo::who_bytes;
constexpr const char* TODO_FILE = "apps/todo.dat";
using TodoBucket = pocketos_todo::Bucket;
using TodoItem = pocketos_todo::Item;
using TodoDatabase = pocketos_todo::Database;

enum class TodoView : uint8_t {
    Tabs,
    ProcessActionable,
    ProcessRemember,
    ProcessByMe,
    ProcessFinished,
    DelegateDays,
    Keyboard,
};

enum class TodoInput : uint8_t {
    None,
    Capture,
    WaitingFor,
};

static TodoDatabase TODO_DB;
static TodoView TODO_VIEW = TodoView::Tabs;
static TodoInput TODO_INPUT = TodoInput::None;
static TodoBucket TODO_TAB = TodoBucket::Inbox;
static int TODO_SCROLL[5] = {};
static int TODO_PROCESS_INDEX = -1;
static int TODO_REMINDER_DAYS = 3;
static bool TODO_STORAGE_OK = true;
static bool TODO_STORAGE_READ_ONLY = false;
static bool TODO_DUE_ALERTED[TODO_MAX_ITEMS] = {};

static bool TODO_LOADED = false;
static bool TODO_ALERT_SENT = false;
static uint32_t TODO_LAST_ALERT = 0;
static uint8_t TODO_WIRE[pocketos_todo::encoded_bytes + 1];

static bool todo_save( PocketOSAppContext& c ) {
    if ( TODO_STORAGE_READ_ONLY ) return false;
    pocketos_todo::encode( TODO_DB, TODO_WIRE );
    TODO_STORAGE_OK = c.write_file( TODO_FILE, TODO_WIRE, pocketos_todo::encoded_bytes );
    return TODO_STORAGE_OK;
}

static void todo_load( PocketOSAppContext& c ) {
    if ( TODO_LOADED ) return;
    TODO_LOADED = true;

    for ( auto& item : TODO_DB.items )
        item = {};

    size_t size = 0;
    const auto read = c.read_file_checked( TODO_FILE, TODO_WIRE, sizeof( TODO_WIRE ), size );
    using R = PocketOSStorageReadResult;
    const bool valid = read == R::Ok && pocketos_todo::decode( TODO_DB, TODO_WIRE, size );

    TODO_STORAGE_READ_ONLY = !( valid || read == R::Missing );
    TODO_STORAGE_OK = valid || read == R::Missing;
}

static int todo_bucket_index( TodoBucket bucket ) {
    return static_cast<int>( bucket );
}

static int todo_count( TodoBucket bucket ) {
    int count = 0;

    for ( int i = 0; i < TODO_MAX_ITEMS; ++i ) {
        if ( TODO_DB.items[i].used && TODO_DB.items[i].bucket == bucket ) ++count;
    }

    return count;
}

static int todo_nth( TodoBucket bucket, int nth ) {
    int seen = 0;

    for ( int i = 0; i < TODO_MAX_ITEMS; ++i ) {
        if ( !TODO_DB.items[i].used || TODO_DB.items[i].bucket != bucket ) continue;
        if ( seen == nth ) return i;
        ++seen;
    }

    return -1;
}

static int todo_allocate() {
    for ( int i = 0; i < TODO_MAX_ITEMS; ++i ) {
        if ( !TODO_DB.items[i].used ) {
            TODO_DB.items[i] = {};
            TODO_DB.items[i].used = 1;
            TODO_DUE_ALERTED[i] = false;
            return i;
        }
    }
    return -1;
}

static void todo_copy( char* destination, size_t capacity, const char* source ) {
    if ( !destination || capacity == 0 ) return;

    size_t n = 0;

    while ( source && source[n] && n + 1 < capacity ) {
        destination[n] = source[n];
        ++n;
    }

    destination[n] = 0;
}

static void todo_remove( int index ) {
    if ( index < 0 || index >= TODO_MAX_ITEMS ) return;
    TODO_DB.items[index] = {};
}

static void todo_move( int index, TodoBucket bucket ) {
    if ( index < 0 || index >= TODO_MAX_ITEMS || !TODO_DB.items[index].used ) return;
    TODO_DB.items[index].bucket = bucket;
}

static int todo_calendar_day( const PocketOSAppContext& c ) {
    return c.service_int( "DATETIME", "calendar_day", -1 );
}

static bool todo_reminder_due( const PocketOSAppContext& c, const TodoItem& item ) {
    return pocketos_todo::due( item, todo_calendar_day( c ) );
}

static int todo_days_remaining( const PocketOSAppContext& c, const TodoItem& item ) {
    return pocketos_todo::remaining( item, todo_calendar_day( c ) );
}

static void todo_begin_input( PocketOSAppContext& c, TodoInput input ) {
    const char* hint = input == TodoInput::Capture ? "What popped up?" : "Name / team";
    const int h = c.height() > 200 ? 64 : c.height() / 4;
    const int y = c.height() > 200 ? 76 : 56;

    if ( c.begin_text_edit( 8, y, c.width() - 16, h, "", hint,
             input == TodoInput::Capture ? TODO_TEXT_BYTES : TODO_WHO_BYTES ) ) {
        TODO_INPUT = input;
        TODO_VIEW = TodoView::Keyboard;
    }
}

static const char* todo_tab_name( TodoBucket bucket, bool compact ) {
    switch ( bucket ) {
    case TodoBucket::Inbox:
        return "INBOX";
    case TodoBucket::Today:
        return "TODAY";
    case TodoBucket::Delegated:
        return compact ? "WAIT" : "DELEGATED";
    case TodoBucket::Memory:
        return compact ? "MEM" : "MEMORIES";
    case TodoBucket::Finished:
        return compact ? "DONE" : "FINISHED";
    }
    return "";
}

struct TodoBox {
    int x, y, w, h;

    bool contains( const PocketOSEvent& e ) const {
        return e.x >= x && e.x < x + w && e.y >= y && e.y < y + h;
    }
};

static void todo_label(
    PocketOSAppContext& c, TodoBox r, const char* text, int height, uint16_t ink, bool left = false ) {
    const auto style = PocketOSTextSize::Normal;
    if ( height > r.h - 4 ) height = r.h - 4;
    if ( height < 1 || r.w < 5 ) return;

    int width = c.text_width_at_height( text, style, height );

    if ( width > r.w - 4 ) {
        height = height * ( r.w - 4 ) / width;
        if ( height < 1 ) return;
        width = c.text_width_at_height( text, style, height );

        while ( width > r.w - 4 && height > 1 )
            width = c.text_width_at_height( text, style, --height );
    }

    c.text_at_height(
        r.x + ( left ? 2 : ( r.w - width ) / 2 ), r.y + ( r.h - height ) / 2, style, height, ink, text );
}

static void todo_button( PocketOSAppContext& c, TodoBox r, const char* label, bool blue, int height = 32 ) {
    c.fill_rect(
        r.x, r.y, r.w, r.h, r.h / 5, blue ? TODO_ACCENT : c.theme_color( PocketOSThemeColor::Surface ) );

    const int inset = r.w > 100 ? 10 : 2;
    todo_label( c, { r.x + inset, r.y, r.w - 2 * inset, r.h }, label, height,
        blue ? 0xffff : c.theme_color( PocketOSThemeColor::Text ) );
}

static int todo_unit( PocketOSAppContext& c ) {
    return c.height() >= 640 ? 84 : c.height() >= 460 ? 64 : 44;
}

static TodoBox todo_add( PocketOSAppContext& c ) {
    const int u = todo_unit( c );
    const int margin = c.width() < 600 ? c.width() / 6 : c.width() / 4;
    return { margin, c.height() - u - 8, c.width() - 2 * margin, u };
}

static TodoBox todo_tab( PocketOSAppContext& c, int i ) {
    const int w = ( c.width() - 10 ) / 5;
    return { 7 + i * w, 67, w - 4, todo_unit( c ) * 3 / 4 };
}

static void todo_draw_tabs( PocketOSAppContext& c ) {
    for ( int i = 0; i < 5; ++i )
        todo_button( c, todo_tab( c, i ), todo_tab_name( static_cast<TodoBucket>( i ), c.width() < 800 ),
            i == todo_bucket_index( TODO_TAB ), c.width() < 520 ? 16 : 30 );
}

static void todo_draw_empty_inbox( PocketOSAppContext& c ) {
    const int y = 80 + todo_tab( c, 0 ).h;
    const int h = todo_add( c ).y - y - 12;

    c.gui_panel( 24, y, c.width() - 48, h, 24, true );
    todo_label( c, { 24, y + h / 8, c.width() - 48, h / 3 }, "0", 72, TODO_ACCENT );
    todo_label( c, { 24, y + h / 2, c.width() - 48, h / 5 }, "INBOX ZERO", 44,
        c.theme_color( PocketOSThemeColor::Text ) );
    todo_label( c, { 24, y + 7 * h / 10, c.width() - 48, h / 5 }, "HAPPY PLACE", 30,
        c.theme_color( PocketOSThemeColor::TextMuted ) );
}

static void todo_draw_empty( PocketOSAppContext& c, const char* title, const char* subtitle ) {
    const int y = 80 + todo_tab( c, 0 ).h;
    const int h = c.height() - y - 16;

    c.gui_panel( 24, y, c.width() - 48, h, 24, true );
    todo_label(
        c, { 24, y + h / 4, c.width() - 48, h / 4 }, title, 44, c.theme_color( PocketOSThemeColor::Text ) );
    todo_label( c, { 24, y + h / 2, c.width() - 48, h / 4 }, subtitle, 30,
        c.theme_color( PocketOSThemeColor::TextMuted ) );
}

static void todo_draw_row( PocketOSAppContext& c, int y, int index, TodoBucket bucket ) {
    const TodoItem& item = TODO_DB.items[index];
    const int x = 16;
    const int w = c.width() - 32;

    c.fill_rect( x, y, w, todo_unit( c ) - 6, 14, c.theme_color( PocketOSThemeColor::Surface ) );

    char prefix[6] = "";

    if ( bucket == TodoBucket::Today )
        todo_copy( prefix, sizeof( prefix ), "[ ]" );
    else if ( bucket == TodoBucket::Finished )
        todo_copy( prefix, sizeof( prefix ), "[x]" );
    else if ( bucket == TodoBucket::Delegated )
        todo_copy( prefix, sizeof( prefix ), "->" );
    else if ( bucket == TodoBucket::Memory )
        todo_copy( prefix, sizeof( prefix ), "*" );
    else
        todo_copy( prefix, sizeof( prefix ), ">" );

    const int h = todo_unit( c ) - 6;
    todo_label( c, { x + 4, y, 44, h }, prefix, 28, TODO_ACCENT );
    todo_label( c, { x + 52, y, w - 60, bucket == TodoBucket::Delegated ? h / 2 : h }, item.text, 34,
        c.theme_color( PocketOSThemeColor::Text ), true );

    if ( bucket == TodoBucket::Delegated ) {
        char detail[48];

        if ( todo_reminder_due( c, item ) ) {
            snprintf(
                detail, sizeof( detail ), "%s  /  DUE", item.waiting_for[0] ? item.waiting_for : "waiting" );
        } else if ( todo_days_remaining( c, item ) < 0 ) {
            snprintf( detail, sizeof( detail ), "%s / WAIT CLOCK",
                item.waiting_for[0] ? item.waiting_for : "waiting" );
        } else {
            snprintf( detail, sizeof( detail ), "%s  /  %dd",
                item.waiting_for[0] ? item.waiting_for : "waiting", todo_days_remaining( c, item ) );
        }

        todo_label( c, { x + 52, y + h / 2, w - 60, h / 2 }, detail, 25,
            c.theme_color( PocketOSThemeColor::TextMuted ), true );
    }
}

static void todo_draw_list( PocketOSAppContext& c ) {
    const int count = todo_count( TODO_TAB );

    if ( count == 0 ) {
        if ( TODO_TAB == TodoBucket::Inbox )
            todo_draw_empty_inbox( c );
        else if ( TODO_TAB == TodoBucket::Today )
            todo_draw_empty( c, "CLEAR DAY", "NO OPEN ACTIONS" );
        else if ( TODO_TAB == TodoBucket::Delegated )
            todo_draw_empty( c, "NOT WAITING", "NOTHING DELEGATED" );
        else if ( TODO_TAB == TodoBucket::Memory )
            todo_draw_empty( c, "EMPTY MEMORY", "NOTHING PARKED" );
        else
            todo_draw_empty( c, "NO HISTORY", "FINISHED ITEMS LAND HERE" );
        return;
    }

    const int row_y = 75 + todo_tab( c, 0 ).h;
    const int row_h = todo_unit( c );
    const int available = todo_add( c ).y - 4 - row_y;
    int visible = available / row_h;

    if ( visible < 1 ) visible = 1;

    int& scroll = TODO_SCROLL[todo_bucket_index( TODO_TAB )];
    if ( scroll < 0 ) scroll = 0;

    const int max_scroll = count > visible ? count - visible : 0;
    if ( scroll > max_scroll ) scroll = max_scroll;

    for ( int row = 0; row < visible && scroll + row < count; ++row ) {
        const int index = todo_nth( TODO_TAB, scroll + row );
        if ( index >= 0 ) todo_draw_row( c, row_y + row * row_h, index, TODO_TAB );
    }

    if ( count > visible ) {
        char page[40];
        snprintf( page, sizeof( page ), "%d-%d / %d", scroll + 1,
            scroll + visible < count ? scroll + visible : count, count );
        c.text( 18, c.height() - 39, PocketOSTextSize::Small, c.theme_color( PocketOSThemeColor::TextMuted ),
            page );
    }
}

static void todo_draw_capture_button( PocketOSAppContext& c ) {
    if ( TODO_TAB != TodoBucket::Inbox ) return;
    todo_button( c, todo_add( c ), "+ New task", true, c.width() < 600 ? 28 : 40 );
}

static void todo_draw_tabs_view( PocketOSAppContext& c ) {
    char subtitle[48];

    if ( !TODO_STORAGE_OK )
        todo_copy( subtitle, sizeof( subtitle ), "GTD / STORAGE ERROR" );
    else {
        snprintf( subtitle, sizeof( subtitle ), "GTD / %d INBOX / %d TODAY", todo_count( TodoBucket::Inbox ),
            todo_count( TodoBucket::Today ) );
    }

    c.gui_page( "TODO", subtitle );
    todo_draw_tabs( c );
    todo_draw_list( c );
    todo_draw_capture_button( c );
}

static TodoBox todo_answer( PocketOSAppContext& c, bool left ) {
    const int height = ( c.height() - 80 ) / 5;
    const int half_width = ( c.width() - 32 ) / 2;
    return { left ? 16 : 20 + half_width, 70 + 4 * height, half_width - 4, height };
}

static void todo_draw_question(
    PocketOSAppContext& c, const char* title, const char* question, const char* left, const char* right ) {
    c.gui_page( TODO_VIEW == TodoView::ProcessFinished ? "FINISHED" : "PROCESS INBOX", "" );

    const int h = ( c.height() - 80 ) / 5;
    const int w = c.width() - 32;

    c.gui_panel( 16, 70, w, 2 * h, 20, true );

    if ( TODO_PROCESS_INDEX >= 0 && TODO_PROCESS_INDEX < TODO_MAX_ITEMS )
        todo_label( c, { 24, 70, w - 16, 2 * h }, TODO_DB.items[TODO_PROCESS_INDEX].text, 38,
            c.theme_color( PocketOSThemeColor::Text ) );

    todo_label( c, { 16, 70 + 2 * h, w, h }, title, 30, c.theme_color( PocketOSThemeColor::TextMuted ) );
    todo_label( c, { 16, 70 + 3 * h, w, h }, question, 42, c.theme_color( PocketOSThemeColor::Text ) );
    todo_button( c, todo_answer( c, true ), left, false );
    todo_button( c, todo_answer( c, false ), right, true );
}

static void todo_draw_delegate_days( PocketOSAppContext& c ) {
    c.gui_page( "WAITING FOR", TODO_PROCESS_INDEX >= 0 ? TODO_DB.items[TODO_PROCESS_INDEX].waiting_for : "" );

    const int h = ( c.height() - 80 ) / 5;
    const int w = c.width() - 24;

    todo_label( c, { 12, 70, w, h }, "REMIND ME IN", 30, c.theme_color( PocketOSThemeColor::TextMuted ) );

    char days[24];
    snprintf( days, sizeof( days ), "%d DAYS", TODO_REMINDER_DAYS );
    todo_label( c, { 12, 70 + h, w, h }, days, 44, TODO_ACCENT );

    for ( int i = 0; i < 2; ++i )
        todo_button( c, { 12 + i * w / 2, 70 + 2 * h, w / 2 - 4, h - 5 }, i ? "+" : "-", true );

    const char* labels[] = { "1D", "3D", "7D", "14D" };
    const int values[] = { 1, 3, 7, 14 };

    for ( int i = 0; i < 4; ++i )
        todo_button(
            c, { 12 + i * w / 4, 70 + 3 * h, w / 4 - 4, h - 5 }, labels[i], TODO_REMINDER_DAYS == values[i] );

    todo_button( c, { 12, 70 + 4 * h, w, h - 5 }, "Save", true );
}

static void todo_alert_due( PocketOSAppContext& c ) {
    todo_load( c );

    bool changed = false;
    const int day = todo_calendar_day( c );

    for ( auto& item : TODO_DB.items )
        if ( pocketos_todo::arm( item, day ) ) changed = true;

    if ( changed ) todo_save( c );
    if ( TODO_ALERT_SENT && c.millis() - TODO_LAST_ALERT < 5000 ) return;

    for ( int i = 0; i < TODO_MAX_ITEMS; ++i ) {
        if ( TODO_DUE_ALERTED[i] || !todo_reminder_due( c, TODO_DB.items[i] ) ) continue;
        TODO_DUE_ALERTED[i] = true;
        TODO_ALERT_SENT = true;
        TODO_LAST_ALERT = c.millis();

        char message[TODO_TEXT_BYTES + TODO_WHO_BYTES + 4];
        snprintf( message, sizeof( message ), "%s / %s",
            TODO_DB.items[i].waiting_for[0] ? TODO_DB.items[i].waiting_for : "Waiting",
            TODO_DB.items[i].text );
        c.alert( "WAITING DUE", message, 5000, TODO_ACCENT );
        break;
    }
}

static void todo_init( PocketOSAppContext& c ) {
    TODO_VIEW = TodoView::Tabs;
    TODO_TAB = TodoBucket::Inbox;
    TODO_PROCESS_INDEX = -1;
    TODO_INPUT = TodoInput::None;
    memset( TODO_SCROLL, 0, sizeof( TODO_SCROLL ) );
    todo_load( c );
}

static void todo_update( PocketOSAppContext& c ) {
    c.clear( c.theme_color( PocketOSThemeColor::Background ) );
    switch ( TODO_VIEW ) {
    case TodoView::Tabs:
        todo_draw_tabs_view( c );
        break;
    case TodoView::ProcessActionable:
        todo_draw_question( c, "FIRST QUESTION", "ACTIONABLE?", "NO", "YES" );
        break;
    case TodoView::ProcessRemember:
        todo_draw_question( c, "NOT ACTIONABLE", "REMEMBER IT?", "DELETE", "MEMORY" );
        break;
    case TodoView::ProcessByMe:
        todo_draw_question( c, "ACTIONABLE", "BY ME?", "DELEGATE", "YES" );
        break;
    case TodoView::ProcessFinished:
        todo_draw_question( c, "FINISHED TASK", "What next?", "Delete", "Re-open" );
        break;
    case TodoView::DelegateDays:
        todo_draw_delegate_days( c );
        break;
    case TodoView::Keyboard:
        c.gui_page( TODO_INPUT == TodoInput::Capture ? "CAPTURE" : "WAITING FOR", "" );
        break;
    }
}

static void todo_finish_processing( PocketOSAppContext& c, const char* title, const char* message ) {
    const bool saved = todo_save( c );
    TODO_VIEW = TodoView::Tabs;
    TODO_TAB = TodoBucket::Inbox;
    TODO_PROCESS_INDEX = -1;
    c.alert( saved ? title : "STORAGE ERROR", saved ? message : "Changed in memory only", 2400, TODO_ACCENT );
    c.invalidate();
}

static bool todo_tab_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type == PocketOSEventType::SwipeUp || event.type == PocketOSEventType::SwipeDown ) {
        const int count = todo_count( TODO_TAB );
        int& scroll = TODO_SCROLL[todo_bucket_index( TODO_TAB )];

        if ( event.type == PocketOSEventType::SwipeUp && scroll + 1 < count ) ++scroll;
        if ( event.type == PocketOSEventType::SwipeDown && scroll > 0 ) --scroll;
        c.invalidate();
        return true;
    }

    if ( event.type != PocketOSEventType::Tap ) return false;

    for ( int i = 0; i < 5; ++i ) {
        if ( todo_tab( c, i ).contains( event ) ) {
            TODO_TAB = static_cast<TodoBucket>( i );
            c.invalidate();
            return true;
        }
    }

    if ( TODO_TAB == TodoBucket::Inbox && todo_add( c ).contains( event ) ) {
        todo_begin_input( c, TodoInput::Capture );
        c.invalidate();
        return true;
    }

    const int row_y = 75 + todo_tab( c, 0 ).h;
    const int row_h = todo_unit( c );

    if ( event.y >= row_y && event.y < todo_add( c ).y - 4 ) {
        const int row = ( event.y - row_y ) / row_h;

        if ( row >= ( todo_add( c ).y - 4 - row_y ) / row_h || event.y >= row_y + ( row + 1 ) * row_h - 6 ||
            event.x < 16 || event.x >= c.width() - 16 )
            return false;

        const int scroll = TODO_SCROLL[todo_bucket_index( TODO_TAB )];
        const int index = todo_nth( TODO_TAB, scroll + row );

        if ( index < 0 ) return false;

        if ( TODO_TAB == TodoBucket::Inbox ) {
            TODO_PROCESS_INDEX = index;
            TODO_VIEW = TodoView::ProcessActionable;
        } else if ( TODO_TAB == TodoBucket::Today ) {
            todo_move( index, TodoBucket::Finished );
            todo_save( c );
            c.beep( 880, 24 );
            c.alert( "DONE", TODO_DB.items[index].text, 1600, TODO_ACCENT );
        } else if ( TODO_TAB == TodoBucket::Delegated ) {
            todo_move( index, TodoBucket::Today );
            TODO_DB.items[index].reminder_days = 0;
            TODO_DB.items[index].waiting_for[0] = 0;
            todo_save( c );
            c.alert( "BACK TO YOU", TODO_DB.items[index].text, 1800, TODO_ACCENT );
        } else if ( TODO_TAB == TodoBucket::Memory ) {
            todo_move( index, TodoBucket::Inbox );
            todo_save( c );
            c.alert( "INBOX", "Memory returned for processing", 1800, TODO_ACCENT );
        } else {
            TODO_PROCESS_INDEX = index;
            TODO_VIEW = TodoView::ProcessFinished;
        }

        c.invalidate();
        return true;
    }

    return false;
}

static bool todo_question_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type != PocketOSEventType::Tap ) return false;

    const bool left = todo_answer( c, true ).contains( event );
    if ( !left && !todo_answer( c, false ).contains( event ) ) return false;

    if ( TODO_PROCESS_INDEX < 0 || TODO_PROCESS_INDEX >= TODO_MAX_ITEMS ) {
        TODO_VIEW = TodoView::Tabs;
        return true;
    }

    if ( TODO_VIEW == TodoView::ProcessActionable ) {
        TODO_VIEW = left ? TodoView::ProcessRemember : TodoView::ProcessByMe;
    } else if ( TODO_VIEW == TodoView::ProcessRemember ) {
        if ( left ) {
            todo_remove( TODO_PROCESS_INDEX );
            todo_finish_processing( c, "DELETED", "Not actionable. Not needed." );
        } else {
            todo_move( TODO_PROCESS_INDEX, TodoBucket::Memory );
            todo_finish_processing( c, "MEMORY", "Saved for later reference" );
        }
    } else if ( TODO_VIEW == TodoView::ProcessFinished ) {
        if ( left ) {
            todo_remove( TODO_PROCESS_INDEX );
            todo_finish_processing( c, "DELETED", "Finished task removed" );
            TODO_TAB = TodoBucket::Finished;
        } else {
            todo_move( TODO_PROCESS_INDEX, TodoBucket::Inbox );
            todo_finish_processing( c, "RE-OPENED", "Task moved to Inbox" );
        }
    } else if ( TODO_VIEW == TodoView::ProcessByMe ) {
        if ( left ) {
            todo_begin_input( c, TodoInput::WaitingFor );
        } else {
            todo_move( TODO_PROCESS_INDEX, TodoBucket::Today );
            todo_finish_processing( c, "TODAY", "Next action added" );
        }
    }

    c.invalidate();
    return true;
}

static bool todo_delegate_days_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type != PocketOSEventType::Tap ) return false;

    const int h = ( c.height() - 80 ) / 5;
    if ( h <= 5 || event.y < 70 || event.x < 12 || event.x >= c.width() - 12 ) return false;

    const int row = ( event.y - 70 ) / h;
    if ( ( event.y - 70 ) % h >= h - 5 ) return false;

    if ( row == 2 ) {
        if ( event.x < c.width() / 2 )
            --TODO_REMINDER_DAYS;
        else
            ++TODO_REMINDER_DAYS;

        if ( TODO_REMINDER_DAYS < 1 ) TODO_REMINDER_DAYS = 1;
        if ( TODO_REMINDER_DAYS > 30 ) TODO_REMINDER_DAYS = 30;
        c.invalidate();
        return true;
    }

    if ( row == 3 ) {
        const int values[] = { 1, 3, 7, 14 };
        TODO_REMINDER_DAYS = values[( event.x - 12 ) * 4 / ( c.width() - 24 )];
        c.invalidate();
        return true;
    }

    if ( row == 4 && TODO_PROCESS_INDEX >= 0 ) {
        TodoItem& item = TODO_DB.items[TODO_PROCESS_INDEX];
        item.bucket = TodoBucket::Delegated;
        item.reminder_days = static_cast<uint16_t>( TODO_REMINDER_DAYS );
        item.deadline = 0;
        TODO_DUE_ALERTED[TODO_PROCESS_INDEX] = false;
        pocketos_todo::arm( item, todo_calendar_day( c ) );
        todo_finish_processing( c, "DELEGATED", "Waiting-for reminder saved" );
        return true;
    }

    return false;
}

static bool todo_keyboard_key( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type == PocketOSEventType::TextCancel ) {
        TODO_VIEW = TODO_INPUT == TodoInput::Capture ? TodoView::Tabs : TodoView::ProcessByMe;
        TODO_INPUT = TodoInput::None;
        c.invalidate();
        return true;
    }

    if ( event.type != PocketOSEventType::TextSubmit ) return false;

    const char* value = c.text_edit_value();

    {
        if ( !value[0] ) {
            c.beep( 220, 40 );
            c.alert( "EMPTY", "Type something first", 1500, TODO_ACCENT );
            todo_begin_input( c, TODO_INPUT );
            return true;
        }

        if ( TODO_INPUT == TodoInput::Capture ) {
            const int index = todo_allocate();

            if ( index < 0 ) {
                c.alert( "FULL", "48 item limit reached", 2200, TODO_ACCENT );
            } else {
                TodoItem& item = TODO_DB.items[index];
                item.bucket = TodoBucket::Inbox;
                todo_copy( item.text, sizeof( item.text ), value );
                todo_save( c );
                c.beep( 760, 20 );
                c.alert( "INBOX", value, 1600, TODO_ACCENT );
            }

            TODO_VIEW = TodoView::Tabs;
            TODO_TAB = TodoBucket::Inbox;
            TODO_INPUT = TodoInput::None;
        } else if ( TODO_INPUT == TodoInput::WaitingFor && TODO_PROCESS_INDEX >= 0 ) {
            todo_copy( TODO_DB.items[TODO_PROCESS_INDEX].waiting_for,
                sizeof( TODO_DB.items[TODO_PROCESS_INDEX].waiting_for ), value );
            TODO_REMINDER_DAYS = 3;
            TODO_VIEW = TodoView::DelegateDays;
            TODO_INPUT = TodoInput::None;
        }

        c.invalidate();
        return true;
    }
}

static bool todo_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    switch ( TODO_VIEW ) {
    case TodoView::Tabs:
        return todo_tab_event( c, event );
    case TodoView::ProcessActionable:
    case TodoView::ProcessRemember:
    case TodoView::ProcessByMe:
    case TodoView::ProcessFinished:
        return todo_question_event( c, event );
    case TodoView::DelegateDays:
        return todo_delegate_days_event( c, event );
    case TodoView::Keyboard:
        return todo_keyboard_key( c, event );
    }
    return false;
}

} // namespace


PocketOSApp pocket_os_todo_app() {
    return pocketos_app::make_descriptor( "TODO", "GTD inbox, today and waiting-for",
        pocket_os_app_icon( "TODO" ), todo_init, todo_update, nullptr, todo_event, nullptr, 0, nullptr, 0,
        TODO_ACCENT, true, false, PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

void pocket_os_todo_reset() {
    TODO_LOADED = false;
    TODO_ALERT_SENT = false;
    memset( TODO_DUE_ALERTED, 0, sizeof( TODO_DUE_ALERTED ) );
}

void pocket_os_todo_tick( PocketOSAppContext& c ) {
    todo_alert_due( c );
}

#endif
