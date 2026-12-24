//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - pocketgui components
//

// Includes
#include "pocketos/gui.h"
#include "graphics_fixture.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>

// Real PocketGUI component code, linked against a deterministic drawing/input
// recorder rather than a device or audio backend. All draw primitives must
// stay inside the selected viewport. This is not a hardware/visual test.
namespace {
int sw = 0, sh = 0, draws = 0, invalidations = 0;
uint32_t clock_ms = 0;
bool animations = true;
uint32_t measurements = 0;
std::vector<uint16_t> pixels;
std::vector<std::string> labels;

void point( int x, int y, uint16_t color ) {
    assert( x >= 0 && y >= 0 && x < sw && y < sh );
    pixels[size_t( y ) * sw + x] = color;
}

void box( int x, int y, int w, int h, uint16_t color ) {
    assert( w >= 0 && h >= 0 );
    if ( !w || !h ) return;
    assert( x >= 0 && y >= 0 && x + w <= sw && y + h <= sh );
    ++draws;

    for ( int j = y; j < y + h; ++j )
        for ( int i = x; i < x + w; ++i )
            point( i, j, color );
}

void screen( int w, int h ) {
    sw = w;
    sh = h;
    pixels.assign( size_t( w ) * h, 0 );
    draws = 0;
    labels.clear();
}
}


PocketOSAppContext::PocketOSAppContext( PocketOS* os, const char* id ) : os_( os ), app_id_( id ) {
}

uint16_t PocketOSAppContext::rgb565( uint8_t r, uint8_t g, uint8_t b ) const {
    return uint16_t( ( ( r & 248 ) << 8 ) | ( ( g & 252 ) << 3 ) | ( b >> 3 ) );
}

uint16_t PocketOSAppContext::theme_color( PocketOSThemeColor slot ) const {
    const uint16_t colors[] = { 0xffff, 0xdefb, 0x7bef, 0x18e3, 0x041f, 0x051f };
    return colors[unsigned( slot )];
}

int PocketOSAppContext::text_width( const char* s, PocketOSTextSize z ) const {
    ++measurements;
    return s ? int( std::strlen( s ) ) * ( z == PocketOSTextSize::Big ? 9 : 6 ) : 0;
}

int PocketOSAppContext::text_height( PocketOSTextSize z ) const {
    return z == PocketOSTextSize::Big ? 12 : 8;
}

void PocketOSAppContext::text( int x, int y, PocketOSTextSize z, uint16_t ink, const char* s ) {
    labels.emplace_back( s ? s : "" );
    box( x, y, text_width( s, z ), text_height( z ), ink );
}

void PocketOSAppContext::fill_rect( int x, int y, int w, int h, int, uint16_t ink ) {
    box( x, y, w, h, ink );
}

void PocketOSAppContext::rect( int x, int y, int w, int h, uint16_t ink ) {
    if ( w && h ) {
        box( x, y, w, 1, ink );
        box( x, y + h - 1, w, 1, ink );
        box( x, y, 1, h, ink );
        box( x + w - 1, y, 1, h, ink );
    }
}

void PocketOSAppContext::line( int x, int y, int x1, int y1, uint16_t color ) {
    ++draws;
    point( x, y, color );
    point( x1, y1, color );
}

void PocketOSAppContext::fill_circle( int x, int y, int r, uint16_t color ) {
    box( x - r, y - r, 2 * r + 1, 2 * r + 1, color );
}

void PocketOSAppContext::ui_round_rect( int x, int y, int w, int h, int r, uint16_t ink ) {
    fill_rect( x, y, w, h, r, ink );
}

void PocketOSAppContext::ui_fill_circle( int x, int y, int r, uint16_t ink ) {
    fill_circle( x, y, r, ink );
}

void PocketOSAppContext::ui_line( int x, int y, int x1, int y1, uint16_t ink ) {
    line( x, y, x1, y1, ink );
}

void PocketOSAppContext::gui_button( int x, int y, int w, int h, const char*, bool, bool ) {
    box( x, y, w, h, 0x2222 );
}

void PocketOSAppContext::pixel( int x, int y, uint16_t ink ) {
    point( x, y, ink );
}

uint32_t PocketOSAppContext::millis() const {
    return clock_ms;
}

bool PocketOSAppContext::animations_enabled() const {
    return animations;
}

void PocketOSAppContext::invalidate() {
    ++invalidations;
}

using namespace pocketos;

static PocketOSEvent input( PocketOSEventType type, int x = 0, int y = 0 ) {
    PocketOSEvent e{};
    e.type = type;
    e.x = int16_t( x );
    e.y = int16_t( y );
    return e;
}

struct NoteEvent {
    uint32_t token;
    unsigned note;
    bool pressed;
};

static void note( void* user, uint32_t token, uint8_t n, bool pressed ) {
    static_cast<std::vector<NoteEvent>*>( user )->push_back( { token, n, pressed } );
}

static void trim_changed( void* user, WaveformRange r ) {
    *static_cast<WaveformRange*>( user ) = r;
}

struct GridLog {
    uint32_t rows = 0, columns = 0, cells = 0, heads = 0, selects = 0, activates = 0;
    DataGridCell last{};
};

