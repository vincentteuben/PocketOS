//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - gui
//

#pragma once

// Includes
#include "pocketos/app.h"
#include "pocketos/knob_model.h"
#include "pocketos/gui_models.h"
#include "pocketos/toggle_model.h"

namespace pocketos {

struct PocketGUIRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    bool contains( int px, int py ) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

enum class PocketGUIAlign : uint8_t {
    NorthWest,
    North,
    NorthEast,
    West,
    Center,
    East,
    SouthWest,
    South,
    SouthEast
};

enum class PocketGUITextAlign : uint8_t { Left, Center, Right };

class PocketGUIObject {
public:

    explicit PocketGUIObject( PocketGUIRect bounds = {} ) : bounds_( bounds ) {}

    virtual ~PocketGUIObject() = default;

    virtual void render( PocketOSAppContext& context ) = 0;

    virtual bool event( PocketOSAppContext&, const PocketOSEvent& ) { return false; }

    void set_bounds( PocketGUIRect bounds ) { bounds_ = bounds; }

    PocketGUIRect bounds() const { return bounds_; }

    void set_visible( bool visible ) { visible_ = visible; }

    bool visible() const { return visible_; }

protected:
    PocketGUIRect bounds_;
    bool visible_ = true;
};

class PocketGUIContainer final : public PocketGUIObject {
public:
    static constexpr int MAX_CHILDREN = 12;

    explicit PocketGUIContainer( PocketGUIRect bounds = {} ) : PocketGUIObject( bounds ) {}

    bool add_child( PocketGUIObject& object, int x_padding = 0, int y_padding = 0,
        PocketGUIAlign align = PocketGUIAlign::Center );
    void layout();
    void render( PocketOSAppContext& context ) override;
    bool event( PocketOSAppContext& context, const PocketOSEvent& event ) override;

    int child_count() const { return child_count_; }

private:

    struct Child {
        PocketGUIObject* object = nullptr;
        int x_padding = 0;
        int y_padding = 0;
        PocketGUIAlign align = PocketGUIAlign::Center;
    };

    Child children_[MAX_CHILDREN] = {};
    int child_count_ = 0;
};

class PocketGUILabel final : public PocketGUIObject {
public:

    PocketGUILabel( PocketGUIRect bounds, const char* text, PocketOSTextSize size, uint16_t color,
        PocketGUITextAlign align = PocketGUITextAlign::Left )
        : PocketGUIObject( bounds ), text_( text ), size_( size ), color_( color ), align_( align ) {}

    void render( PocketOSAppContext& context ) override;

    void set_text( const char* text ) { text_ = text; }

private:
    const char* text_ = nullptr;
    PocketOSTextSize size_ = PocketOSTextSize::Normal;
    uint16_t color_ = 0;
    PocketGUITextAlign align_ = PocketGUITextAlign::Left;
};

using PocketGUIActionFn = void ( * )( PocketOSAppContext&, void* user );
using PocketGUIValueFn = void ( * )( PocketOSAppContext&, float value, void* user );

class PocketGUIButton final : public PocketGUIObject {
public:

    PocketGUIButton(
        PocketGUIRect bounds, const char* label, PocketGUIActionFn action = nullptr, void* user = nullptr )
        : PocketGUIObject( bounds ), label_( label ), action_( action ), user_( user ) {}

    void render( PocketOSAppContext& context ) override;
    bool event( PocketOSAppContext& context, const PocketOSEvent& event ) override;

    void set_selected( bool selected ) { selected_ = selected; }

private:
    const char* label_ = nullptr;
    PocketGUIActionFn action_ = nullptr;
    void* user_ = nullptr;
    bool selected_ = false;
};

// Shared native rounded fill. The caller supplies the actual surface color
// behind the corners, so antialiasing works on either theme or on a card.
void gui_rounded_fill(
    PocketOSAppContext& context, PocketGUIRect bounds, int radius, uint16_t ink, uint16_t behind );

// Original Silk notification pill. Timing and queue ownership stay with the
// caller; this reusable component only paints the current presentation.
class PocketGUIToast final {
public:
    static PocketGUIRect screen_bounds( int width, int height, bool below_actions );
    // Expired/invalid presentations paint nothing. Pass age in milliseconds.
    void render( PocketOSAppContext& context, PocketGUIRect bounds, const char* message, uint16_t accent,
        uint32_t age, uint32_t duration ) const;
};

class PocketGUIToggle final : public PocketGUIObject {
public:

    PocketGUIToggle( PocketGUIRect bounds = {}, bool value = false, PocketGUIValueFn changed = nullptr,
        void* user = nullptr )
        : PocketGUIObject( bounds ), model_( value ), changed_( changed ), user_( user ) {}

    void render( PocketOSAppContext& context ) override;
    void render_on( PocketOSAppContext& context, uint16_t behind );
    bool event( PocketOSAppContext& context, const PocketOSEvent& event ) override;

    bool value() const { return model_.value(); }

    const ToggleModel& model() const { return model_; }

    // Programmatic synchronization never fires the user callback. Passing
    // animate=false resets immediately (e.g. on load or recycling a row).
    void set_value( PocketOSAppContext& context, bool value, bool animate = true );

private:
    ToggleModel model_;
    PocketGUIValueFn changed_ = nullptr;
    void* user_ = nullptr;
};

class PocketGUIChoice final : public PocketGUIObject {
public:
    static constexpr int MAX_OPTIONS = 6;

    PocketGUIChoice( PocketGUIRect bounds, const char* const* options, int option_count, int selected,
        PocketGUIValueFn changed = nullptr, void* user = nullptr )
        : PocketGUIObject( bounds ), options_( options ),
          option_count_( option_count > MAX_OPTIONS ? MAX_OPTIONS : option_count ), selected_( selected ),
          changed_( changed ), user_( user ) {}

    void render( PocketOSAppContext& context ) override;
    bool event( PocketOSAppContext& context, const PocketOSEvent& event ) override;

    int selected() const { return selected_; }

private:
    PocketGUIRect option_bounds( int index ) const;

    const char* const* options_ = nullptr;
    int option_count_ = 0;
    int selected_ = 0;
    PocketGUIValueFn changed_ = nullptr;
    void* user_ = nullptr;
};

class PocketGUISlider final : public PocketGUIObject {
public:

    PocketGUISlider( PocketGUIRect bounds, float value, float minimum, float maximum, float step,
        PocketGUIValueFn changed = nullptr, void* user = nullptr )
        : PocketGUIObject( bounds ), value_( value ), minimum_( minimum ), maximum_( maximum ), step_( step ),
          changed_( changed ), user_( user ) {}

    void render( PocketOSAppContext& context ) override;
    bool event( PocketOSAppContext& context, const PocketOSEvent& event ) override;

    float value() const { return value_; }

private:
    float normalized() const;
    float value_from_x( int x ) const;

    float value_ = 0.0f;
    float minimum_ = 0.0f;
    float maximum_ = 1.0f;
    float step_ = 0.0f;
    PocketGUIValueFn changed_ = nullptr;
    void* user_ = nullptr;
};

// Reusable rotary component. The original normalized interface remains
// compatible; callers can opt into a numeric domain and user-change callback.
// The controller owns display strings, focus and widget lifetime.
class PocketGUIKnob final : public PocketGUIObject {
public:

    explicit PocketGUIKnob( PocketGUIRect bounds = {} ) : PocketGUIObject( bounds ) {}

    void set_value( float value ) {
        if ( !model_.dragging() ) model_.set( value );
    }

    float value() const { return model_.value(); }

    bool configure(
        float minimum, float maximum, float step, float initial, KnobMapping mapping = KnobMapping::Linear ) {
        return model_.configure( minimum, maximum, step, initial, mapping );
    }

    float domain_value() const { return model_.domain_value(); }

    void set_domain_value( float value ) {
        if ( !model_.dragging() ) model_.set_domain( value );
    }

    void reset() { model_.reset(); }

    void set_callback( PocketGUIValueFn changed, void* user ) {
        changed_ = changed;
        user_ = user;
    }

    void set_enabled( bool enabled ) {
        enabled_ = enabled;
        if ( !enabled ) cancel();
    }

    void set_focused( bool focused ) {
        focused_ = focused;
        if ( !focused ) cancel();
    }

