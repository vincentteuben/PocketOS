//
//  ##### ##### #   # #####
//    #   #      # #    #
//    #   ####    #     #
//    #   #      # #    #
//    #   ##### #   #   #
//
//  PocketOS - Text
//

// Includes
#include "apps/app_support.h"
#include "apps/text/model.h"
#include "apps/text/runtime.h"
#include "pocketos/keyboard.h"

#if POCKET_OS_APP_TEXT
namespace {

using namespace pocketos_app;
using namespace pocketos_text;
using Type = PocketOSEventType;
using R = PocketOSStorageReadResult;

enum class FileAction : uint8_t { None, Open, SaveAs };

// Keep an unfinished draft across HOME and PULSE. No allocation per keystroke.
static Document document;
static char incoming[capacity + 1];
static int first_row = 0;
static bool follow_cursor = true;
static bool active = false;
static bool keyboard_visible = false;
static bool prompt_started = false;
static uint32_t cursor_epoch = 0;
static int last_width = 0, last_height = 0, last_rows = 0;
static FileAction pending = FileAction::None;
static pocketos::PocketGUIOnScreenKeyboard keyboard;
static pocketos::PocketGUITextField preview;

static void notice( PocketOSAppContext& c, const char* message ) {
    c.alert( "TEXT", message, 2500 );
}

static void filename( char ( &path )[64], const char* name ) {
    snprintf( path, sizeof path, "apps/text-%s.txt", name );
}

static void save( PocketOSAppContext& c, const char* name, bool new_file ) {
    if ( !valid_name( name ) ) {
        notice( c, "Use a name with letters, digits, - or _." );
        return;
    }

    char path[64];
    filename( path, name );

    if ( new_file ) {
        size_t size = 0;
        const auto result = c.read_file_checked( path, incoming, sizeof incoming, size );

        // Unknown/failed reads are not permission to overwrite a file.
        if ( result != R::Missing ) {
            notice( c, result == R::Ok || result == R::BufferTooSmall
                ? "That name already exists." : "Storage unavailable; not saved." );
            return;
        }
    }

    if ( !c.write_file( path, document.bytes, document.length ) ) {
        notice( c, "Save failed; draft kept." );
        return;
    }

    document.named( name );
    notice( c, "Saved." );
}

static void open( PocketOSAppContext& c, const char* name ) {
    if ( document.dirty || !valid_name( name ) ) {
        notice( c, document.dirty ? "Save the current draft first." : "Invalid file name." );
        return;
    }

    char path[64];
    filename( path, name );
    size_t size = 0;
    const auto result = c.read_file_checked( path, incoming, sizeof incoming, size );

    if ( result != R::Ok || !document.load( incoming, size, name ) ) {
        notice( c, result == R::Missing ? "File not found." : "File unsupported or unreadable." );
        return;
    }

    first_row = 0;
    follow_cursor = true;
    notice( c, "Opened." );
}

static bool ready( PocketOSAppContext& c ) {
    if ( active && pending == FileAction::None ) return true;
    notice( c, "Open Text and finish the current action first." );
    return false;
}

static void quick_open( PocketOSAppContext& c ) {
    if ( !ready( c ) ) return;
    if ( document.dirty ) {
        notice( c, "Save the current draft first." );
        return;
    }

    keyboard_visible = false;
    pending = FileAction::Open;
}

static void quick_save_as( PocketOSAppContext& c ) {
    if ( !ready( c ) ) return;
    keyboard_visible = false;
    pending = FileAction::SaveAs;
}

static void quick_save( PocketOSAppContext& c ) {
    if ( !ready( c ) ) return;

    if ( document.name[0] )
        save( c, document.name, false );
    else
        quick_save_as( c );
}

static void quick_new( PocketOSAppContext& c ) {
    if ( !ready( c ) ) return;

    if ( !document.clear() ) {
        notice( c, "Save the current draft first." );
        return;
    }

    first_row = 0;
    follow_cursor = true;
    keyboard_visible = false;
    c.invalidate();
}


// The editor page is intentionally only foreground, background and caret.
struct Layout {
    int margin, font, line, rows, available;
    pocketos::PocketGUIRect keys;