static void grid_text( void* user, DataGridLabel kind, DataGridCell cell, char* text, size_t capacity ) {
    auto& l = *static_cast<GridLog*>( user );

    if ( kind == DataGridLabel::Cell ) {
        assert( cell.row < l.rows && cell.column < l.columns );
        ++l.cells;
    } else if ( kind == DataGridLabel::RowHeader ) {
        assert( cell.row < l.rows && cell.column == UINT32_MAX );
        ++l.heads;
    } else {
        assert( cell.column < l.columns && cell.row == UINT32_MAX );
        ++l.heads;
    }

    // Exercise bounded string fitting and caller that omits its terminator.
    std::memset( text, 'A', capacity );
}

static DataGridStyle grid_style( void*, DataGridLabel kind, DataGridCell ) {
    return kind == DataGridLabel::ColumnHeader ? DataGridStyle{ true, true, 0x07e0, 0x0000 }
                                               : DataGridStyle{};
}

static void grid_action( void* user, DataGridAction kind, DataGridCell cell ) {
    auto& l = *static_cast<GridLog*>( user );
    assert( cell.row < l.rows && cell.column < l.columns );
    l.last = cell;

    if ( kind == DataGridAction::Select )
        ++l.selects;
    else
        ++l.activates;
}

static void test_waveform( PocketOSAppContext& c ) {
    // Uneven stereo input: exact floor-partition boundaries [0,2), [2,4),
    // [4,7). Adjacent extrema must not bleed across a one-bin-per-pixel view.
    const int16_t stereo[] = { 1, -7, 8, 2, -20, 4, 5, 9, -99, 3, 7, 10, 26, 12 };
    WaveformPeak native[3]{};

    assert( !build_waveform_peaks( stereo, 13, 7, 2, native, 3 ) );
    assert( !build_waveform_peaks( stereo, 14, 7, 2, native, 8 ) );
    assert( build_waveform_peaks( stereo, 14, 7, 2, native, 3 ) );
    assert( native[0].low == -7 && native[0].high == 8 );
    assert( native[1].low == -20 && native[1].high == 9 );
    assert( native[2].low == -99 && native[2].high == 26 );

    WaveformModel exact;
    assert( exact.set_data( native, 3, 7, 1000 ) && exact.peak_count() == 3 );

    WaveformPeak p{};
    assert( exact.peak_at( 1, 3, p ) && p.low == -20 && p.high == 9 );
    assert( exact.set_view( { 2, 4 } ) && exact.peak_at( 0, 1, p ) && p.low == -20 && p.high == 9 );
    assert( exact.set_view( { 4, 7 } ) && exact.peak_at( 0, 1, p ) && p.low == -99 && p.high == 26 );

    WaveformPeak bins[] = { { -32768, 32767 }, { -200, 400 }, { -10000, 5000 }, { 0, 0 } };
    WaveformModel m;

    assert( !m.available() );
    assert( !m.set_trim( { 0, 1 } ) );

    WaveformPeak out{};
    assert( !m.peak_at( 0, 10, out ) );
    assert( !m.set_data( bins, 5, 4, 8000 ) ); // rejected before reading invalid count
    assert( m.set_data( bins, 4, 100, 1000 ) );
    assert( m.normalized( 50 ) == 0.5f );
    assert( m.peak_at( 0, 1, out ) && out.low == -32768 && out.high == 32767 );
    assert( m.peak_at( 3, 4, out ) && out.low == 0 && out.high == 0 );
    assert( m.set_view( { 25, 75 } ) );
    assert( m.frame_at( 0, 11 ) == 25 && m.frame_at( 10, 11 ) == 75 );
    assert( m.pixel_at( 50, 11 ) == 5 );
    assert( !m.set_view( { 75, 25 } ) );
    assert( m.view().start == 25 );
    assert( m.set_trim( { 10, 90 } ) );
    assert( m.move_marker( true, 0 ) && m.trim().end == 11 );
    assert( !m.move_marker( false, 90 ) );
    assert( m.trim().start == 10 );
    assert( m.move_marker( false, 0 ) );
    assert( m.move_marker( true, UINT32_MAX ) && m.trim().end == 100 );
    assert( m.set_playhead( 100 ) && !m.set_playhead( 101 ) );
    m.clear();
    assert( !m.available() );

    for ( const int width : { 240, 800, 1280 } ) {
        screen( width, 135 );

        PocketGUIWaveformView wave( { 0, 0, width, 135 } );
        wave.render( c );
        assert( draws > 0 );
        assert( wave.set_data( bins, 4, 100, 1000 ) );
        assert( wave.set_trim( { 20, 80 } ) );
        assert( wave.set_playhead( 50 ) );

        WaveformRange observed{};
        wave.set_callback( trim_changed, &observed );
        wave.render( c );
        assert( wave.event( c, input( PocketOSEventType::DragStart, width * 8 / 10, 20 ) ) );
        assert( wave.event( c, input( PocketOSEventType::Drag, 0, 20 ) ) );
        assert( wave.event( c, input( PocketOSEventType::DragEnd, 0, 20 ) ) );
        assert( observed.start == 20 && observed.end == 21 );
        assert( wave.event( c, input( PocketOSEventType::KeyRight ) ) && observed.end == 22 );
        wave.set_focused( false );
        assert( !wave.event( c, input( PocketOSEventType::KeyRight ) ) );
        assert( wave.set_view( { 60, 100 } ) );
        wave.render( c );
        wave.set_enabled( false );
        assert( !wave.event( c, input( PocketOSEventType::Tap, 10, 20 ) ) );
        wave.render( c );
        wave.set_enabled( true );
        wave.set_trim_enabled( false );
        assert( !wave.event( c, input( PocketOSEventType::KeyLeft ) ) );
        wave.render( c );
    }

    screen( 1, 1 );

    PocketGUIWaveformView tiny( { 0, 0, 1, 1 } );
    tiny.render( c );
}