    void set_visible( bool visible ) {
        if ( !visible ) cancel();
        PocketGUIObject::set_visible( visible );
    }

    void set_label( const char* label, const char* display ) {
        label_ = label;
        display_ = display;
    }

    void cancel() { model_.end(); }

    bool dragging() const { return model_.dragging(); }

    void render( PocketOSAppContext& context ) override;
    bool event( PocketOSAppContext& context, const PocketOSEvent& event ) override;

private:
    PocketGUIKnobModel model_{};
    const char* label_ = nullptr;
    const char* display_ = nullptr;
    PocketGUIValueFn changed_ = nullptr;
    void* user_ = nullptr;
    bool enabled_ = true, focused_ = false;
};

// Read-only multiline document view. The controller retains the text storage
// and calls set_text only when replacing the document. Font size/geometry
// changes reflow around the current reading position. No file/network I/O.
class PocketGUITextView final : public PocketGUIObject {
public:

    explicit PocketGUITextView( PocketGUIRect bounds = {} ) : PocketGUIObject( bounds ) {}

    bool set_text( const char* bytes, size_t length );
    void clear();

    void set_text_size( PocketOSTextSize size ) {
        if ( size_ != size ) {
            size_ = size;
            cancel();
        }
    }

    void set_background( uint16_t color ) {
        background_ = color;
        custom_background_ = true;
    }

    void use_theme_background() { custom_background_ = false; }

    void set_enabled( bool enabled ) {
        if ( enabled_ != enabled ) {
            enabled_ = enabled;
            cancel();
        }
    }

    void set_focused( bool focused ) {
        if ( focused_ != focused ) {
            focused_ = focused;
            cancel();
        }
    }

    void set_visible( bool visible ) {
        if ( !visible ) cancel();
        PocketGUIObject::set_visible( visible );
    }

    void cancel() { dragging_ = false; }

    bool at_start() const { return top_ == 0; }

    bool at_end( PocketOSAppContext& );

    size_t position() const { return top_; }

    bool scroll_lines( PocketOSAppContext&, int lines );
    bool page( PocketOSAppContext&, int direction );
    void render( PocketOSAppContext& ) override;
    bool event( PocketOSAppContext&, const PocketOSEvent& ) override;

private:

    struct Measure {
        PocketOSAppContext* context;
        PocketOSTextSize size;
    };

    static int measure( void* user, char glyph );
    bool layout( PocketOSAppContext& );
    size_t next( Measure&, size_t ) const;
    size_t end( Measure& ) const;
    void clear_history();
    void remember( size_t );
    size_t previous( Measure& );
    TextViewModel model_{};
    size_t top_ = 0;
    // 64 recent offsets + one sparse checkpoint per 2 KiB of source.
    // On a cache miss the view refills the recent offsets from the nearest
    // valid checkpoint or hard paragraph boundary, not the whole document.
    static constexpr unsigned history_capacity = 64;
    static constexpr unsigned checkpoint_span = 2048;
    static constexpr unsigned checkpoint_count = TextViewModel::max_document_bytes / checkpoint_span;
    uint32_t history_[history_capacity] = {};
    uint32_t checkpoints_[checkpoint_count] = {};
    unsigned history_first_ = 0, history_count_ = 0;
    PocketOSTextSize size_ = PocketOSTextSize::Small;
    PocketOSTextSize laid_out_size_ = PocketOSTextSize::Small;
    int width_ = 0, font_height_ = 0, line_height_ = 0, rows_ = 0;
    int drag_x_ = 0, drag_y_ = 0, drag_applied_ = 0;
    uint16_t background_ = 0;
    bool custom_background_ = false, enabled_ = true, focused_ = false, dragging_ = false;
};

// Generic waveform UI; model data remains caller-owned and immutable while
// attached. The selection callback reports exact source frames [start,end).
using WaveformTrimFn = void ( * )( void* user, WaveformRange range );

class PocketGUIWaveformView final : public PocketGUIObject {
public:

    explicit PocketGUIWaveformView( PocketGUIRect bounds = {} ) : PocketGUIObject( bounds ) {}

    const WaveformModel& model() const { return model_; }