    explicit Layout( PocketOSAppContext& c ) {
        const int edge = c.width() < c.height() ? c.width() : c.height();
        margin = edge / 20;
        if ( margin < 3 ) margin = 3;

        font = edge / 26;
        if ( font < 12 ) font = 12;
        if ( font > 48 ) font = 48;

        line = font + font / 3;
        keys = { 0, c.height() / 2, c.width(), c.height() - c.height() / 2 };
        const int bottom = keyboard_visible ? keys.y : c.height();
        rows = ( bottom - margin * 2 ) / line;
        if ( rows < 1 ) rows = 1;
        available = c.width() - 2 * margin - 2;
        if ( available < 1 ) available = 1;
    }
};

struct Row {
    size_t start, end, next;
    bool last;
};

// Widths are measured with the same native font used to draw the line.
static int glyph_width( PocketOSAppContext& c, const Layout& l, char ch ) {
    char glyph[] = { ch, 0 };
    return c.text_width_at_height( glyph, PocketOSTextSize::Normal, l.font );
}

static Row row_at( PocketOSAppContext& c, const Layout& l, size_t start ) {
    size_t end = start, space = start;
    int width = 0;

    while ( end < document.length && document.bytes[end] != '\n' ) {
        const int advance = glyph_width( c, l, document.bytes[end] );
        if ( end > start && width + advance > l.available ) {
            if ( space > start ) end = space;
            return { start, end, end, false };
        }

        width += advance;
        if ( document.bytes[end] == ' ' ) space = end + 1;
        ++end;
    }

    return { start, end, end < document.length ? end + 1 : end, end == document.length };
}

static bool contains_cursor( const Row& r ) {
    return document.cursor >= r.start && ( document.cursor < r.next ||
        ( document.cursor == r.end && ( r.last || r.next > r.end ) ) );
}

static int cursor_row( PocketOSAppContext& c, const Layout& l ) {
    size_t start = 0;
    int n = 0;

    for (;;) {
        const auto r = row_at( c, l, start );
        if ( contains_cursor( r ) || r.last ) return n;
        start = r.next;
        ++n;
    }
}

static size_t index_at( PocketOSAppContext& c, const Layout& l, const Row& r, int x ) {
    int px = l.margin;
    for ( size_t i = r.start; i < r.end; ++i ) {
        const int advance = glyph_width( c, l, document.bytes[i] );
        if ( x < px + advance / 2 ) return i;
        px += advance;
    }

    return r.end;
}

static int cursor_x( PocketOSAppContext& c, const Layout& l, const Row& r ) {
    int x = l.margin;

    for ( size_t i = r.start; i < document.cursor && i < r.end; ++i )
        x += glyph_width( c, l, document.bytes[i] );

    return x;
}

static void move_vertical( PocketOSAppContext& c, const Layout& l, int direction ) {
    const int current = cursor_row( c, l );
    if ( current == 0 && direction < 0 ) return;

    Row previous{}, target{};
    size_t start = 0;
    int n = 0;
    for (;;) {
        const auto r = row_at( c, l, start );
        if ( n == current ) {
            if ( direction < 0 ) target = previous;
            else if ( !r.last ) target = row_at( c, l, r.next );
            else return;

            document.cursor = index_at( c, l, target, cursor_x( c, l, r ) );
            return;
        }

        if ( r.last ) return;
        previous = r;
        start = r.next;
        ++n;
    }
}

static void render_document( PocketOSAppContext& c, const Layout& l ) {
    const bool dark = c.service_bool( "THEME", "dark" );
    const uint16_t bg = dark ? 0x0000 : 0xffff, fg = dark ? 0xffff : 0x0000;
    c.clear( bg );

    if ( follow_cursor ) {
        const int current = cursor_row( c, l );
        if ( current < first_row ) first_row = current;
        if ( current >= first_row + l.rows ) first_row = current - l.rows + 1;
        follow_cursor = false;
    }

    size_t start = 0;
    for ( int n = 0; ; ++n ) {
        const auto r = row_at( c, l, start );
        if ( n >= first_row && n < first_row + l.rows ) {
            const int y = l.margin + ( n - first_row ) * l.line;
            int x = l.margin;

            // Draw using a bounded line segment; no document copies on the stack.
            for ( size_t i = r.start; i < r.end; ++i ) {
                char glyph[] = { document.bytes[i], 0 };
                c.text_at_height( x, y, PocketOSTextSize::Normal, l.font, fg, glyph );
                x += glyph_width( c, l, glyph[0] );
            }

            if ( contains_cursor( r ) && ( !c.animations_enabled() || ( c.millis() - cursor_epoch ) % 1000 < 500 ) )
                c.fill_rect( cursor_x( c, l, r ), y, l.font >= 24 ? 2 : 1, l.font, 0,
                    c.theme_color( ACC1 ) );
        }

        if ( r.last || n >= first_row + l.rows ) break;
        start = r.next;
    }
}

static void text_init( PocketOSAppContext& c ) {
    cursor_epoch = c.millis();
    active = true;
    keyboard_visible = false;
    follow_cursor = true;
    keyboard.reset();
}

static void text_exit( PocketOSAppContext& ) {
    active = false;
    keyboard_visible = false;
    pending = FileAction::None;
    prompt_started = false;
}

static void text_update( PocketOSAppContext& c ) {
    if ( c.hidden() ) return;
    if ( c.service_bool( "INPUT", "hardware_keyboard" ) ) keyboard_visible = false;

    const Layout l( c );
    if ( c.width() != last_width || c.height() != last_height || l.rows != last_rows ) {
        last_width = c.width();
        last_height = c.height();
        last_rows = l.rows;
        follow_cursor = true;
    }

    render_document( c, l );

    if ( pending != FileAction::None ) {
        const int w = c.width() - 2 * l.margin;
        const int h = l.line * 2;

        if ( !prompt_started )
            prompt_started = c.begin_text_edit( l.margin, l.margin + l.line, w, h, "",
                pending == FileAction::Open ? "Open: name" : "Save as: name", name_capacity );

        if ( prompt_started ) {
            c.clear( c.theme_color( BG0 ) );
            c.text_at_height( l.margin, l.margin, PocketOSTextSize::Normal, l.font,
                c.theme_color( STD1 ), pending == FileAction::Open ? "Open .txt" : "Save as .txt" );
        }
        return;
    }

    if ( keyboard_visible ) keyboard.render( c, l.keys, preview );
}

static bool text_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( prompt_started ) {
        if ( e.type == Type::TextSubmit ) {
            const auto operation = pending;
            pending = FileAction::None;
            prompt_started = false;

            if ( operation == FileAction::Open ) open( c, c.text_edit_value() );
            else if ( operation == FileAction::SaveAs ) save( c, c.text_edit_value(), true );
            return true;
        }

        if ( e.type == Type::TextCancel ) {
            pending = FileAction::None;
            prompt_started = false;
            return true;
        }
        return false;
    }