static void test_piano( PocketOSAppContext& c ) {
    PianoKeyboardModel m;
    PianoKeyRect r{};

    assert( m.set_range( 60, 71 ) );
    assert( !m.set_range( 61, 61 ) );
    assert( m.first() == 60 );
    assert( m.key_rect( 61, 70, 100, r ) && r.x == 7 && r.w == 6 && r.h == 60 );
    assert( m.hit( 9, 10, 70, 100 ) == 61 && m.hit( 9, 99, 70, 100 ) == 60 );
    assert( m.hit( 70, 0, 70, 100 ) == -1 && m.hit( -1, 0, 70, 100 ) == -1 );
    assert( m.set_range( 61, 62 ) );
    assert( m.key_rect( 61, 40, 50, r ) && r.x == 0 );
    assert( m.set_range( 60, 61 ) );
    assert( m.key_rect( 61, INT32_MAX, INT32_MAX, r ) && int64_t( r.x ) + r.w == INT32_MAX );
    assert( m.set_range( 0, 127 ) );
    assert( m.key_rect( 127, 1280, 200, r ) );

    std::vector<NoteEvent> notes;
    m.set_callback( note, &notes );
    assert( m.set_range( 48, 72 ) );
    assert( m.press( 1, 60 ) && m.press( 2, 60 ) && m.held( 60 ) );
    assert( m.release( 1 ) && m.held( 60 ) );
    assert( m.press( 2, 62 ) && !m.held( 60 ) && m.held( 62 ) );
    m.cancel();
    assert( !m.held( 62 ) && notes.size() == 6 );
    notes.clear();

    for ( unsigned i = 1; i <= 8; ++i )
        assert( m.press( i, 48 + i ) );

    assert( !m.press( 9, 60 ) );
    m.cancel();
    assert( notes.size() == 16 );

    for ( const int width : { 240, 800, 1280 } ) {
        screen( width, 135 );

        PocketGUIPianoKeyboard p( { 0, 0, width, 135 } );
        assert( p.set_range( 60, 71 ) );
        notes.clear();
        p.set_callback( note, &notes );
        p.render( c );
        assert( p.event( c, input( PocketOSEventType::DragStart, 1, 125 ) ) );
        assert( !p.set_range( 61, 61 ) ); // invalid request must retain held touch and its release
        assert( p.event( c, input( PocketOSEventType::Tap, 1, 125 ) ) );
        p.event( c, input( PocketOSEventType::DragEnd, 1, 125 ) );
        assert(
            notes.size() == 2 && notes[0].pressed && !notes[1].pressed && notes[0].note == notes[1].note );
        p.set_focused( false );
        assert( !p.event( c, input( PocketOSEventType::KeyActivate ) ) );
        assert( p.press( 123, 61 ) && p.press( 124, 61 ) );
        p.render( c );
        p.set_visible( false );
        assert( !p.model().held( 61 ) && notes.size() == 6 );
        p.set_visible( true );
        p.set_enabled( false );
        assert( !p.press( 1, 60 ) );
        p.render( c );
    }
}

static void test_meters( PocketOSAppContext& c ) {
    LevelMeterModel m;
    assert( !m.available() && !m.clipped() );

    LevelMeterScale s{ -9600, 0, -1200, -300, 200, 1000, true };
    assert( m.configure( s ) );
    m.update( -1000, true, UINT32_MAX - 99 );
    m.update( -3000, false, 20 );
    assert( m.peak_at( 100 ) == -1000 && m.clipped() );
    assert( m.peak_at( 1100 ) == -2000 ); // 1200 ms since peak, less 200 ms hold
    assert( m.peak_at( 5000 ) == -3000 );
    m.reset_peak( 5000 );
    assert( !m.clipped() && m.peak_at( 5000 ) == -3000 );
    m.update( 12345, false, 5100 );
    assert( m.level() == 0 && !m.clipped() );
    m.update( -99999, false, 5200 );
    assert( m.level() == -9600 );
    assert( m.pixels( -4800, 100 ) == 50 && m.pixels( -100000, 100 ) == 0 && m.pixels( 100, 100 ) == 100 );
    assert( !m.configure( { 0, 0, 0, 0, 0, 0, true } ) );
    assert( m.available() );
    assert( m.configure( { INT32_MIN, INT32_MAX, 0, 1, 0, 1, true } ) );
    assert( m.pixels( INT32_MAX, UINT32_MAX ) == UINT32_MAX );

    for ( const int width : { 240, 800, 1280 } ) {
        screen( width, 135 );

        PocketGUILevelMeter meter( { 0, 0, width, 135 } );
        assert( meter.configure( s, 2 ) );
        meter.set_labels( "-96", "0" );
        meter.render( c );
        assert( meter.update( 0, -1000, true, 0 ) );
        assert( meter.update( 1, -5000, false, 0 ) );
        assert( !meter.update( 2, 0, false, 0 ) );
        meter.render( c );
        assert( meter.channel( 0 )->clipped() && !meter.channel( 1 )->clipped() );
        meter.update( 0, -4000, false, 100 );
        assert( meter.tick( 1200 ) );
        meter.set_segmented( true );
        meter.set_orientation( PocketGUIOrientation::Horizontal );
        meter.render( c );
        meter.unavailable( 1 );
        meter.reset_peaks( 1200 );
        meter.render( c );
        assert( !meter.channel( 1 )->available() );
    }
}

