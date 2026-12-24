//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - gui models
//

#pragma once
// Includes
#include <stdint.h>
#include <stddef.h>

namespace pocketos {

// Bounded, uniformly distributed min/max bins over [0,total_frames).
// The caller owns the bin data. No audio backend or sample decoding.
struct WaveformPeak {
    int16_t low = 0, high = 0;
};

struct WaveformRange {
    uint32_t start = 0, end = 0;
};

// Build uniform, exact min/max bins over [0,frames). Fixed caller-owned
// output, one pass over the interleaved audio (all channels are included).
inline bool build_waveform_peaks( const int16_t* samples, size_t sample_count, uint32_t frames,
    uint8_t channels, WaveformPeak* bins, size_t count ) {
    if ( !samples || !bins || !frames || !channels || !count || count > frames ||
        uint64_t( frames ) * channels > sample_count )
        return false;

    uint32_t start = 0;

    for ( size_t b = 0; b < count; ++b ) {
        const auto end = uint32_t( uint64_t( b + 1 ) * frames / count );
        int16_t lo = 32767, hi = -32768;

        for ( size_t i = size_t( start ) * channels; i < size_t( end ) * channels; ++i ) {
            const auto v = samples[i];
            if ( v < lo ) lo = v;
            if ( v > hi ) hi = v;
        }

        bins[b] = { lo, hi };
        start = end;
    }

    return true;
}

class WaveformModel {
public:
    static constexpr size_t max_peaks = 4096;

    bool set_data( const WaveformPeak* bins, size_t count, uint32_t frames, uint32_t rate ) {
        if ( !bins || !count || count > max_peaks || count > frames || !rate ) return false;

        for ( size_t i = 0; i < count; ++i )
            if ( bins[i].low > bins[i].high ) return false;

        bins_ = bins;
        count_ = count;
        frames_ = frames;
        rate_ = rate;
        trim_ = view_ = { 0, frames };
        playhead_ = 0;
        has_playhead_ = false;
        return true;
    }

    void clear() { *this = WaveformModel{}; }

    bool available() const { return bins_ != nullptr; }

    uint32_t frames() const { return frames_; }

    size_t peak_count() const { return count_; }

    uint32_t rate() const { return rate_; }

    float normalized( uint32_t frame ) const {
        return frames_ ? float( frame > frames_ ? frames_ : frame ) / float( frames_ ) : 0;
    }

    WaveformRange trim() const { return trim_; }

    WaveformRange view() const { return view_; }

    bool set_trim( WaveformRange r ) {
        if ( !valid( r ) ) return false;
        trim_ = r;
        return true;
    }

    bool set_view( WaveformRange r ) {
        if ( !valid( r ) ) return false;
        view_ = r;
        return true;
    }

    bool set_playhead( uint32_t frame ) {
        if ( !available() || frame > frames_ ) return false;
        playhead_ = frame;
        has_playhead_ = true;
        return true;
    }

    void clear_playhead() { has_playhead_ = false; }

    bool playhead( uint32_t& frame ) const {
        if ( !has_playhead_ ) return false;
        frame = playhead_;
        return true;
    }

    bool move_marker( bool end, uint32_t frame ) {
        if ( !available() ) return false;

        const auto old = trim_;

        if ( end )
            trim_.end = frame <= trim_.start ? trim_.start + 1 : frame > frames_ ? frames_ : frame;
        else
            trim_.start = frame >= trim_.end ? trim_.end - 1 : frame;

        return old.start != trim_.start || old.end != trim_.end;
    }

    uint32_t frame_at( int x, int width ) const {
        if ( !available() || width <= 1 ) return view_.start;
        if ( x <= 0 ) return view_.start;
        if ( x >= width - 1 ) return view_.end;
        return view_.start +
            uint32_t( uint64_t( view_.end - view_.start ) * unsigned( x ) / unsigned( width - 1 ) );
    }

    int pixel_at( uint32_t frame, int width ) const {
        if ( !available() || width <= 1 || frame <= view_.start ) return 0;
        if ( frame >= view_.end ) return width - 1;
        return int( uint64_t( frame - view_.start ) * unsigned( width - 1 ) / ( view_.end - view_.start ) );
    }

