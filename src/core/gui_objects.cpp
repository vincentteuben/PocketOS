//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - gui objects
//

// Includes
#include "pocketos/gui.h"
#include "pocketos/color.h"
#include "silk/motion.h"

#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#include <stdio.h>
#include <string.h>
#endif

namespace pocketos {
namespace {

void fit_label( PocketOSAppContext& context, const char* text, PocketOSTextSize size, int max_width,
    char* output, size_t output_size ) {
    snprintf( output, output_size, "%s", text ? text : "" );

    if ( max_width <= 0 ) {
        output[0] = 0;
        return;
    }

    if ( context.text_width( output, size ) <= max_width ) return;

    constexpr const char* ELLIPSIS = "...";
    const int ellipsis_width = context.text_width( ELLIPSIS, size );
    size_t length = strlen( output );

    while ( length > 0 ) {
        output[--length] = 0;
        if ( context.text_width( output, size ) + ellipsis_width <= max_width ) {
            strncat( output, ELLIPSIS, output_size - strlen( output ) - 1 );
            return;
        }
    }

    output[0] = 0;
}

} // namespace


PocketGUIRect PocketGUIToast::screen_bounds( int width, int height, bool below_actions ) {
    constexpr int h = 58;
    return { 18, below_actions ? height - h - 8 : ( height - h ) / 2, width - 36, h };
}

void PocketGUIToast::render( PocketOSAppContext& c, PocketGUIRect r, const char* message, uint16_t accent,
    uint32_t age, uint32_t duration ) const {
    if ( r.w <= 0 || r.h <= 0 || age >= duration ) return;

    const bool animated = c.animations_enabled();
    const uint32_t enter = duration / 3 < toast_enter_ms ? duration / 3 : toast_enter_ms;

    if ( animated && age < enter ) {
        const int distance = r.h / 2 < 24 ? r.h / 2 : 24;
        // A small upward entrance keeps the toast readable at all times.
        r.y += distance - motion_pixels( distance, smoothstep_q10( age, enter ) );
        // A bottom-anchored toast can enter from below the viewport.
    }

    const uint32_t fade = duration < 1000 ? duration : 1000;
    const uint32_t start = duration - fade;
    const float opacity =
        animated && age > start ? 1.0f - ( age - start ) / static_cast<float>( fade ) : 1.0f;
    const auto base = c.theme_color( PocketOSThemeColor::Surface );

    if ( !accent ) accent = c.theme_color( PocketOSThemeColor::AccentBright );
    c.fill_rect(
        r.x, r.y, r.w, r.h, r.h / 2, mix565( base, accent, static_cast<uint8_t>( opacity * 150.0f ) ) );

    // Deliberately retain original Small fitting / Normal painting metrics.
    // The title and source are metadata, not visible text in the original UI.
    char fitted[64];
    fit_label( c, message, PocketOSTextSize::Small, r.w - 40, fitted, sizeof( fitted ) );

    constexpr auto size = PocketOSTextSize::Normal;

    if ( *fitted )
        c.text( r.x + ( r.w - c.text_width( fitted, size ) ) / 2, r.y + ( r.h - c.text_height( size ) ) / 2,
            size,
            mix565(
                base, c.theme_color( PocketOSThemeColor::Text ), static_cast<uint8_t>( opacity * 255.0f ) ),
            fitted );
}

char TextViewModel::display_glyph( uint32_t cp ) {
    if ( cp >= 32 && cp <= 126 ) return static_cast<char>( cp );
    if ( cp == '\t' || cp == 0x00a0 ) return ' ';

    switch ( cp ) {
    case 0x2018:
    case 0x2019:
    case 0x201a:
        return '\'';
    case 0x201c:
    case 0x201d:
    case 0x201e:
        return '"';
    case 0x2010:
    case 0x2011:
    case 0x2012:
    case 0x2013:
    case 0x2014:
    case 0x2212:
        return '-';
    case 0x2026:
        return '.';
    case 0x2022:
        return '*';
    case 0x00c7:
        return 'C';
    case 0x00e7:
        return 'c';
    case 0x00d1:
        return 'N';
    case 0x00f1:
        return 'n';
    case 0x00d8:
        return 'O';
    case 0x00f8:
        return 'o';
    default:
        break;
    }

    if ( cp >= 0x00c0 && cp <= 0x00c5 ) return 'A';
    if ( cp >= 0x00e0 && cp <= 0x00e5 ) return 'a';
    if ( cp >= 0x00c8 && cp <= 0x00cb ) return 'E';
    if ( cp >= 0x00e8 && cp <= 0x00eb ) return 'e';
    if ( cp >= 0x00cc && cp <= 0x00cf ) return 'I';
    if ( cp >= 0x00ec && cp <= 0x00ef ) return 'i';
    if ( cp >= 0x00d2 && cp <= 0x00d6 ) return 'O';
    if ( cp >= 0x00f2 && cp <= 0x00f6 ) return 'o';
    if ( cp >= 0x00d9 && cp <= 0x00dc ) return 'U';
    if ( cp >= 0x00f9 && cp <= 0x00fc ) return 'u';
    if ( cp == 0x00dd ) return 'Y';
    if ( cp == 0x00fd || cp == 0x00ff ) return 'y';
    return '?';
}

TextViewModel::Glyph TextViewModel::glyph_at( size_t offset ) const {
    // All reads are restricted to the supplied length. Malformed UTF-8
    // consumes one byte, valid sequences consume one complete codepoint.
    const auto first = static_cast<uint8_t>( bytes_[offset] );
    size_t next = offset + 1;

    if ( first == '\r' || first == '\n' ) {
        if ( first == '\r' && next < length_ && bytes_[next] == '\n' ) ++next;
        return { 0, next, true };
    }

    if ( first < 0x80 ) return { display_glyph( first ), next, false };

    const unsigned count = first >= 0xc2 && first <= 0xdf ? 2
        : first >= 0xe0 && first <= 0xef                  ? 3
        : first >= 0xf0 && first <= 0xf4                  ? 4
                                                          : 0;
    if ( !count || count > length_ - offset ) return { '?', next, false };

    uint32_t cp = first & ( ( 1u << ( 7 - count ) ) - 1u );

    for ( unsigned i = 1; i < count; ++i ) {
        const auto v = static_cast<uint8_t>( bytes_[offset + i] );
        if ( ( v & 0xc0 ) != 0x80 ) return { '?', next, false };
        cp = ( cp << 6 ) | ( v & 0x3f );
    }

    if ( ( count == 3 && cp < 0x800 ) || ( count == 4 && cp < 0x10000 ) || ( cp >= 0xd800 && cp <= 0xdfff ) ||
        cp > 0x10ffff )
        return { '?', next, false };

    return { display_glyph( cp ), offset + count, false };
}

size_t TextViewModel::next_line(
    size_t offset, int width, TextViewMeasureFn measure, void* user, char ( &line )[line_capacity] ) const {
    line[0] = 0;
    if ( offset >= length_ || !measure || width <= 0 ) return offset < length_ ? offset : length_;

    size_t pos = offset, len = 0, break_at = 0, break_next = 0;
    int used = 0;
    auto finish = [&]( size_t end, size_t next ) {
        while ( end && line[end - 1] == ' ' )
            --end;

        line[end] = 0;
        return next;
    };
    auto skip_wrap_spaces = [&]( size_t p ) {
        while ( p < length_ ) {
            const auto v = glyph_at( p );
            if ( v.newline ) return v.next;
            if ( v.value != ' ' ) break;
            p = v.next;
        }
        return p;
    };

    while ( pos < length_ ) {
        const auto g = glyph_at( pos );
        if ( g.newline ) return finish( len, g.next );

        const int glyph_width = measure( user, g.value );

        if ( glyph_width < 0 || glyph_width > width - used || len == line_capacity - 1 ) {
            if ( g.value == ' ' && len ) return finish( len, skip_wrap_spaces( pos ) );
            if ( break_next > offset && break_at ) return finish( break_at, skip_wrap_spaces( break_next ) );

            // Even a too-wide glyph makes progress without exceeding the
            // viewport. In normal layouts the view reserves a glyph width.
            return finish( len, len ? pos : g.next );
        }

        if ( g.value == ' ' ) {
            if ( len && line[len - 1] != ' ' ) {
                break_at = len;
                break_next = g.next;
            } else if ( break_next > offset )
                break_next = g.next;
        }

        line[len++] = g.value;
        used += glyph_width;
        pos = g.next;
    }

    return finish( len, pos );
}

size_t TextViewModel::paragraph_start( size_t offset ) const {
    if ( offset > length_ ) offset = length_;

    while ( offset && bytes_[offset - 1] != '\n' && bytes_[offset - 1] != '\r' )
        --offset;

    return offset;
}

size_t TextViewModel::line_start( size_t offset, int width, TextViewMeasureFn measure, void* user ) const {
    if ( offset >= length_ ) offset = length_;
    if ( !offset || width <= 0 || !measure ) return 0;

    size_t start = paragraph_start( offset );
    char line[line_capacity];

    while ( start < offset ) {
        const auto next = next_line( start, width, measure, user, line );
        if ( next <= start || next > offset ) break;
        start = next;
    }

    return start;
}

size_t TextViewModel::previous_search_start( size_t offset ) const {
    if ( offset > length_ ) offset = length_;
    if ( !offset ) return 0;

    // If already at a paragraph boundary, start at the preceding one.
    if ( bytes_[offset - 1] == '\n' ) {
        --offset;
        if ( offset && bytes_[offset - 1] == '\r' ) --offset;
    } else if ( bytes_[offset - 1] == '\r' )
        --offset;

    return paragraph_start( offset );
}

size_t TextViewModel::previous_line( size_t offset, int width, TextViewMeasureFn measure, void* user ) const {
    if ( offset > length_ ) offset = length_;
    if ( !offset || width <= 0 || !measure ) return 0;

    size_t p = previous_search_start( offset );
    char line[line_capacity];

    while ( p < offset ) {
        const auto next = next_line( p, width, measure, user, line );
        if ( next <= p || next >= offset ) break;
        p = next;
    }

    return p;
}

bool PocketGUITextView::set_text( const char* bytes, size_t length ) {
    if ( !model_.set_text( bytes, length ) ) return false;
    top_ = 0;
    clear_history();
    cancel();
    return true;
}

void PocketGUITextView::clear() {
    model_.clear();
    top_ = 0;
    clear_history();
    cancel();
}

int PocketGUITextView::measure( void* user, char glyph ) {
    const auto& m = *static_cast<Measure*>( user );
    const char text[] = { glyph, 0 };
    return m.context->text_width( text, m.size );
}

bool PocketGUITextView::layout( PocketOSAppContext& c ) {
    // Leave room for the full glyph raster, which may extend beyond the
    // final glyph's proportional advance. No partial lines are drawn.
    const int font = c.text_height( size_ );

    if ( bounds_.x < 0 || bounds_.y < 0 || bounds_.w <= 0 || bounds_.h <= 0 ||
        bounds_.x > INT32_MAX - bounds_.w || bounds_.y > INT32_MAX - bounds_.h || font <= 0 ||
        font > bounds_.w / 2 || font > bounds_.h )
        return false;

    const int width = bounds_.w - font;
    const int height = font + font / 4;
    const int rows = 1 + ( bounds_.h - font ) / height;

    if ( width != width_ || font != font_height_ || size_ != laid_out_size_ ) {
        Measure m{ &c, size_ };
        top_ = model_.line_start( top_, width, measure, &m );
        clear_history();
        cancel();
    }

    width_ = width;
    font_height_ = font;
    line_height_ = height;
    rows_ = rows;
    laid_out_size_ = size_;
    return true;
}

size_t PocketGUITextView::next( Measure& m, size_t from ) const {
    char line[TextViewModel::line_capacity];
    return model_.next_line( from, width_, measure, &m, line );
}

size_t PocketGUITextView::end( Measure& m ) const {
    size_t p = top_;

    for ( int row = 0; row < rows_ && p < model_.length(); ++row ) {
        const auto n = next( m, p );
        if ( n <= p ) break;
        p = n;
    }

    return p;
}

bool PocketGUITextView::at_end( PocketOSAppContext& c ) {
    if ( !layout( c ) ) return true;
    Measure m{ &c, size_ };
    return end( m ) >= model_.length();
}

void PocketGUITextView::clear_history() {
    history_first_ = history_count_ = 0;
    for ( auto& checkpoint : checkpoints_ )
        checkpoint = 0;
}

void PocketGUITextView::remember( size_t p ) {
    const auto bucket = p / checkpoint_span;

    if ( p && bucket < checkpoint_count && ( !checkpoints_[bucket] || p < checkpoints_[bucket] ) )
        checkpoints_[bucket] = static_cast<uint32_t>( p );

    if ( history_count_ == history_capacity ) {
        history_first_ = ( history_first_ + 1 ) % history_capacity;
        --history_count_;
    }

    history_[( history_first_ + history_count_ ) % history_capacity] = static_cast<uint32_t>( p );
    ++history_count_;
}

size_t PocketGUITextView::previous( Measure& m ) {
    if ( !history_count_ && top_ ) {
        // Rebuild a contiguous bounded suffix of preceding lines. The
        // nearest checkpoint is at most ~2 KiB behind during normal
        // sequential reading. A new layout may need one paragraph scan.
        size_t p = 0;

        for ( int bucket = int( ( top_ - 1 ) / checkpoint_span ); bucket >= 0; --bucket ) {
            const auto v = checkpoints_[bucket];
            if ( v && v < top_ ) {
                p = v;
                break;
            }
        }

        // A nearby hard paragraph boundary can be even faster. Avoid
        // searching backwards across the entire document if a checkpoint
        // is already available.
        if ( !p ) p = model_.previous_search_start( top_ );

        while ( p < top_ ) {
            remember( p );

            const auto n = next( m, p );
            if ( n <= p || n >= top_ ) break;
            p = n;
        }
    }

    if ( !history_count_ ) return top_;

    const auto p = history_[( history_first_ + history_count_ - 1 ) % history_capacity];
    --history_count_;
    return p;
}

bool PocketGUITextView::scroll_lines( PocketOSAppContext& c, int lines ) {
    if ( !visible_ || !enabled_ || !layout( c ) || !lines ) return false;

    Measure m{ &c, size_ };
    const auto old = top_;

    if ( lines > 0 ) {
        size_t tail = end( m );
        while ( lines > 0 && tail < model_.length() ) {
            const auto p = next( m, top_ ), n = next( m, tail );
            if ( p <= top_ || n <= tail ) break;
            remember( top_ );
            top_ = p;
            tail = n;
            --lines;
        }
    } else {
        while ( lines < 0 && top_ ) {
            const auto p = previous( m );
            if ( p >= top_ ) break;
            top_ = p;
            ++lines;
        }
    }

    if ( old != top_ ) c.invalidate();
    return old != top_;
}

bool PocketGUITextView::page( PocketOSAppContext& c, int direction ) {
    if ( !layout( c ) || !direction ) return false;
    return scroll_lines( c, direction > 0 ? rows_ : -rows_ );
}

void PocketGUITextView::render( PocketOSAppContext& c ) {
    if ( !visible_ || !layout( c ) ) return;
    c.fill_rect( bounds_.x, bounds_.y, bounds_.w, bounds_.h, 0,
        custom_background_ ? background_ : c.theme_color( PocketOSThemeColor::Background ) );

    const auto ink = c.theme_color( enabled_ ? PocketOSThemeColor::Text : PocketOSThemeColor::TextMuted );
    Measure m{ &c, size_ };
    char line[TextViewModel::line_capacity];
    size_t pos = top_;

    for ( int row = 0; row < rows_ && pos < model_.length(); ++row ) {
        const auto n = model_.next_line( pos, width_, measure, &m, line );
        if ( n <= pos ) break;
        if ( line[0] ) c.text( bounds_.x, bounds_.y + row * line_height_, size_, ink, line );
        pos = n;
    }
}

bool PocketGUITextView::event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( !visible_ || !enabled_ || !layout( c ) ) return false;