static void test_grid( PocketOSAppContext& c ) {
    DataGridModel m;
    m.dimensions( UINT32_MAX, UINT32_MAX );
    m.viewport( 4, 3 );
    assert( m.select( { UINT32_MAX - 1, UINT32_MAX - 1 } ) );
    assert( m.top() == UINT32_MAX - 4 && m.left() == UINT32_MAX - 3 );

    DataGridCell out{};
    assert( m.cell( 3, 2, out ) && out == m.selection() );
    m.scroll_by( INT64_MIN, INT64_MIN );
    assert( m.top() == 0 && m.left() == 0 );
    m.viewport( 4, 3 );
    assert( m.top() == 0 && m.left() == 0 ); // same layout cannot undo user scroll
    m.scroll_by( INT64_MAX, INT64_MAX );
    assert( m.top() == UINT32_MAX - 4 );
    m.dimensions( 1, 1 );
    assert( !m.valid( m.selection() ) );
    m.dimensions( 0, 0 );
    assert( !m.cell( 0, 0, out ) );

    for ( const int width : { 240, 800, 1280 } ) {
        screen( width, 135 );

        PocketGUIDataGrid grid( { 0, 0, width, 135 } );
        GridLog log{ 10000000, 10000000 };

        grid.model().dimensions( log.rows, log.columns );
        grid.set_geometry( 60, 26, 30, 26 );
        grid.set_source( grid_text, grid_action, &log );
        grid.set_style( grid_style );
        grid.render( c );

        const unsigned rows = 109 / 26, cols = unsigned( width - 30 ) / 60;
        assert( log.cells == rows * cols && log.heads == rows + cols );
        assert( grid.event( c, input( PocketOSEventType::Tap, 31, 27 ) ) );
        assert( log.selects == 1 && log.last.row == 0 && log.last.column == 0 );
        assert( grid.event( c, input( PocketOSEventType::Tap, 31, 27 ) ) );
        assert( log.activates == 1 );
        assert( grid.event( c, input( PocketOSEventType::KeyDown ) ) );
        assert( log.last.row == 1 );
        grid.set_read_only( true );
        assert( !grid.event( c, input( PocketOSEventType::KeyActivate ) ) );
        assert( grid.event( c, input( PocketOSEventType::DragStart, 100, 90 ) ) );
        assert( grid.event( c, input( PocketOSEventType::Drag, 31, 27 ) ) );
        assert(
            grid.event( c, input( PocketOSEventType::Tap, 31, 27 ) ) ); // no spurious edit while scrolling
        assert( grid.event( c, input( PocketOSEventType::DragEnd, 31, 27 ) ) );
        assert( grid.model().top() == 2 && grid.model().left() == 1 && log.activates == 1 );
        log.cells = 0;
        grid.render( c );
        assert( log.cells == rows * cols && grid.model().top() == 2 );
        grid.set_enabled( false );
        assert( !grid.event( c, input( PocketOSEventType::Tap, 31, 27 ) ) );
        grid.render( c );
    }

    screen( 1, 1 );

    PocketGUIDataGrid tiny( { 0, 0, 1, 1 } );
    tiny.model().dimensions( 5, 5 );
    tiny.render( c );
}

static int measure_unit( void*, char ch ) {
    return ch == 'W' ? 2 : 1;
}