    bool peak_at( int x, int width, WaveformPeak& out ) const {
        if ( !available() || width <= 0 || x < 0 || x >= width ) return false;

        // A full view with one bin per pixel is already raster-resolution
        // min/max data. No divisions, no adjacent-bin smearing.
        if ( view_.start == 0 && view_.end == frames_ && size_t( width ) == count_ ) {
            out = bins_[x];
            return true;
        }

        const uint64_t span = view_.end - view_.start;
        const uint64_t a = view_.start + span * unsigned( x ) / unsigned( width );
        const uint64_t b = view_.start + span * unsigned( x + 1 ) / unsigned( width );

        // The source bins use floor(i*frames/count) boundaries, so find
        // the first bin whose *end* exceeds the pixel's first frame.
        size_t first = size_t( ( ( a + 1 ) * count_ - 1 ) / frames_ );
        size_t last = size_t( ( b * count_ + frames_ - 1 ) / frames_ );

        if ( first >= count_ ) first = count_ - 1;
        if ( last <= first ) last = first + 1;
        if ( last > count_ ) last = count_;

        WaveformPeak peak = bins_[first];

        for ( size_t i = first + 1; i < last; ++i ) {
            if ( bins_[i].low < peak.low ) peak.low = bins_[i].low;
            if ( bins_[i].high > peak.high ) peak.high = bins_[i].high;
        }

        out = peak;
        return true;
    }

private:

    bool valid( WaveformRange r ) const { return available() && r.start < r.end && r.end <= frames_; }

    const WaveformPeak* bins_ = nullptr;
    size_t count_ = 0;
    uint32_t frames_ = 0, rate_ = 0, playhead_ = 0;
    WaveformRange trim_{}, view_{};
    bool has_playhead_ = false;
};

// A read-only document, measured a glyph at a time by the caller. The
// immutable source is borrowed (not necessarily NUL-terminated). Only one
// fixed-size display line is copied; no per-document line index or heap.
using TextViewMeasureFn = int ( * )( void* user, char glyph );

class TextViewModel {
public:
    static constexpr size_t max_document_bytes = 128u * 1024u;
    static constexpr size_t line_capacity = 256;

    bool set_text( const char* bytes, size_t length ) {
        if ( length > max_document_bytes || ( !bytes && length ) ) return false;
        bytes_ = bytes;
        length_ = length;
        return true;
    }

    void clear() {
        bytes_ = nullptr;
        length_ = 0;
    }

    size_t length() const { return length_; }

    // Return the next source byte, consuming explicit CR/LF boundaries and
    // wrap separators. Output is always terminated and fits the measured
    // width. Unsupported Unicode is represented by one ASCII replacement.
    size_t next_line( size_t offset, int width, TextViewMeasureFn measure, void* user,
        char ( &line )[line_capacity] ) const;
    size_t line_start( size_t offset, int width, TextViewMeasureFn measure, void* user ) const;
    size_t previous_line( size_t offset, int width, TextViewMeasureFn measure, void* user ) const;
    // Earliest needed hard-line boundary when searching backward. A view
    // can start from a nearer previously measured line checkpoint instead.
    size_t previous_search_start( size_t offset ) const;

private:

    struct Glyph {
        char value;
        size_t next;
        bool newline;
    };

    Glyph glyph_at( size_t offset ) const;
    static char display_glyph( uint32_t codepoint );
    size_t paragraph_start( size_t offset ) const;
    const char* bytes_ = nullptr;
    size_t length_ = 0;
};

// MIDI-numbered piano geometry with accurate white-key spacing and
// black-key hit-test priority. The component owns no synthesizer.
struct PianoKeyRect {
    int x = 0, y = 0, w = 0, h = 0;
};

using PianoNoteFn = void ( * )( void* user, uint32_t token, uint8_t note, bool pressed );

class PianoKeyboardModel {
public:
    static constexpr unsigned max_held = 8;

    PianoKeyboardModel() = default;

    PianoKeyboardModel( const PianoKeyboardModel& ) = delete;

    PianoKeyboardModel& operator=( const PianoKeyboardModel& ) = delete;

    static bool black( unsigned note ) {
        const unsigned n = note % 12;
        return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
    }

    void set_callback( PianoNoteFn fn, void* user ) {
        cancel();
        callback_ = fn;
        user_ = user;
    }

    bool set_range( unsigned first, unsigned last ) {
        if ( first > last || last > 127 || white_before( last + 1 ) == white_before( first ) ) return false;
        cancel();
        first_ = uint8_t( first );
        last_ = uint8_t( last );
        focus_ = first_;
        return true;
    }

    unsigned first() const { return first_; }

    unsigned last() const { return last_; }

    unsigned focus() const { return focus_; }

    void move_focus( int direction ) {
        if ( direction < 0 && focus_ > first_ ) --focus_;
        if ( direction > 0 && focus_ < last_ ) ++focus_;
    }

    bool focus_note( unsigned note ) {
        if ( note < first_ || note > last_ ) return false;
        focus_ = uint8_t( note );
        return true;
    }