    bool set_data( const WaveformPeak* bins, size_t count, uint32_t frames, uint32_t rate ) {
        if ( !model_.set_data( bins, count, frames, rate ) ) return false;
        cancel();
        return true;
    }

    void clear() {
        model_.clear();
        cancel();
    }

    bool set_trim( WaveformRange range ) {
        if ( !model_.set_trim( range ) ) return false;
        cancel();
        return true;
    }

    bool set_view( WaveformRange range ) {
        if ( !model_.set_view( range ) ) return false;
        cancel();
        return true;
    }

    bool set_playhead( uint32_t frame ) { return model_.set_playhead( frame ); }

    void clear_playhead() { model_.clear_playhead(); }

    void set_focused( bool focused ) {
        focused_ = focused;
        if ( !focused ) cancel();
    }

    void set_callback( WaveformTrimFn fn, void* user ) {
        changed_ = fn;
        user_ = user;
    }

    void set_trim_enabled( bool enabled ) {
        trim_enabled_ = enabled;
        cancel();
    }

    void set_enabled( bool enabled ) {
        enabled_ = enabled;
        cancel();
    }

    void set_time_labels( bool enabled ) { time_labels_ = enabled; }

    void cancel() { dragging_ = false; }

    void render( PocketOSAppContext& ) override;
    bool event( PocketOSAppContext&, const PocketOSEvent& ) override;

private:
    PocketGUIRect plot( PocketOSAppContext& ) const;
    void change( PocketOSAppContext&, uint32_t frame );
    WaveformModel model_{};
    WaveformTrimFn changed_ = nullptr;
    void* user_ = nullptr;
    bool enabled_ = true, trim_enabled_ = true, time_labels_ = true, dragging_ = false, end_ = false,
         focused_ = false;
};

// A single PocketOSEvent pointer stream is supported by current SILK.
// Owners may feed additional nonzero external tokens via press/release;
// cancel on focus loss or before hiding via a base-object reference.
class PocketGUIPianoKeyboard final : public PocketGUIObject {
public:
    static constexpr uint32_t pointer_token = UINT32_MAX;
    static constexpr uint32_t key_token = UINT32_MAX - 1;

    explicit PocketGUIPianoKeyboard( PocketGUIRect bounds = {} ) : PocketGUIObject( bounds ) {}

    bool set_range( unsigned first, unsigned last ) {
        if ( !model_.set_range( first, last ) ) return false;
        pointer_active_ = false;
        return true;
    }

    void set_callback( PianoNoteFn fn, void* user ) {
        cancel();
        model_.set_callback( fn, user );
    }

    void set_legends( bool legends ) { legends_ = legends; }

    void set_focused( bool focused ) {
        focused_ = focused;
        if ( !focused ) cancel();
    }

    void set_enabled( bool enabled ) {
        if ( !enabled ) cancel();
        enabled_ = enabled;
    }

    void set_visible( bool visible ) {
        if ( !visible ) cancel();
        PocketGUIObject::set_visible( visible );
    }

    bool press( uint32_t token, unsigned pitch ) {
        return enabled_ && visible_ && token != pointer_token && token != key_token &&
            model_.press( token, pitch );
    }

    bool release( uint32_t token ) { return model_.release( token ); }

    void cancel() {
        pointer_active_ = false;
        model_.cancel();
    }

    const PianoKeyboardModel& model() const { return model_; }

    void render( PocketOSAppContext& ) override;
    bool event( PocketOSAppContext&, const PocketOSEvent& ) override;

private:
    PianoKeyboardModel model_{};
    bool enabled_ = true, legends_ = true, pointer_active_ = false, focused_ = false;
};

enum class PocketGUIOrientation : uint8_t { Horizontal, Vertical };

// Caller supplies already measured levels + a monotonic millisecond clock.
// One or two channels with independent measurements/peak state.
class PocketGUILevelMeter final : public PocketGUIObject {
public:

    explicit PocketGUILevelMeter( PocketGUIRect bounds = {} ) : PocketGUIObject( bounds ) {}

    bool configure( LevelMeterScale scale, unsigned channels = 1 );

    void set_orientation( PocketGUIOrientation orientation ) { orientation_ = orientation; }