static void test_text_model() {
    TextViewModel m;
    char line[TextViewModel::line_capacity];
    const char raw[] = { 'O', 'K', 'X' };

    assert( m.set_text( raw, 2 ) );
    assert( !m.set_text( nullptr, 1 ) );
    assert( !m.set_text( raw, TextViewModel::max_document_bytes + 1 ) );
    assert( m.next_line( 0, 100, measure_unit, nullptr, line ) == 2 && std::strcmp( line, "OK" ) == 0 );
    assert( m.next_line( 2, 100, measure_unit, nullptr, line ) == 2 && line[0] == 0 );
    assert( m.next_line( 0, 0, measure_unit, nullptr, line ) == 0 && line[0] == 0 );

    const char words[] = "alpha beta gamma\r\n\r\nlongword";
    assert( m.set_text( words, sizeof words - 1 ) );

    auto p = m.next_line( 0, 10, measure_unit, nullptr, line );
    assert( p == 11 && std::strcmp( line, "alpha beta" ) == 0 );

    auto q = m.next_line( p, 10, measure_unit, nullptr, line );
    assert( q == 18 && std::strcmp( line, "gamma" ) == 0 );
    assert( m.previous_line( q, 10, measure_unit, nullptr ) == p );
    p = m.next_line( q, 10, measure_unit, nullptr, line );
    assert( p == 20 && line[0] == 0 && m.previous_line( p, 10, measure_unit, nullptr ) == q );
    q = m.next_line( p, 4, measure_unit, nullptr, line );
    assert( q == 24 && std::strcmp( line, "long" ) == 0 );
    assert( m.next_line( q, 4, measure_unit, nullptr, line ) == 28 && std::strcmp( line, "word" ) == 0 );
    assert( m.previous_line( q, 4, measure_unit, nullptr ) == p );
    assert( m.line_start( q, 6, measure_unit, nullptr ) == p );

    const char proportional[] = "WWa bb";
    assert( m.set_text( proportional, sizeof proportional - 1 ) );
    assert( m.next_line( 0, 5, measure_unit, nullptr, line ) == 4 && std::strcmp( line, "WWa" ) == 0 );

    // Newline styles, leading/trailing whitespace and tabs.
    const char whites[] = "a  b\r\t c\n";
    assert( m.set_text( whites, sizeof whites - 1 ) );
    p = m.next_line( 0, 2, measure_unit, nullptr, line );
    assert( p == 3 && std::strcmp( line, "a" ) == 0 );
    p = m.next_line( p, 10, measure_unit, nullptr, line );
    assert( p == 5 && std::strcmp( line, "b" ) == 0 );
    assert( m.next_line( p, 10, measure_unit, nullptr, line ) == sizeof whites - 1 &&
        std::strcmp( line, "  c" ) == 0 );

    // Source is UTF-8 but the native bitmap font is ASCII. Accent and smart
    // punctuation conversion does not mutate or split valid source glyphs.
    const char utf8[] = "\xc3\xa9"
                        "en\xe2\x80\x94"
                        "\xe2\x80\x9c"
                        "a\xe2\x80\x9d"
                        "\xf0\x9f\x8c\x8d";
    assert( m.set_text( utf8, sizeof utf8 - 1 ) );
    assert( m.next_line( 0, 1, measure_unit, nullptr, line ) == 2 && std::strcmp( line, "e" ) == 0 );
    assert( m.next_line( 0, 100, measure_unit, nullptr, line ) == sizeof utf8 - 1 &&
        std::strcmp( line, "een-\"a\"?" ) == 0 );

    const char malformed[] = { char( 0xf0 ), 'A', char( 0xc0 ), 0, char( 0xe2 ), char( 0x82 ) };
    assert( m.set_text( malformed, sizeof malformed ) );
    assert( m.next_line( 0, 100, measure_unit, nullptr, line ) == sizeof malformed &&
        std::strcmp( line, "?A????" ) == 0 );

    // Fixed buffer on a huge unbroken line; all bytes are covered and
    // navigation cannot run beyond the source, even with no trailing NUL.
    std::vector<char> longline( TextViewModel::max_document_bytes, 'x' );
    assert( m.set_text( longline.data(), longline.size() ) );

    size_t bytes = 0;

    for ( p = 0; p < longline.size(); ) {
        q = m.next_line( p, 100000, measure_unit, nullptr, line );
        assert( q > p && q <= longline.size() );
        bytes += std::strlen( line );
        p = q;
    }

    assert( bytes == longline.size() );
    assert( m.previous_line( 255, 100000, measure_unit, nullptr ) == 0 );
    m.clear();
    assert( m.length() == 0 && m.next_line( 0, 1, measure_unit, nullptr, line ) == 0 );
}