    if ( e.type == PocketOSEventType::DragStart && bounds_.contains( e.x, e.y ) ) {
        focused_ = true;
        dragging_ = true;
        drag_applied_ = 0;
        drag_x_ = e.x;
        drag_y_ = e.y;
        return true;
    }

    if ( dragging_ && ( e.type == PocketOSEventType::Drag || e.type == PocketOSEventType::DragEnd ) ) {
        const int rx = drag_x_ - int( e.x ), ry = drag_y_ - int( e.y );

        if ( abs( ry ) >= abs( rx ) ) {
            const int lines = ry / line_height_;
            scroll_lines( c, lines - drag_applied_ );
            drag_applied_ = lines;
        }

        if ( e.type == PocketOSEventType::DragEnd ) cancel();
        return true;
    }

    if ( e.type == PocketOSEventType::Tap && bounds_.contains( e.x, e.y ) ) {
        focused_ = true;
        return true;
    }

    if ( ( e.type == PocketOSEventType::SwipeLeft || e.type == PocketOSEventType::SwipeRight ) &&
        bounds_.contains( int( e.x ) - e.dx, int( e.y ) - e.dy ) ) {
        // Horizontal swipes page the reader; interior vertical drags scroll it.
        cancel();
        page( c, e.type == PocketOSEventType::SwipeLeft ? 1 : -1 );
        return true;
    }