    bool key_rect( unsigned n, int width, int height, PianoKeyRect& out ) const {
        if ( n < first_ || n > last_ || height <= 0 ) return false;

        const unsigned total = white_before( last_ + 1 ) - white_before( first_ );
        if ( width < int( total ) ) return false;

        const int index = int( white_before( n ) - white_before( first_ ) );
        const int x = int( int64_t( index ) * width / total );
        int l = x, r = 0, h = height;

        if ( black( n ) ) {
            // Black key centered on a white-key boundary, clipped at both ends.
            const int half = int( int64_t( width / int( total ) ) * 3 / 10 );
            if ( half < 1 ) return false;
            l = x - half;

            const int64_t right = int64_t( x ) + half;
            r = right > width ? width : int( right );
            h = int( int64_t( height ) * 3 / 5 );
            if ( l < 0 ) l = 0;
        } else
            r = int( int64_t( index + 1 ) * width / total );

        if ( r <= l || h <= 0 ) return false;
        out = { l, 0, r - l, h };
        return true;
    }

    int hit( int x, int y, int width, int height ) const {
        if ( x < 0 || y < 0 || x >= width || y >= height ) return -1;

        for ( unsigned pass = 0; pass < 2; ++pass )
            for ( unsigned n = first_; n <= last_; ++n ) {
                if ( black( n ) != ( pass == 0 ) ) continue;

                PianoKeyRect r{};

                if ( key_rect( n, width, height, r ) && x >= r.x && x < r.x + r.w && y < r.h )
                    return int( n );
            }

        return -1;
    }

    bool held( unsigned pitch ) const {
        for ( const auto& v : held_ )
            if ( v.token && v.note == pitch ) return true;
        return false;
    }

    bool press( uint32_t token, unsigned pitch ) {
        if ( !token || pitch < first_ || pitch > last_ ) return false;

        Held* slot = nullptr;

        for ( auto& v : held_ ) {
            if ( v.token == token ) {
                if ( v.note == pitch ) return true;
                release( token );
                slot = &v;
                break;
            }
            if ( !slot && !v.token ) slot = &v;
        }

        if ( !slot ) return false;
        *slot = { token, uint8_t( pitch ) };
        focus_ = uint8_t( pitch );
        if ( callback_ ) callback_( user_, token, uint8_t( pitch ), true );
        return true;
    }

    bool release( uint32_t token ) {
        if ( !token ) return false;

        for ( auto& v : held_ )
            if ( v.token == token ) {
                const auto pitch = v.note;
                v = {};
                if ( callback_ ) callback_( user_, token, pitch, false );
                return true;
            }

        return false;
    }

    void cancel() {
        for ( auto& v : held_ )
            if ( v.token ) release( v.token );
    }

private:

    static unsigned white_before( unsigned note ) {
        const unsigned octave = note / 12;
        unsigned n = octave * 7;

        for ( unsigned i = 0; i < note % 12; ++i )
            if ( !black( i ) ) ++n;

        return n;
    }

    struct Held {
        uint32_t token = 0;
        uint8_t note = 0;
    };

    Held held_[max_held]{};
    unsigned first_ = 48, last_ = 72, focus_ = 48;
    PianoNoteFn callback_ = nullptr;
    void* user_ = nullptr;
};

// Scale is caller-defined signed integer units (e.g. centidBFS).
// Clip is explicit measurement metadata, not inferred from display scaling.
struct LevelMeterScale {
    int32_t minimum = -9600, maximum = 0, warning = -1200, danger = -300;
    uint32_t hold_ms = 500, decay_units_per_second = 2400;
    bool show_peak = true;
};

class LevelMeterModel {
public:

    bool configure( LevelMeterScale scale ) {
        if ( scale.minimum >= scale.maximum || scale.warning < scale.minimum ||
            scale.danger < scale.warning || scale.danger > scale.maximum || scale.hold_ms > 0x7fffffffu )
            return false;

        scale_ = scale;
        clear();
        return true;
    }

    LevelMeterScale scale() const { return scale_; }

    void clear() {
        available_ = clip_ = false;
        level_ = peak_ = scale_.minimum;
        peak_ms_ = 0;
    }

    void update( int32_t value, bool clip, uint32_t now ) {
        const int32_t v = clamp( value );

        if ( !available_ || v >= peak_at( now ) ) {
            peak_ = v;
            peak_ms_ = now;
        }

        available_ = true;
        level_ = v;
        clip_ |= clip;
    }

    bool available() const { return available_; }

    bool clipped() const { return available_ && clip_; }

    int32_t level() const { return level_; }

    void reset_peak( uint32_t now ) {
        peak_ = level_;
        peak_ms_ = now;
        clip_ = false;
    }