static void test_text_view( PocketOSAppContext& c ) {
    // Multi-page, long source and regular/blank paragraphs.
    std::string source;

    for ( unsigned i = 0; i < 350; ++i )
        source += "Paragraph of words for wrapping and preserved spaces.\r\n\r\n";

    static_assert( sizeof( PocketGUITextView ) < 1024, "bounded reader state" );

    for ( const int width : { 240, 800, 1280 } ) {
        screen( width, 135 );

        PocketGUITextView view( { 5, 5, width - 10, 125 } );
        assert( view.set_text( source.data(), source.size() ) );
        assert( view.at_start() && !view.at_end( c ) );
        view.render( c );
        assert( draws > 0 && !labels.empty() && labels[0].find( "Paragraph" ) == 0 );

        const auto first = labels[0];
        assert( view.page( c, 1 ) && view.position() > 0 );

        const size_t page = view.position();
        assert( view.page( c, -1 ) && view.at_start() );
        view.render( c );
        assert( labels.back().size() <= TextViewModel::line_capacity - 1 );
        assert( !view.event( c, input( PocketOSEventType::KeyDown ) ) );
        assert( view.event( c, input( PocketOSEventType::Tap, 10, 10 ) ) );
        assert( view.event( c, input( PocketOSEventType::KeyNextPage ) ) && view.position() == page );
        assert( view.event( c, input( PocketOSEventType::KeyPreviousPage ) ) && view.at_start() );
        assert( view.event( c, input( PocketOSEventType::KeyDown ) ) && view.position() > 0 );
        assert( view.event( c, input( PocketOSEventType::KeyUp ) ) && view.at_start() );
        assert( view.event( c, input( PocketOSEventType::DragStart, 20, 90 ) ) );
        assert( view.event( c, input( PocketOSEventType::Drag, 20, 60 ) ) && view.position() > 0 );

        const auto after_drag = view.position();
        assert( view.event( c, input( PocketOSEventType::Tap, 20, 60 ) ) );
        assert(
            view.event( c, input( PocketOSEventType::DragEnd, 20, 60 ) ) && view.position() == after_drag );
        assert( view.scroll_lines( c, INT32_MIN ) && view.at_start() );

        auto swipe = input( PocketOSEventType::SwipeLeft, 20, 50 );
        swipe.dx = -60;
        assert( view.event( c, swipe ) && view.position() == page );
        swipe = input( PocketOSEventType::SwipeRight, 80, 50 );
        swipe.dx = 60;
        assert( view.event( c, swipe ) && view.at_start() );
        assert( view.scroll_lines( c, 100 ) && view.scroll_lines( c, -100 ) && view.at_start() );
        view.page( c, 1 );

        const auto before = view.position();
        view.set_bounds( { 5, 5, width / 2 - 5, 125 } );
        view.set_text_size( PocketOSTextSize::Big );
        screen( width, 135 );
        view.render( c );
        assert( view.position() <= before && !view.at_start() );
        assert( view.scroll_lines( c, INT32_MAX ) && view.at_end( c ) );

        const auto last = view.position();
        assert( !view.page( c, 1 ) && view.position() == last );
        view.render( c );
        view.scroll_lines( c, INT32_MIN );
        assert( view.at_start() );
        view.set_enabled( false );
        assert( !view.event( c, input( PocketOSEventType::KeyDown ) ) );
        view.render( c );
        view.set_enabled( true );
        view.set_background( 0x0000 );
        view.render( c );
        assert( pixels[size_t( 129 ) * width + width / 2 - 1] == 0x0000 );
        view.use_theme_background();
        view.render( c );
        assert( pixels[size_t( 129 ) * width + width / 2 - 1] == 0xffff );
        view.set_visible( false );

        const auto count = draws;
        view.render( c );
        assert( draws == count );
        assert( !view.event( c, input( PocketOSEventType::KeyDown ) ) );
        view.set_visible( true );
        view.clear();
        assert( view.at_start() && view.at_end( c ) );
        assert( view.set_text( first.c_str(), first.size() ) );
        view.render( c );
    }

    // Pathological unbroken maximum-size paragraph. Walk to the tail and
    // all the way back past the recent-history ring. Sparse checkpoints
    // must keep backward wrapping bounded rather than rescanning the whole
    // document on every line. Count actual glyph measurement calls.
    screen( 240, 135 );

    PocketGUITextView huge( { 0, 0, 240, 135 } );
    const std::string longest( TextViewModel::max_document_bytes, 'x' );

    assert( huge.set_text( longest.data(), longest.size() ) );
    measurements = 0;
    assert( huge.scroll_lines( c, INT32_MAX ) && huge.at_end( c ) );
    assert( huge.scroll_lines( c, INT32_MIN ) && huge.at_start() );
    assert( measurements < 5u * TextViewModel::max_document_bytes );
    screen( 1, 1 );

    PocketGUITextView tiny( { 0, 0, 1, 1 } );
    assert( tiny.set_text( "wide", 4 ) );
    tiny.render( c );
    assert( draws == 0 && tiny.at_end( c ) );
    assert( !tiny.scroll_lines( c, 1 ) );
}