    if ( !focused_ ) return false;

    switch ( e.type ) {
    case PocketOSEventType::KeyUp:
        scroll_lines( c, -1 );
        return true;
    case PocketOSEventType::KeyDown:
        scroll_lines( c, 1 );
        return true;
    case PocketOSEventType::KeyLeft:
    case PocketOSEventType::KeyPreviousPage:
        page( c, -1 );
        return true;
    case PocketOSEventType::KeyRight:
    case PocketOSEventType::KeyNextPage:
        page( c, 1 );
        return true;
    case PocketOSEventType::KeyEscape:
        set_focused( false );
        return true;
    default:
        return false;
    }
}

bool PocketGUIContainer::add_child(
    PocketGUIObject& object, int x_padding, int y_padding, PocketGUIAlign align ) {
    if ( child_count_ >= MAX_CHILDREN ) return false;
    children_[child_count_++] = { &object, x_padding, y_padding, align };
    return true;
}

void PocketGUIContainer::layout() {
    for ( int i = 0; i < child_count_; ++i ) {
        Child& child = children_[i];
        PocketGUIRect rect = child.object->bounds();

        switch ( child.align ) {
        case PocketGUIAlign::NorthWest:
            rect.x = bounds_.x + child.x_padding;
            rect.y = bounds_.y + child.y_padding;
            break;
        case PocketGUIAlign::North:
            rect.x = bounds_.x + ( bounds_.w - rect.w ) / 2;
            rect.y = bounds_.y + child.y_padding;
            break;
        case PocketGUIAlign::NorthEast:
            rect.x = bounds_.x + bounds_.w - rect.w - child.x_padding;
            rect.y = bounds_.y + child.y_padding;
            break;
        case PocketGUIAlign::West:
            rect.x = bounds_.x + child.x_padding;
            rect.y = bounds_.y + ( bounds_.h - rect.h ) / 2;
            break;
        case PocketGUIAlign::Center:
            rect.x = bounds_.x + ( bounds_.w - rect.w ) / 2;
            rect.y = bounds_.y + ( bounds_.h - rect.h ) / 2;
            break;
        case PocketGUIAlign::East:
            rect.x = bounds_.x + bounds_.w - rect.w - child.x_padding;
            rect.y = bounds_.y + ( bounds_.h - rect.h ) / 2;
            break;
        case PocketGUIAlign::SouthWest:
            rect.x = bounds_.x + child.x_padding;
            rect.y = bounds_.y + bounds_.h - rect.h - child.y_padding;
            break;
        case PocketGUIAlign::South:
            rect.x = bounds_.x + ( bounds_.w - rect.w ) / 2;
            rect.y = bounds_.y + bounds_.h - rect.h - child.y_padding;
            break;
        case PocketGUIAlign::SouthEast:
            rect.x = bounds_.x + bounds_.w - rect.w - child.x_padding;
            rect.y = bounds_.y + bounds_.h - rect.h - child.y_padding;
            break;
        }

        child.object->set_bounds( rect );
    }
}

void PocketGUIContainer::render( PocketOSAppContext& context ) {
    if ( !visible_ ) return;
    layout();

    for ( int i = 0; i < child_count_; ++i ) {
        if ( children_[i].object->visible() ) children_[i].object->render( context );
    }
}

bool PocketGUIContainer::event( PocketOSAppContext& context, const PocketOSEvent& event ) {
    if ( !visible_ ) return false;
    layout();

    for ( int i = child_count_ - 1; i >= 0; --i ) {
        if ( children_[i].object->visible() && children_[i].object->event( context, event ) ) return true;
    }

    return false;
}

void PocketGUILabel::render( PocketOSAppContext& context ) {
    if ( !visible_ || !text_ ) return;

    char fitted[64];
    fit_label( context, text_, size_, bounds_.w, fitted, sizeof( fitted ) );

    int x = bounds_.x;
    const int width = context.text_width( fitted, size_ );

    if ( align_ == PocketGUITextAlign::Center ) x += ( bounds_.w - width ) / 2;
    if ( align_ == PocketGUITextAlign::Right ) x += bounds_.w - width;
    context.text( x, bounds_.y + ( bounds_.h - context.text_height( size_ ) ) / 2, size_, color_, fitted );
}

void PocketGUIButton::render( PocketOSAppContext& context ) {
    if ( !visible_ ) return;
    context.gui_button( bounds_.x, bounds_.y, bounds_.w, bounds_.h, label_ ? label_ : "", false, selected_ );
}

bool PocketGUIButton::event( PocketOSAppContext& context, const PocketOSEvent& event ) {
    if ( !visible_ || event.type != PocketOSEventType::Tap || !bounds_.contains( event.x, event.y ) )
        return false;

    if ( action_ ) action_( context, user_ );
    return true;
}