    int32_t peak_at( uint32_t now ) const {
        if ( !available_ || !scale_.show_peak ) return level_;

        const uint32_t elapsed = now - peak_ms_; // unsigned monotonic wrap
        if ( elapsed > 0x7fffffffu || elapsed <= scale_.hold_ms ) return peak_ > level_ ? peak_ : level_;

        const uint64_t drop = uint64_t( elapsed - scale_.hold_ms ) * scale_.decay_units_per_second / 1000u;
        const uint64_t range = uint64_t( int64_t( peak_ ) - scale_.minimum );
        const int32_t p = drop >= range ? scale_.minimum : int32_t( int64_t( peak_ ) - int64_t( drop ) );

        return p > level_ ? p : level_;
    }

    unsigned pixels( int32_t value, unsigned length ) const {
        const uint64_t pos = uint64_t( int64_t( clamp( value ) ) - scale_.minimum );
        const uint64_t range = uint64_t( int64_t( scale_.maximum ) - scale_.minimum );
        return unsigned( pos * length / range );
    }

private:

    int32_t clamp( int32_t v ) const {
        return v < scale_.minimum ? scale_.minimum : v > scale_.maximum ? scale_.maximum : v;
    }

    LevelMeterScale scale_{};
    bool available_ = false, clip_ = false;
    int32_t level_ = -9600, peak_ = -9600;
    uint32_t peak_ms_ = 0;
};

struct DataGridCell {
    uint32_t row = UINT32_MAX, column = UINT32_MAX;

    bool operator==( DataGridCell o ) const { return row == o.row && column == o.column; }

    bool operator!=( DataGridCell o ) const { return !( *this == o ); }
};

class DataGridModel {
public:

    void dimensions( uint32_t rows, uint32_t columns ) {
        rows_ = rows;
        columns_ = columns;
        if ( !valid( selection_ ) ) selection_ = {};
        scroll( top_, left_ );
        reveal();
    }

    void viewport( uint32_t rows, uint32_t columns ) {
        if ( rows == visible_rows_ && columns == visible_columns_ ) return;
        visible_rows_ = rows;
        visible_columns_ = columns;
        scroll( top_, left_ );
        reveal();
    }

    uint32_t rows() const { return rows_; }

    uint32_t columns() const { return columns_; }

    uint32_t top() const { return top_; }

    uint32_t left() const { return left_; }

    uint32_t visible_rows() const { return min( visible_rows_, rows_ - top_ ); }

    uint32_t visible_columns() const { return min( visible_columns_, columns_ - left_ ); }

    bool valid( DataGridCell c ) const { return c.row < rows_ && c.column < columns_; }

    DataGridCell selection() const { return selection_; }

    bool select( DataGridCell c ) {
        if ( !valid( c ) ) return false;
        selection_ = c;
        reveal();
        return true;
    }

    void clear_selection() { selection_ = {}; }

    void scroll( uint32_t row, uint32_t column ) {
        const uint32_t max_top = rows_ > visible_rows_ ? rows_ - visible_rows_ : 0;
        const uint32_t max_left = columns_ > visible_columns_ ? columns_ - visible_columns_ : 0;

        top_ = min( row, max_top );
        left_ = min( column, max_left );
    }

    void scroll_by( int64_t row, int64_t column ) { scroll( offset( top_, row ), offset( left_, column ) ); }

    bool move( int row, int column ) {
        if ( !rows_ || !columns_ ) return false;

        const auto s = valid( selection_ ) ? selection_ : DataGridCell{ 0, 0 };
        return select(
            { min( offset( s.row, row ), rows_ - 1 ), min( offset( s.column, column ), columns_ - 1 ) } );
    }

    bool cell( uint32_t row, uint32_t column, DataGridCell& out ) const {
        if ( row >= visible_rows() || column >= visible_columns() ) return false;
        out = { top_ + row, left_ + column };
        return true;
    }

private:

    static uint32_t min( uint32_t a, uint32_t b ) { return a < b ? a : b; }

    static uint32_t offset( uint32_t value, int64_t delta ) {
        if ( delta < 0 ) {
            const uint64_t magnitude = uint64_t( -( delta + 1 ) ) + 1;
            return magnitude > value ? 0 : value - uint32_t( magnitude );
        }

        const uint64_t sum = uint64_t( value ) + uint64_t( delta );
        return sum > UINT32_MAX ? UINT32_MAX : uint32_t( sum );
    }

    void reveal() {
        if ( !valid( selection_ ) || !visible_rows_ || !visible_columns_ ) return;
        if ( selection_.row < top_ ) top_ = selection_.row;
        if ( selection_.row - top_ >= visible_rows_ ) top_ = selection_.row - visible_rows_ + 1;
        if ( selection_.column < left_ ) left_ = selection_.column;
        if ( selection_.column - left_ >= visible_columns_ ) left_ = selection_.column - visible_columns_ + 1;
    }

    uint32_t rows_ = 0, columns_ = 0, visible_rows_ = 0, visible_columns_ = 0, top_ = 0, left_ = 0;
    DataGridCell selection_{};
};
} // namespace pocketos