// Exact whole-viewport expectations of the drawing recorder, not of the
// production rasterizer. Circles/text are recorded as boxes, and lines as
// endpoints. These cases isolate component primitive placement and paint order.
static void test_graphical_fixtures( PocketOSAppContext& c ) {
    constexpr uint16_t U = 0xa55a, S = 0xdefb, M = 0x7bef, A = 0x051f;

    // The waveform maps positive, near-zero and negative peaks to distinct
    // rows. The frame around the plot must remain completely untouched.
    screen( 5, 5 );
    pixels.assign( 25, U );

    PocketGUIWaveformView wave( { 1, 1, 3, 3 } );
    wave.set_trim_enabled( false );
    wave.set_time_labels( false );

    const WaveformPeak bins[] = { { 32767, 32767 }, { -1, -1 }, { -32768, -32768 } };
    assert( wave.set_data( bins, 3, 3, 8000 ) );
    wave.render( c );

    const uint16_t expected_wave[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        A,
        S,
        S,
        U,
        U,
        M,
        A,
        M,
        U,
        U,
        S,
        S,
        A,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_wave ) );

    // Two white keys, with the held black key overpainting both upper edges.
    // Small key heights intentionally avoid legend/border approximation.
    constexpr uint16_t W = 0xffdf, K = 0x2146;
    screen( 10, 4 );
    pixels.assign( 40, U );

    PocketGUIPianoKeyboard piano( { 1, 1, 8, 2 } );
    assert( piano.set_range( 60, 62 ) );
    piano.set_legends( false );
    assert( piano.press( 1, 61 ) );
    piano.render( c );

    const uint16_t expected_held[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        W,
        W,
        W,
        A,
        A,
        W,
        W,
        W,
        U,
        U,
        W,
        W,
        W,
        W,
        W,
        W,
        W,
        W,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_held ) );
    assert( piano.release( 1 ) );
    piano.render( c );

    const uint16_t expected_released[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        W,
        W,
        W,
        K,
        K,
        W,
        W,
        W,
        U,
        U,
        W,
        W,
        W,
        W,
        W,
        W,
        W,
        W,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_released ) );

    // Six pixels of dynamic range: 2 green, 2 yellow, 1 red, 1 empty.
    // On clipping the trailing three pixels must all show danger.
    constexpr uint16_t G = 0x07e0, Y = 0xffe0, R = 0xf800;
    screen( 8, 4 );
    pixels.assign( 32, U );

    PocketGUILevelMeter meter( { 1, 1, 6, 2 } );
    meter.set_orientation( PocketGUIOrientation::Horizontal );
    meter.set_colors( G, Y, R );
    assert( meter.configure( { -6, 0, -4, -2, 0, 1, false } ) );
    assert( meter.update( 0, -1, false, 100 ) );
    meter.render( c );

    const uint16_t expected_meter[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        G,
        G,
        Y,
        Y,
        R,
        S,
        U,
        U,
        G,
        G,
        Y,
        Y,
        R,
        S,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_meter ) );
    assert( meter.update( 0, -1, true, 101 ) );
    meter.render( c );

    const uint16_t expected_clipped[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        G,
        G,
        Y,
        R,
        R,
        R,
        U,
        U,
        G,
        G,
        Y,
        R,
        R,
        R,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_clipped ) );

    // The smallest complete cell still leaves its bottom and right separator.
    screen( 12, 12 );

    PocketGUIDataGrid grid( { 0, 0, 12, 12 } );
    grid.set_geometry( 12, 12, 0, 0 );
    grid.model().dimensions( 1, 1 );
    assert( grid.model().select( { 0, 0 } ) );
    grid.set_focused( true );
    grid.render( c );

    const uint16_t expected_grid[] = {
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        A,
        S,
        S,
        S,
        S,
        S,
        S,
        S,
        S,
        S,
        S,
        S,
        S,
        S,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_grid ) );

    // Below the minimum knob size the fallback is a bounded surface rectangle.
    screen( 5, 5 );
    pixels.assign( 25, U );

    PocketGUIKnob knob( { 1, 1, 3, 3 } );
    knob.render( c );

    const uint16_t expected_knob[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        S,
        S,
        S,
        U,
        U,
        S,
        S,
        S,
        U,
        U,
        S,
        S,
        S,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_knob ) );
    knob.set_focused( true );
    knob.render( c );

    const uint16_t expected_focused_knob[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        A,
        A,
        A,
        U,
        U,
        A,
        S,
        A,
        U,
        U,
        A,
        A,
        A,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert(
        graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_focused_knob ) );
    knob.set_enabled( false );
    knob.render( c );
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected_knob ) );
}

static void test_existing_knob( PocketOSAppContext& c ) {
    screen( 240, 135 );

    PocketGUIKnob k( { 0, 0, 100, 100 } );
    k.set_label( "GAIN", "50%" );
    k.set_value( 0.5f );
    k.render( c );
    assert( k.event( c, input( PocketOSEventType::DragStart, 20, 20 ) ) );
    assert( k.event( c, input( PocketOSEventType::Tap, 20, 20 ) ) );
    assert( !k.event( c, input( PocketOSEventType::DragEnd, 20, 20 ) ) );
    assert( k.value() > 0.59f && k.value() < 0.61f );
    assert( k.event( c, input( PocketOSEventType::DragStart, 20, 20 ) ) );
    assert( k.event( c, input( PocketOSEventType::Drag, 30, 20 ) ) );
    assert( k.event( c, input( PocketOSEventType::Tap, 30, 20 ) ) );
    assert( !k.event( c, input( PocketOSEventType::DragEnd, 30, 20 ) ) );
    assert( k.value() > 0.69f && k.value() < 0.71f );
}

struct KnobLog {
    unsigned changes = 0;
    float value = 0;
};

static void knob_change( PocketOSAppContext&, float value, void* user ) {
    auto& log = *static_cast<KnobLog*>( user );
    ++log.changes;
    log.value = value;
}