namespace {
uint16_t toggle_mix565( uint16_t off, uint16_t on, float progress ) {
    const auto mix = [progress]( int from, int to ) {
        return static_cast<int>( from + ( to - from ) * progress + 0.5f );
    };
    return static_cast<uint16_t>( ( mix( ( off >> 11 ) & 31, ( on >> 11 ) & 31 ) << 11 ) |
        ( mix( ( off >> 5 ) & 63, ( on >> 5 ) & 63 ) << 5 ) | mix( off & 31, on & 31 ) );
}
}


void gui_rounded_fill( PocketOSAppContext& c, PocketGUIRect r, int radius, uint16_t ink, uint16_t behind ) {
    if ( r.w <= 0 || r.h <= 0 ) return;

    const int maximum = ( r.w < r.h ? r.w : r.h ) / 2;
    radius = radius < 0 ? 0 : radius > maximum ? maximum : radius;
    c.fill_rect( r.x, r.y, r.w, r.h, radius, ink );
    if ( radius < 1 || ink == behind ) return;

    // Keep the native solid fill; soften only fractional corner pixels.
    const int64_t r2 = int64_t( radius ) * radius, outer2 = int64_t( radius + 1 ) * ( radius + 1 );
    int inner = radius, outer = radius;
    const int left = r.x + radius, right = r.x + r.w - 1 - radius;
    const int top = r.y + radius, bottom = r.y + r.h - 1 - radius;

    for ( int dy = 1; dy <= radius; ++dy ) {
        while ( inner > 0 && int64_t( inner ) * inner + int64_t( dy ) * dy > r2 )
            --inner;

        while ( outer > 0 && int64_t( outer ) * outer + int64_t( dy ) * dy >= outer2 )
            --outer;

        for ( int dx = inner + 1; dx <= outer; ++dx ) {
            const float alpha =
                radius + 1.0f - sqrtf( static_cast<float>( int64_t( dx ) * dx + int64_t( dy ) * dy ) );
            const uint16_t color = toggle_mix565( behind, ink, alpha );

            c.pixel( left - dx, top - dy, color );
            c.pixel( right + dx, top - dy, color );
            c.pixel( left - dx, bottom + dy, color );
            c.pixel( right + dx, bottom + dy, color );
        }
    }
}

void PocketGUIToggle::render( PocketOSAppContext& context ) {
    render_on( context, context.theme_color( PocketOSThemeColor::Background ) );
}

void PocketGUIToggle::render_on( PocketOSAppContext& c, uint16_t behind ) {
    model_.update( c.millis(), c.animations_enabled() );
    if ( !visible_ ) return;

    const auto g = toggle_geometry( bounds_.x, bounds_.y, bounds_.w, bounds_.h );
    if ( !g.h ) return;

    const float visual = model_.visual();
    const auto track = toggle_mix565(
        c.theme_color( PocketOSThemeColor::TextMuted ), c.theme_color( PocketOSThemeColor::Accent ), visual );

    gui_rounded_fill( c, { g.x, g.y, g.w, g.h }, g.radius, track, behind );

    const int cx = g.left() + static_cast<int>( ( g.right() - g.left() ) * visual + 0.5f );
    const int radius = g.thumb_radius, diameter = radius * 2 + 1;

    gui_rounded_fill( c, { cx - radius, g.center_y() - radius, diameter, diameter }, radius,
        c.rgb565( 255, 255, 255 ), track );
}

void PocketGUIToggle::set_value( PocketOSAppContext& context, bool value, bool animate ) {
    model_.set_value( value, context.millis(), animate && context.animations_enabled() );
    context.invalidate();
}

bool PocketGUIToggle::event( PocketOSAppContext& context, const PocketOSEvent& event ) {
    if ( !visible_ || event.type != PocketOSEventType::Tap || !bounds_.contains( event.x, event.y ) )
        return false;

    set_value( context, !value() );
    if ( changed_ ) changed_( context, value() ? 1.0f : 0.0f, user_ );
    return true;
}

PocketGUIRect PocketGUIChoice::option_bounds( int index ) const {
    const int count = option_count_ > 0 ? option_count_ : 1;
    int gap = 8;

    if ( count > 1 && bounds_.w < count + gap * ( count - 1 ) ) {
        gap = ( bounds_.w - count ) / ( count - 1 );
        if ( gap < 0 ) gap = 0;
    }

    int content_width = bounds_.w - gap * ( count - 1 );
    if ( content_width < 0 ) content_width = 0;

    const int left = bounds_.x + content_width * index / count + gap * index;
    const int right = bounds_.x + content_width * ( index + 1 ) / count + gap * index;

    return { left, bounds_.y, right - left, bounds_.h };
}

void PocketGUIChoice::render( PocketOSAppContext& context ) {
    if ( !visible_ || !options_ || option_count_ <= 0 ) return;
    if ( selected_ < 0 ) selected_ = 0;
    if ( selected_ >= option_count_ ) selected_ = option_count_ - 1;

    for ( int i = 0; i < option_count_; ++i ) {
        const PocketGUIRect option = option_bounds( i );
        context.gui_button(
            option.x, option.y, option.w, option.h, options_[i] ? options_[i] : "", false, i == selected_ );
    }
}

bool PocketGUIChoice::event( PocketOSAppContext& context, const PocketOSEvent& event ) {
    if ( !visible_ || !options_ || option_count_ <= 0 || event.type != PocketOSEventType::Tap ||
        !bounds_.contains( event.x, event.y ) )
        return false;

    for ( int i = 0; i < option_count_; ++i ) {
        if ( !option_bounds( i ).contains( event.x, event.y ) ) continue;
        selected_ = i;
        if ( changed_ ) changed_( context, static_cast<float>( i ), user_ );
        context.invalidate();
        return true;
    }

    return false;
}

float PocketGUISlider::normalized() const {
    const float range = maximum_ - minimum_;
    if ( range <= 0.0f ) return 0.0f;

    const float value = ( value_ - minimum_ ) / range;
    return value < 0.0f ? 0.0f : ( value > 1.0f ? 1.0f : value );
}

float PocketGUISlider::value_from_x( int x ) const {
    constexpr int TRACK_INSET = 42;
    const int usable = bounds_.w > TRACK_INSET * 2 ? bounds_.w - TRACK_INSET * 2 : 1;
    float ratio = ( x - bounds_.x - TRACK_INSET ) / static_cast<float>( usable );

    if ( ratio < 0.0f ) ratio = 0.0f;
    if ( ratio > 1.0f ) ratio = 1.0f;

    float value = minimum_ + ratio * ( maximum_ - minimum_ );
    if ( step_ > 0.0f ) value = minimum_ + roundf( ( value - minimum_ ) / step_ ) * step_;
    if ( value < minimum_ ) value = minimum_;
    if ( value > maximum_ ) value = maximum_;
    return value;
}

void PocketGUISlider::render( PocketOSAppContext& context ) {
    if ( !visible_ ) return;

    constexpr int TRACK_INSET = 42;
    const uint16_t track = context.theme_color( PocketOSThemeColor::Surface );
    const uint16_t accent = context.theme_color( PocketOSThemeColor::AccentBright );
    const int track_x = bounds_.x + TRACK_INSET;
    const int track_w = bounds_.w > TRACK_INSET * 2 ? bounds_.w - TRACK_INSET * 2 : 1;
    const int track_y = bounds_.y + ( bounds_.h - 20 ) / 2;
    const int filled = static_cast<int>( track_w * normalized() );

    context.fill_rect( track_x, track_y, track_w, 20, 10, track );
    if ( filled > 0 ) context.fill_rect( track_x, track_y, filled, 20, 10, accent );

    const int bubble_w = 84;
    const int bubble_h = 40;
    const int bubble_x = track_x + filled - bubble_w / 2;
    const int clamped_x = bubble_x < bounds_.x
        ? bounds_.x
        : ( bubble_x + bubble_w > bounds_.x + bounds_.w ? bounds_.x + bounds_.w - bubble_w : bubble_x );
    const int bubble_y = bounds_.y + ( bounds_.h - bubble_h ) / 2;

    context.fill_rect( clamped_x, bubble_y, bubble_w, bubble_h, bubble_h / 2, accent );

    char value[12];
    snprintf( value, sizeof( value ), "%.0f%%", value_ );
    context.text( clamped_x + ( bubble_w - context.text_width( value, PocketOSTextSize::Small ) ) / 2,
        bubble_y + ( bubble_h - context.text_height( PocketOSTextSize::Small ) ) / 2, PocketOSTextSize::Small,
        context.rgb565( 255, 255, 255 ), value );
}