    const Layout l( c );
    cursor_epoch = c.millis();
    uint32_t code = 0;

    if ( keyboard_visible && ( e.type == Type::Tap || e.type == Type::DragStart ||
            e.type == Type::Drag || e.type == Type::DragEnd ) &&
            ( l.keys.contains( e.x, e.y ) || e.type == Type::DragEnd ) ) {
        code = keyboard.event( l.keys, e, c.millis() );

        if ( code == pocketos::PocketGUIOnScreenKeyboard::Cancel ) {
            keyboard_visible = false;
            follow_cursor = true;
        } else if ( code == pocketos::PocketGUIOnScreenKeyboard::Erase )
            document.erase();
        else if ( code == pocketos::PocketGUIOnScreenKeyboard::Submit )
            document.insert( '\n' );
        else if ( code >= 32 && code <= 126 )
            document.insert( code );

        follow_cursor = true;
        return true;
    }

    switch ( e.type ) {
    case Type::TextInsert:
    case Type::TextSubmit:
        if ( !document.insert( e.type == Type::TextSubmit ? uint32_t( '\n' ) : e.character ) )
            notice( c, "Document limit or unsupported character." );
        break;
    case Type::TextErase:
        document.erase();
        break;
    case Type::KeyLeft:
        document.move( -1 );
        break;
    case Type::KeyRight:
        document.move( 1 );
        break;
    case Type::KeyUp:
    case Type::KeyDown:
        move_vertical( c, l, e.type == Type::KeyUp ? -1 : 1 );
        break;
    case Type::TextCancel:
        if ( !keyboard_visible ) return false;
        keyboard_visible = false;
        break;
    case Type::Tap: {
        const int wanted = first_row + ( e.y > l.margin ? ( e.y - l.margin ) / l.line : 0 );
        size_t start = 0;

        for ( int n = 0; ; ++n ) {
            const auto r = row_at( c, l, start );
            if ( n == wanted || r.last ) {
                document.cursor = index_at( c, l, r, e.x );
                break;
            }
            start = r.next;
        }

        if ( !c.service_bool( "INPUT", "hardware_keyboard" ) ) {
            keyboard_visible = true;
            keyboard.reset();
            preview.begin( "", "Text", 1 );
        }
        break;
    }
    case Type::SwipeUp:
    case Type::SwipeDown:
        if ( e.type == Type::SwipeDown ) {
            if ( first_row ) --first_row;
        } else {
            // Never scroll past the last visual row.
            size_t start = 0;
            for ( int n = 0; ; ++n ) {
                const auto r = row_at( c, l, start );
                if ( r.last ) break;
                if ( n == first_row ) {
                    ++first_row;
                    break;
                }
                start = r.next;
            }
        }
        follow_cursor = false;
        return true;
    default:
        return false;
    }

    follow_cursor = true;
    return true;
}

static PocketOSQuickAction actions[] = {
    { "SAVE", "Save document", {}, quick_save },
    { "OPEN", "Open document", {}, quick_open },
    { "NEW", "New document", {}, quick_new },
    { "SAVEAS", "Save with a new name", {}, quick_save_as },
};

} // namespace


PocketOSApp pocket_os_text_app() {
    actions[0].icon = pocket_os_icon( PocketOSIcon::Storage );
    actions[1].icon = pocket_os_icon( PocketOSIcon::Log );
    actions[2].icon = pocket_os_icon( PocketOSIcon::Hello );
    actions[3].icon = pocket_os_icon( PocketOSIcon::Storage );

    return make_descriptor( "TEXT", "Distraction-free writing", pocket_os_app_icon( "TEXT" ), text_init,
        text_update, text_exit, text_event, actions, 4, nullptr, 0, 0, false, true,
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}
#endif