static void test_configured_knob( PocketOSAppContext& c ) {
    screen( 240, 135 );

    PocketGUIKnob k( { 10, 10, 100, 100 } );
    KnobLog log{};

    k.set_callback( knob_change, &log );
    assert( k.configure( -10, 10, 3, -4 ) );
    assert( k.domain_value() == -4 && log.changes == 0 );
    assert( !k.configure( 10, 0, 1, 1 ) && k.domain_value() == -4 );
    assert( !k.configure( 0, 10, -1, 1 ) && !k.configure( 0, 1, 1e-12f, 0 ) );
    assert( !k.configure( 0, 10, 0, 5, KnobMapping::Logarithmic ) );
    assert( !k.event( c, input( PocketOSEventType::KeyRight ) ) );
    k.set_focused( true );
    k.render( c );
    assert( k.event( c, input( PocketOSEventType::KeyRight ) ) && log.changes == 1 && log.value == -1 );
    assert( k.event( c, input( PocketOSEventType::KeyActivate ) ) && log.changes == 2 && log.value == -4 );
    k.set_domain_value( 10 );
    assert( k.value() == 1 && log.changes == 2 );
    assert( k.event( c, input( PocketOSEventType::KeyRight ) ) && log.changes == 2 );
    assert( k.event( c, input( PocketOSEventType::KeyLeft ) ) && log.value == 8 );
    assert( k.event( c, input( PocketOSEventType::KeyRight ) ) && log.value == 10 );
    assert( k.event( c, input( PocketOSEventType::Tap, 20, 20 ) ) && log.value == -10 );
    assert( k.event( c, input( PocketOSEventType::DragStart, 20, 20 ) ) && k.dragging() );
    k.set_enabled( false );
    assert( !k.dragging() );
    assert( !k.event( c, input( PocketOSEventType::Drag, 110, 20 ) ) );
    assert( !k.event( c, input( PocketOSEventType::KeyRight ) ) );
    k.render( c );
    k.set_enabled( true );
    assert( k.event( c, input( PocketOSEventType::KeyEscape ) ) );
    assert( !k.event( c, input( PocketOSEventType::KeyRight ) ) );
    assert( k.event( c, input( PocketOSEventType::DragStart, 20, 20 ) ) );
    k.set_visible( false );
    assert( !k.dragging() && !k.event( c, input( PocketOSEventType::Tap, 20, 20 ) ) );
    k.set_visible( true );

    const auto changes = log.changes;
    assert( k.configure( 10, 1000, 0, 100, KnobMapping::Logarithmic ) );
    assert( k.value() > 0.499f && k.value() < 0.501f && k.domain_value() == 100 );
    k.set_value( 0.5f );
    assert( k.domain_value() > 99.99f && k.domain_value() < 100.01f );
    k.set_value( 0 );
    assert( k.domain_value() == 10 );
    k.set_value( 1 );
    assert( k.domain_value() == 1000 );
    k.reset();
    assert( k.domain_value() == 100 && log.changes == changes );

    // Dense normalized drag on a stepped control must not emit a callback
    // until the quantized value changes; stationary Tap + DragEnd is one action.
    assert( k.configure( 0, 100, 25, 0 ) );
    assert( k.event( c, input( PocketOSEventType::DragStart, 20, 20 ) ) );
    assert( k.event( c, input( PocketOSEventType::Drag, 21, 20 ) ) && log.changes == changes );
    assert( k.event( c, input( PocketOSEventType::Drag, 40, 20 ) ) && log.value == 25 );
    assert( k.event( c, input( PocketOSEventType::DragEnd, 40, 20 ) ) && log.changes == changes + 1 );
    assert( k.event( c, input( PocketOSEventType::DragStart, 20, 20 ) ) );
    assert( k.event( c, input( PocketOSEventType::Tap, 20, 20 ) ) && log.value == 50 );
    assert( !k.event( c, input( PocketOSEventType::DragEnd, 20, 20 ) ) && log.changes == changes + 2 );
}

static void toggle_contract( PocketOSAppContext& c ) {
    for ( int w : { 17, 35, 94, 180 } )
        for ( int h : { 11, 36, 108, 172 } ) {
            screen( w, h );

            PocketGUIToggle toggle( { 0, 0, w, h }, false );
            clock_ms = 0;
            animations = true;
            toggle.render( c );
            assert( toggle.event( c, input( PocketOSEventType::Tap, w / 2, h / 2 ) ) );

            for ( clock_ms = 0; clock_ms <= 180; clock_ms += 15 )
                toggle.render( c );

            assert( toggle.value() && !toggle.model().moving() );
            assert( toggle.event( c, input( PocketOSEventType::Tap, w / 2, h / 2 ) ) );
            clock_ms += 30;
            toggle.render( c );
            animations = false;
            toggle.render( c );
            assert( !toggle.value() && !toggle.model().moving() );
        }
    animations = true;
}

int main() {
    PocketOSAppContext c( nullptr, "TEST" );
    test_graphical_fixtures( c );
    test_existing_knob( c );
    test_configured_knob( c );
    test_waveform( c );
    test_piano( c );
    test_meters( c );
    test_grid( c );
    test_text_model();
    test_text_view( c );
    assert( invalidations > 0 );
    toggle_contract( c );
    std::puts(
        "POCKETGUI Toggle, Knob, WaveformView, PianoKeyboard, LevelMeter, DataGrid, TextView and RGB565 recorder fixtures PASS" );
}