bool PocketGUISlider::event( PocketOSAppContext& context, const PocketOSEvent& event ) {
    const bool pointer_release = event.type == PocketOSEventType::Tap ||
        event.type == PocketOSEventType::SwipeLeft || event.type == PocketOSEventType::SwipeRight;
    if ( !visible_ || !pointer_release || !bounds_.contains( event.x, event.y ) ) return false;
    value_ = value_from_x( event.x );
    if ( changed_ ) changed_( context, value_, user_ );
    return true;
}

void PocketGUIKnob::render( PocketOSAppContext& c ) {
    if ( !visible_ || bounds_.w <= 0 || bounds_.h <= 0 ) return;

    const auto text = c.theme_color( enabled_ ? PocketOSThemeColor::Text : PocketOSThemeColor::TextMuted );
    const auto muted = c.theme_color( PocketOSThemeColor::TextMuted );
    const auto surface = c.theme_color( PocketOSThemeColor::Surface );
    const auto background = c.theme_color( PocketOSThemeColor::Background );
    const auto accent =
        c.theme_color( enabled_ ? PocketOSThemeColor::AccentBright : PocketOSThemeColor::TextMuted );
    const int th = c.text_height( PocketOSTextSize::Small );

    // Scale geometry from the shared size token while preserving 800x480
    // and compact-target dimensions. The cap bounds raster work on large screens.
    const int unit = th >= 30 ? 3 : ( th >= 18 ? 2 : 1 );
    int r = ( bounds_.h - 2 * th - 10 * unit ) / 2;

    if ( r > bounds_.w / 2 - 4 * unit ) r = bounds_.w / 2 - 4 * unit;
    if ( r > 40 * unit ) r = 40 * unit;

    const int cx = bounds_.x + bounds_.w / 2, cy = bounds_.y + 4 * unit + r;

    if ( r >= 8 * unit ) {
        c.ui_fill_circle( cx, cy, r, muted );
        c.ui_fill_circle( cx, cy, r - 3 * unit, background );

        for ( int i = 0; i <= 24; ++i ) {
            const float a = ( 135.0f + 270.0f * i / 24 ) * 0.01745329252f;
            const float x = cosf( a ), y = sinf( a );

            c.ui_line( cx + int( x * ( r - 3 * unit ) ), cy + int( y * ( r - 3 * unit ) ), cx + int( x * r ),
                cy + int( y * r ), i <= int( model_.value() * 24 ) ? accent : muted );
        }

        const float a = ( 135.0f + 270.0f * model_.value() ) * 0.01745329252f;
        c.ui_line( cx, cy, cx + int( cosf( a ) * ( r - 5 * unit ) ), cy + int( sinf( a ) * ( r - 5 * unit ) ),
            accent );
    } else {
        c.fill_rect( bounds_.x, bounds_.y, bounds_.w, bounds_.h, 5, surface );
    }

    if ( focused_ && enabled_ ) c.rect( bounds_.x, bounds_.y, bounds_.w, bounds_.h, accent );

    const int y = r >= 8 * unit ? cy + r + 2 * unit : bounds_.y;

    if ( y + th <= bounds_.y + bounds_.h ) {
        PocketGUILabel name( { bounds_.x, y, bounds_.w, th }, label_, PocketOSTextSize::Small, text,
            PocketGUITextAlign::Center );
        name.render( c );
    }

    if ( y + 2 * th <= bounds_.y + bounds_.h ) {
        PocketGUILabel value( { bounds_.x, y + th, bounds_.w, th }, display_, PocketOSTextSize::Small, muted,
            PocketGUITextAlign::Center );
        value.render( c );
    }
}

bool PocketGUIKnob::event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( !visible_ || !enabled_ ) return false;

    const float before = model_.domain_value();

    switch ( e.type ) {
    case PocketOSEventType::DragStart:
        if ( !bounds_.contains( e.x, e.y ) ) return false;
        model_.begin( e.x );
        return true;
    case PocketOSEventType::Drag:
        if ( !model_.dragging() ) return false;
        model_.drag( e.x );
        break;
    case PocketOSEventType::DragEnd:
        if ( !model_.dragging() ) return false;
        model_.drag( e.x );
        model_.end();
        break;
    case PocketOSEventType::Tap:
        if ( !bounds_.contains( e.x, e.y ) ) return false;
        model_.tap_at( e.x );
        break;
    case PocketOSEventType::KeyLeft:
    case PocketOSEventType::KeyDown:
        if ( !focused_ ) return false;
        model_.adjust( -1 );
        break;
    case PocketOSEventType::KeyRight:
    case PocketOSEventType::KeyUp:
        if ( !focused_ ) return false;
        model_.adjust( 1 );
        break;
    case PocketOSEventType::KeyActivate:
        if ( !focused_ ) return false;
        model_.reset();
        break;
    case PocketOSEventType::KeyEscape:
        if ( !focused_ ) return false;
        set_focused( false );
        break;
    default:
        return false;
    }

    if ( model_.domain_value() != before && changed_ ) changed_( c, model_.domain_value(), user_ );
    c.invalidate();
    return true;
}

PocketGUIRect PocketGUIWaveformView::plot( PocketOSAppContext& c ) const {
    PocketGUIRect p = bounds_;

    if ( time_labels_ ) {
        const int h = c.text_height( PocketOSTextSize::Small ) + 2;
        if ( p.h > h + 8 ) p.h -= h;
    }

    return p;
}