    void set_labels( const char* min, const char* max ) {
        minimum_label_ = min;
        maximum_label_ = max;
    }

    void set_colors( uint16_t normal, uint16_t warning, uint16_t danger ) {
        normal_ = normal;
        warning_ = warning;
        danger_ = danger;
        custom_colors_ = true;
    }

    void use_theme_colors() { custom_colors_ = false; }

    void set_segmented( bool segmented ) { segmented_ = segmented; }

    bool update( unsigned channel, int32_t value, bool clip, uint32_t now_ms );

    void unavailable( unsigned channel ) {
        if ( channel < channels_ ) levels_[channel].clear();
    }

    void reset_peaks( uint32_t now_ms ) {
        for ( auto& channel : levels_ )
            channel.reset_peak( now_ms );
        now_ = now_ms;
    }

    bool tick( uint32_t now_ms );

    const LevelMeterModel* channel( unsigned index ) const {
        return index < channels_ ? &levels_[index] : nullptr;
    }

    void render( PocketOSAppContext& ) override;

private:
    LevelMeterModel levels_[2]{};
    unsigned channels_ = 1;
    uint32_t now_ = 0;
    PocketGUIOrientation orientation_ = PocketGUIOrientation::Vertical;
    const char* minimum_label_ = nullptr;
    const char* maximum_label_ = nullptr;
    uint16_t normal_ = 0, warning_ = 0, danger_ = 0;
    bool custom_colors_ = false, segmented_ = false;
};

enum class DataGridLabel : uint8_t { Cell, RowHeader, ColumnHeader };

enum class DataGridAction : uint8_t { Select, Activate };

// Fill a caller-supplied fixed buffer; the component enforces a terminator.
// Row header uses column UINT32_MAX, column header uses row UINT32_MAX.
using DataGridTextFn = void ( * )(
    void* user, DataGridLabel kind, DataGridCell cell, char* text, size_t capacity );
using DataGridActionFn = void ( * )( void* user, DataGridAction action, DataGridCell cell );

struct DataGridStyle {
    bool has_background = false, has_ink = false;
    uint16_t background = 0, ink = 0;
};

using DataGridStyleFn = DataGridStyle ( * )( void* user, DataGridLabel kind, DataGridCell cell );

class PocketGUIDataGrid final : public PocketGUIObject {
public:

    explicit PocketGUIDataGrid( PocketGUIRect bounds = {} ) : PocketGUIObject( bounds ) {}

    DataGridModel& model() { return model_; }

    const DataGridModel& model() const { return model_; }

    void set_source( DataGridTextFn text, DataGridActionFn action, void* user ) {
        text_ = text;
        action_ = action;
        user_ = user;
    }

    void set_style( DataGridStyleFn style ) { style_ = style; }

    void set_geometry( int cell_width, int row_height, int row_header, int column_header );

    void set_enabled( bool enabled ) {
        enabled_ = enabled;
        dragging_ = false;
    }

    void set_read_only( bool read_only ) { read_only_ = read_only; }

    void set_focused( bool focused ) {
        focused_ = focused;
        dragging_ = false;
    }

    void render( PocketOSAppContext& ) override;
    bool event( PocketOSAppContext&, const PocketOSEvent& ) override;

private:
    PocketGUIRect body() const;
    void layout();
    void label( PocketOSAppContext&, DataGridLabel, DataGridCell, PocketGUIRect, uint16_t );

    void notify( DataGridAction action ) {
        if ( action_ ) action_( user_, action, model_.selection() );
    }

    DataGridModel model_{};
    DataGridTextFn text_ = nullptr;
    DataGridActionFn action_ = nullptr;
    DataGridStyleFn style_ = nullptr;
    void* user_ = nullptr;
    int cell_w_ = 80, row_h_ = 32, row_header_ = 40, column_header_ = 32;
    bool enabled_ = true, read_only_ = false, focused_ = false, dragging_ = false, drag_moved_ = false;
    int drag_x_ = 0, drag_y_ = 0;
    uint32_t drag_top_ = 0, drag_left_ = 0;
};

} // namespace pocketos


#include "pocketos/keyboard.h"