void PocketGUIWaveformView::render( PocketOSAppContext& c ) {
    if ( !visible_ || bounds_.w <= 0 || bounds_.h <= 0 ) return;

    const auto surface = c.theme_color( PocketOSThemeColor::Surface );
    const auto bg = c.theme_color( PocketOSThemeColor::Background );
    const auto muted = c.theme_color( PocketOSThemeColor::TextMuted );
    const auto ink = c.theme_color( PocketOSThemeColor::Text );
    const auto accent = c.theme_color( PocketOSThemeColor::AccentBright );

    c.fill_rect( bounds_.x, bounds_.y, bounds_.w, bounds_.h, 0, surface );

    const auto p = plot( c );

    if ( p.w < 2 || p.h < 2 || !model_.available() ) {
        if ( bounds_.h >= c.text_height( PocketOSTextSize::Small ) ) {
            PocketGUILabel label(
                bounds_, "NO DATA", PocketOSTextSize::Small, muted, PocketGUITextAlign::Center );
            label.render( c );
        }
        return;
    }

    const auto trim = model_.trim(), view = model_.view();
    const int start = model_.pixel_at( trim.start, p.w ), end = model_.pixel_at( trim.end, p.w );
    const bool intersects = trim.start < view.end && trim.end > view.start;

    if ( trim_enabled_ ) {
        if ( !intersects )
            c.fill_rect( p.x, p.y, p.w, p.h, 0, bg );
        else if ( start > 0 )
            c.fill_rect( p.x, p.y, start, p.h, 0, bg );
        if ( intersects && end < p.w - 1 ) c.fill_rect( p.x + end + 1, p.y, p.w - end - 1, p.h, 0, bg );
    }

    const int mid = p.y + ( p.h - 1 ) / 2;
    c.line( p.x, mid, p.x + p.w - 1, mid, muted );

    for ( int x = 0; x < p.w; ++x ) {
        WaveformPeak peak{};
        if ( !model_.peak_at( x, p.w, peak ) ) continue;

        // Exact endpoint mapping, including -32768 and +32767.
        const int hi = p.y + int( int64_t( 32767 - int( peak.high ) ) * ( p.h - 1 ) / 65535 );
        const int lo = p.y + int( int64_t( 32767 - int( peak.low ) ) * ( p.h - 1 ) / 65535 );

        c.line( p.x + x, hi, p.x + x, lo,
            enabled_ && ( !trim_enabled_ || ( intersects && x >= start && x <= end ) ) ? accent : muted );
    }

    if ( trim_enabled_ ) {
        const uint32_t f[] = { trim.start, trim.end };
        for ( unsigned i = 0; i < 2; ++i ) {
            if ( f[i] < view.start || f[i] > view.end ) continue;

            const int x = model_.pixel_at( f[i], p.w );
            c.line( p.x + x, p.y, p.x + x, p.y + p.h - 1,
                enabled_ ? ( focused_ && end_ == bool( i ) ? ink : accent ) : muted );

            const int l = x > 3 ? x - 3 : 0, r = x + 4 < p.w ? x + 4 : p.w;

            if ( r > l )
                c.fill_rect( p.x + l, p.y + p.h - ( p.h > 7 ? 7 : p.h ), r - l, p.h > 7 ? 7 : p.h, 2,
                    enabled_ ? accent : muted );
        }
    }

    uint32_t head = 0;

    if ( model_.playhead( head ) && head >= view.start && head <= view.end ) {
        const int x = p.x + model_.pixel_at( head, p.w );
        c.line( x, p.y, x, p.y + p.h - 1, ink );
    }

    const int label_h = bounds_.h - p.h;

    if ( label_h > 0 ) {
        char a[24], b[24];

        // Frame-to-time conversion is integer and overflow-safe.
        auto format = [&]( char* out, size_t n, uint32_t frame ) {
            const uint64_t ms = uint64_t( frame ) * 1000 / model_.rate();
            if ( ms <= UINT32_MAX )
                snprintf( out, n, "%lu ms", static_cast<unsigned long>( ms ) );
            else
                snprintf( out, n, "%lu s", static_cast<unsigned long>( ms / 1000 ) );
        };

        format( a, sizeof a, view.start );
        format( b, sizeof b, view.end );

        const int half = p.w / 2;
        PocketGUILabel left( { p.x, p.y + p.h, half, label_h }, a, PocketOSTextSize::Small, muted );
        PocketGUILabel right( { p.x + half, p.y + p.h, p.w - half, label_h }, b, PocketOSTextSize::Small,
            muted, PocketGUITextAlign::Right );

        left.render( c );
        right.render( c );
    }
}

void PocketGUIWaveformView::change( PocketOSAppContext& c, uint32_t frame ) {
    if ( model_.move_marker( end_, frame ) ) {
        if ( changed_ ) changed_( user_, model_.trim() );
        c.invalidate();
    }
}

bool PocketGUIWaveformView::event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( !visible_ || !enabled_ || !trim_enabled_ || !model_.available() ) return false;

    const auto p = plot( c );
    if ( p.w < 2 || p.h < 2 ) return false;

    if ( e.type == PocketOSEventType::DragEnd && dragging_ ) {
        change( c, model_.frame_at( e.x - p.x, p.w ) );
        cancel();
        return true;
    }

    if ( ( e.type == PocketOSEventType::Drag || e.type == PocketOSEventType::Tap ) && dragging_ ) {
        change( c, model_.frame_at( e.x - p.x, p.w ) );
        return true;
    }

    const auto trim = model_.trim();

    if ( e.type == PocketOSEventType::Tap || e.type == PocketOSEventType::DragStart ) {
        if ( !p.contains( e.x, e.y ) ) return false;
        focused_ = true;

        const auto f = model_.frame_at( e.x - p.x, p.w );
        const uint32_t ds = f > trim.start ? f - trim.start : trim.start - f,
                       de = f > trim.end ? f - trim.end : trim.end - f;

        end_ = de < ds || ( de == ds && end_ );
        if ( e.type == PocketOSEventType::DragStart ) dragging_ = true;
        change( c, f );
        return true;
    }

    if ( !focused_ ) return false;

    if ( e.type == PocketOSEventType::KeyEscape ) {
        set_focused( false );
        c.invalidate();
        return true;
    }

    if ( e.type == PocketOSEventType::KeyActivate ) {
        end_ = !end_;
        c.invalidate();
        return true;
    }

    if ( e.type == PocketOSEventType::KeyLeft || e.type == PocketOSEventType::KeyRight ) {
        const uint32_t f = end_ ? trim.end : trim.start;
        const uint32_t next =
            e.type == PocketOSEventType::KeyLeft ? ( f ? f - 1 : 0 ) : ( f < model_.frames() ? f + 1 : f );

        change( c, next );
        return true;
    }

    return false;
}

void PocketGUIPianoKeyboard::render( PocketOSAppContext& c ) {
    if ( !visible_ || bounds_.w <= 0 || bounds_.h <= 0 ) return;

    const auto muted = c.theme_color( PocketOSThemeColor::TextMuted );
    const auto accent = c.theme_color( PocketOSThemeColor::AccentBright );

    c.fill_rect( bounds_.x, bounds_.y, bounds_.w, bounds_.h, 0, muted );

    for ( unsigned pass = 0; pass < 2; ++pass )
        for ( unsigned n = model_.first(); n <= model_.last(); ++n ) {
            const bool black = PianoKeyboardModel::black( n );
            if ( black != ( pass == 1 ) ) continue;

            PianoKeyRect r{};
            if ( !model_.key_rect( n, bounds_.w, bounds_.h, r ) ) continue;

            const int x = bounds_.x + r.x, y = bounds_.y;
            const bool held = model_.held( n );
            const uint16_t fill = !enabled_ ? muted
                : held                      ? accent
                : black                     ? c.rgb565( 35, 42, 52 )
                                            : c.rgb565( 250, 250, 250 );

            c.fill_rect( x, y, r.w, r.h, 0, fill );
            if ( r.w > 2 && r.h > 2 ) c.rect( x, y, r.w, r.h, c.rgb565( 95, 105, 116 ) );

            if ( enabled_ && focused_ && model_.focus() == n && r.w > 4 && r.h > 4 )
                c.rect( x + 1, y + 1, r.w - 2, r.h - 2, accent );

            const int th = c.text_height( PocketOSTextSize::Small );

            if ( legends_ && r.h > th + 4 ) {
                static const char* names[] = {
                    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                char label[12];

                snprintf( label, sizeof label, "%s%d", names[n % 12], int( n / 12 ) - 1 );

                if ( c.text_width( label, PocketOSTextSize::Small ) < r.w - 2 ) {
                    PocketGUILabel l( { x, y + r.h - th - 2, r.w, th }, label, PocketOSTextSize::Small,
                        held || black ? 0xffff : c.rgb565( 32, 40, 48 ), PocketGUITextAlign::Center );
                    l.render( c );
                }
            }
        }
}

bool PocketGUIPianoKeyboard::event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( !visible_ || !enabled_ ) return false;

    if ( e.type == PocketOSEventType::KeyEscape && focused_ ) {
        set_focused( false );
        c.invalidate();
        return true;
    }

    if ( focused_ && ( e.type == PocketOSEventType::KeyLeft || e.type == PocketOSEventType::KeyRight ) ) {
        model_.move_focus( e.type == PocketOSEventType::KeyLeft ? -1 : 1 );
        c.invalidate();
        return true;
    }

    if ( focused_ && e.type == PocketOSEventType::KeyActivate ) {
        if ( model_.press( key_token, model_.focus() ) ) model_.release( key_token );
        c.invalidate();
        return true;
    }

    if ( e.type == PocketOSEventType::DragEnd && pointer_active_ ) {
        model_.release( pointer_token );
        pointer_active_ = false;
        c.invalidate();
        return true;
    }

    const bool start = e.type == PocketOSEventType::DragStart;
    const bool tap = e.type == PocketOSEventType::Tap;
    const bool drag = e.type == PocketOSEventType::Drag;

    if ( !start && !tap && !( drag && pointer_active_ ) ) return false;

    const int pitch = model_.hit( e.x - bounds_.x, e.y - bounds_.y, bounds_.w, bounds_.h );

    if ( pitch < 0 ) {
        if ( pointer_active_ ) {
            model_.release( pointer_token );
            if ( tap ) pointer_active_ = false;
            c.invalidate();
            return true;
        }
        return false;
    }

    focused_ = true;
    if ( start ) pointer_active_ = true;

    if ( model_.press( pointer_token, unsigned( pitch ) ) && tap ) {
        model_.release( pointer_token );
        pointer_active_ = false;
    }

    c.invalidate();
    return true;
}

bool PocketGUILevelMeter::configure( LevelMeterScale scale, unsigned channels ) {
    if ( channels < 1 || channels > 2 ) return false;

    LevelMeterModel candidate;
    if ( !candidate.configure( scale ) ) return false;
    levels_[0] = candidate;
    levels_[1] = candidate;
    channels_ = channels;
    now_ = 0;
    return true;
}

bool PocketGUILevelMeter::update( unsigned channel, int32_t value, bool clip, uint32_t now ) {
    if ( channel >= channels_ ) return false;
    levels_[channel].update( value, clip, now );
    now_ = now;
    return true;
}

bool PocketGUILevelMeter::tick( uint32_t now ) {
    bool changed = false;

    for ( unsigned i = 0; i < channels_; ++i )
        changed |= levels_[i].peak_at( now ) != levels_[i].peak_at( now_ );

    now_ = now;
    return changed;
}

void PocketGUILevelMeter::render( PocketOSAppContext& c ) {
    if ( !visible_ || bounds_.w <= 0 || bounds_.h <= 0 ) return;

    const auto muted = c.theme_color( PocketOSThemeColor::TextMuted );
    const auto normal = custom_colors_ ? normal_ : c.theme_color( PocketOSThemeColor::AccentBright );
    const auto warning = custom_colors_ ? warning_ : c.rgb565( 239, 177, 30 );
    const auto danger = custom_colors_ ? danger_ : c.rgb565( 227, 65, 58 );
    const bool vertical = orientation_ == PocketGUIOrientation::Vertical;
    const int th = c.text_height( PocketOSTextSize::Small );
    PocketGUIRect p = bounds_;

    if ( ( minimum_label_ || maximum_label_ ) && p.h >= 2 * th + 4 ) {
        if ( vertical ) {
            PocketGUILabel hi( { p.x, p.y, p.w, th }, maximum_label_, PocketOSTextSize::Small, muted,
                PocketGUITextAlign::Center );
            PocketGUILabel lo( { p.x, p.y + p.h - th, p.w, th }, minimum_label_, PocketOSTextSize::Small,
                muted, PocketGUITextAlign::Center );

            hi.render( c );
            lo.render( c );
            p.y += th;
            p.h -= 2 * th;
        } else {
            p.h -= th;

            const int half = p.w / 2;
            PocketGUILabel a( { p.x, p.y + p.h, half, th }, minimum_label_, PocketOSTextSize::Small, muted );
            PocketGUILabel b( { p.x + half, p.y + p.h, p.w - half, th }, maximum_label_,
                PocketOSTextSize::Small, muted, PocketGUITextAlign::Right );

            a.render( c );
            b.render( c );
        }
    }

    const int breadth = vertical ? p.w : p.h, length = vertical ? p.h : p.w;
    const int gap = channels_ == 2 && breadth > 5 ? 2 : 0;
    const int usable = breadth - gap;

    if ( usable < int( channels_ ) || length < 1 ) return;

    for ( unsigned i = 0; i < channels_; ++i ) {
        const int a = usable * int( i ) / int( channels_ ) + int( i ) * gap;
        const int b = usable * int( i + 1 ) / int( channels_ ) + int( i ) * gap;
        const int x = vertical ? p.x + a : p.x, y = vertical ? p.y : p.y + a, w = vertical ? b - a : p.w,
                  h = vertical ? p.h : b - a;

        c.fill_rect( x, y, w, h, 0, c.theme_color( PocketOSThemeColor::Surface ) );

        const auto& m = levels_[i];

        if ( !m.available() ) {
            c.line( x, y, x + w - 1, y + h - 1, muted );
            continue;
        }

        const unsigned n = m.pixels( m.level(), unsigned( length ) );
        const unsigned warn = m.pixels( m.scale().warning, unsigned( length ) );
        const unsigned high = m.pixels( m.scale().danger, unsigned( length ) );
        auto segment = [&]( unsigned from, unsigned to, uint16_t color ) {
            if ( to <= from ) return;
            if ( vertical )
                c.fill_rect( x, y + h - int( to ), w, int( to - from ), 0, color );
            else
                c.fill_rect( x + int( from ), y, int( to - from ), h, 0, color );
        };

        if ( segmented_ ) {
            for ( unsigned pos = 0; pos < n; pos += 4 ) {
                unsigned end = pos + 3 < n ? pos + 3 : n;
                segment( pos, end, pos >= high ? danger : pos >= warn ? warning : normal );
            }
        } else {
            segment( 0, n < warn ? n : warn, normal );
            if ( n > warn ) segment( warn, n < high ? n : high, warning );
            if ( n > high ) segment( high, n, danger );
        }

        if ( m.scale().show_peak ) {
            unsigned peak = m.pixels( m.peak_at( now_ ), unsigned( length ) );
            if ( peak ) --peak;

            const auto ink = c.theme_color( PocketOSThemeColor::Text );

            if ( vertical )
                c.line( x, y + h - 1 - int( peak ), x + w - 1, y + h - 1 - int( peak ), ink );
            else
                c.line( x + int( peak ), y, x + int( peak ), y + h - 1, ink );
        }

        if ( m.clipped() ) {
            if ( vertical )
                c.fill_rect( x, y, w, h > 3 ? 3 : h, 0, danger );
            else
                c.fill_rect( x + w - ( w > 3 ? 3 : w ), y, w > 3 ? 3 : w, h, 0, danger );
        }
    }
}

void PocketGUIDataGrid::set_geometry( int w, int h, int row_header, int column_header ) {
    cell_w_ = w < 12 ? 12 : w;
    row_h_ = h < 12 ? 12 : h;
    row_header_ = row_header < 0 ? 0 : row_header;
    column_header_ = column_header < 0 ? 0 : column_header;
    layout();
}

PocketGUIRect PocketGUIDataGrid::body() const {
    const int left = row_header_ < bounds_.w ? row_header_ : bounds_.w;
    const int top = column_header_ < bounds_.h ? column_header_ : bounds_.h;
    return { bounds_.x + left, bounds_.y + top, bounds_.w - left, bounds_.h - top };
}

void PocketGUIDataGrid::layout() {
    const auto p = body();
    // Complete cells only; partial last row/column left as background.
    model_.viewport( p.h > 0 ? uint32_t( p.h / row_h_ ) : 0, p.w > 0 ? uint32_t( p.w / cell_w_ ) : 0 );
}

void PocketGUIDataGrid::label(
    PocketOSAppContext& c, DataGridLabel kind, DataGridCell cell, PocketGUIRect rect, uint16_t ink ) {
    if ( rect.w < 3 || rect.h < c.text_height( PocketOSTextSize::Small ) ) return;

    char value[64] = {};

    if ( text_ )
        text_( user_, kind, cell, value, sizeof value );
    else if ( kind != DataGridLabel::Cell )
        snprintf( value, sizeof value, "%lu",
            static_cast<unsigned long>( kind == DataGridLabel::RowHeader ? cell.row : cell.column ) );

    value[sizeof value - 1] = 0;

    PocketGUILabel l( { rect.x + 1, rect.y, rect.w - 2, rect.h }, value, PocketOSTextSize::Small, ink,
        PocketGUITextAlign::Center );
    l.render( c );
}

void PocketGUIDataGrid::render( PocketOSAppContext& c ) {
    if ( !visible_ || bounds_.w <= 0 || bounds_.h <= 0 ) return;
    layout();

    const auto p = body();
    const auto bg = c.theme_color( PocketOSThemeColor::Background ),
               surface = c.theme_color( PocketOSThemeColor::Surface );
    const auto ink = c.theme_color( PocketOSThemeColor::Text ),
               muted = c.theme_color( PocketOSThemeColor::TextMuted );
    const auto accent = c.theme_color( PocketOSThemeColor::AccentBright );

    c.fill_rect( bounds_.x, bounds_.y, bounds_.w, bounds_.h, 0, surface );

    const auto selected = model_.selection();

    for ( uint32_t col = 0; col < model_.visible_columns(); ++col ) {
        PocketGUIRect rect{ p.x + int( col ) * cell_w_, bounds_.y, cell_w_, p.y - bounds_.y };
        if ( rect.h > 0 ) {
            const DataGridCell cell{ UINT32_MAX, model_.left() + col };
            const auto style = style_ ? style_( user_, DataGridLabel::ColumnHeader, cell ) : DataGridStyle{};

            if ( style.has_background )
                c.fill_rect( rect.x, rect.y, rect.w - 1, rect.h, 0, style.background );

            label( c, DataGridLabel::ColumnHeader, cell, rect,
                enabled_ ? ( style.has_ink ? style.ink : ink ) : muted );
        }
    }

    for ( uint32_t row = 0; row < model_.visible_rows(); ++row ) {
        const int y = p.y + int( row ) * row_h_;
        PocketGUIRect header{ bounds_.x, y, p.x - bounds_.x, row_h_ };

        if ( header.w > 0 ) {
            const DataGridCell cell{ model_.top() + row, UINT32_MAX };
            const auto style = style_ ? style_( user_, DataGridLabel::RowHeader, cell ) : DataGridStyle{};

            if ( style.has_background )
                c.fill_rect( header.x, header.y, header.w, header.h - 1, 0, style.background );

            label( c, DataGridLabel::RowHeader, cell, header,
                enabled_ ? ( style.has_ink ? style.ink : ink ) : muted );
        }

        for ( uint32_t col = 0; col < model_.visible_columns(); ++col ) {
            DataGridCell cell{};
            if ( !model_.cell( row, col, cell ) ) continue;

            PocketGUIRect r{ p.x + int( col ) * cell_w_, y, cell_w_, row_h_ };
            const bool on = selected == cell;
            const auto style = style_ ? style_( user_, DataGridLabel::Cell, cell ) : DataGridStyle{};

            c.fill_rect( r.x, r.y, r.w - 1, r.h - 1, 0,
                on && focused_ && enabled_ ? accent
                    : style.has_background ? style.background
                                           : bg );
            if ( on ) c.rect( r.x, r.y, r.w - 1, r.h - 1, enabled_ ? accent : muted );
            label( c, DataGridLabel::Cell, cell, r,
                on && focused_ && enabled_ ? 0xffff
                    : enabled_             ? ( style.has_ink ? style.ink : ink )
                                           : muted );
        }
    }
}

bool PocketGUIDataGrid::event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( !visible_ || !enabled_ || bounds_.w <= 0 || bounds_.h <= 0 ) return false;
    layout();

    const auto p = body();

    if ( e.type == PocketOSEventType::DragStart && p.contains( e.x, e.y ) ) {
        dragging_ = true;
        drag_moved_ = false;
        drag_x_ = e.x;
        drag_y_ = e.y;
        drag_top_ = model_.top();
        drag_left_ = model_.left();
        return true;
    }

    if ( dragging_ && ( e.type == PocketOSEventType::Drag || e.type == PocketOSEventType::DragEnd ) ) {
        model_.scroll( drag_top_, drag_left_ );
        model_.scroll_by( ( drag_y_ - int( e.y ) ) / row_h_, ( drag_x_ - int( e.x ) ) / cell_w_ );
        drag_moved_ |= model_.top() != drag_top_ || model_.left() != drag_left_;
        if ( e.type == PocketOSEventType::DragEnd ) dragging_ = false;
        c.invalidate();
        return true;
    }

    if ( e.type == PocketOSEventType::Tap && dragging_ && drag_moved_ ) return true;

    if ( e.type == PocketOSEventType::Tap && p.contains( e.x, e.y ) ) {
        DataGridCell cell{};

        if ( !model_.cell( uint32_t( e.y - p.y ) / unsigned( row_h_ ),
                 uint32_t( e.x - p.x ) / unsigned( cell_w_ ), cell ) )
            return false;

        const bool activate = focused_ && model_.selection() == cell;
        focused_ = true;
        model_.select( cell );
        notify( activate && !read_only_ ? DataGridAction::Activate : DataGridAction::Select );
        c.invalidate();
        return true;
    }

    if ( !focused_ ) return false;

    int row = 0, col = 0;

    switch ( e.type ) {
    case PocketOSEventType::KeyLeft:
        col = -1;
        break;
    case PocketOSEventType::KeyRight:
        col = 1;
        break;
    case PocketOSEventType::KeyUp:
        row = -1;
        break;
    case PocketOSEventType::KeyDown:
        row = 1;
        break;
    case PocketOSEventType::KeyPreviousPage:
        row = -int( model_.visible_rows() );
        break;
    case PocketOSEventType::KeyNextPage:
        row = int( model_.visible_rows() );
        break;
    case PocketOSEventType::KeyActivate:
        if ( read_only_ || !model_.valid( model_.selection() ) ) return false;
        notify( DataGridAction::Activate );
        return true;
    case PocketOSEventType::KeyEscape:
        set_focused( false );
        c.invalidate();
        return true;
    default:
        return false;
    }

    if ( !model_.move( row, col ) ) return false;
    notify( DataGridAction::Select );
    c.invalidate();
    return true;
}

} // namespace pocketos
