//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - keyboard
//

#pragma once
// Includes
#include "pocketos/gui.h"

namespace pocketos {

// Bounded single-line editor. The font/transport currently supports ASCII.
// The session owns its contents, not a pointer into an application's stack.
class PocketGUITextField final : public PocketGUIObject {
public:
    static constexpr size_t capacity = 128;
    using PocketGUIObject::PocketGUIObject;

    void begin( const char* initial, const char* placeholder, size_t limit ) {
        limit_ = limit > capacity ? capacity : limit;
        if ( !limit_ ) limit_ = 1;
        length_ = cursor_ = 0;

        for ( size_t i = 0; initial && initial[i] && length_ + 1 < limit_; ++i )
            if ( initial[i] >= 32 && initial[i] <= 126 ) value_[length_++] = initial[i];

        cursor_ = length_;
        value_[length_] = 0;

        for ( size_t i = 0; i < capacity; ++i ) {
            hint_[i] = placeholder && *placeholder ? *placeholder++ : 0;
        }

        hint_[capacity - 1] = 0;
        focused_ = true;
    }

    const char* value() const { return value_; }

    size_t cursor() const { return cursor_; }

    bool focused() const { return focused_; }

    void finish() { focused_ = false; }

    bool insert( uint32_t ch ) {
        if ( ch < 32 || ch > 126 || length_ + 1 >= limit_ ) return false;

        for ( size_t i = length_ + 1; i > cursor_; --i )
            value_[i] = value_[i - 1];

        value_[cursor_++] = char( ch );
        ++length_;
        return true;
    }

    bool erase() {
        if ( !cursor_ ) return false;
        --cursor_;

        for ( size_t i = cursor_; i < length_; ++i )
            value_[i] = value_[i + 1];

        --length_;
        return true;
    }

    bool move( int direction ) {
        if ( direction < 0 && cursor_ ) {
            --cursor_;
            return true;
        }

        if ( direction > 0 && cursor_ < length_ ) {
            ++cursor_;
            return true;
        }

        return false;
    }

    bool move_cursor_to( PocketOSAppContext& c, PocketGUIRect r, int x, int y ) {
        if ( !focused_ || !r.contains( x, y ) || r.w < 8 || r.h < 6 ) return false;

        const int pad = r.h / 7 + 2, height = r.h * 3 / 5, space = r.w - 2 * pad - 2;
        if ( space <= 0 ) return false;

        const auto first = first_visible( c, height, space );
        char prefix[capacity] = {};
        int prev = 0;
        size_t next = first;
        const int target = x - r.x - pad;

        for ( size_t i = first; i < length_; ++i ) {
            prefix[i - first] = value_[i];

            const int w = c.text_width_at_height( prefix, PocketOSTextSize::Normal, height );
            if ( w > space || target < ( prev + w ) / 2 ) break;
            next = i + 1;
            prev = w;
        }

        cursor_ = next;
        c.invalidate();
        return true;
    }

    bool event( PocketOSAppContext& c, const PocketOSEvent& e ) override {
        if ( !focused_ ) return false;

        switch ( e.type ) {
        case PocketOSEventType::Tap:
            return move_cursor_to( c, bounds_, e.x, e.y );
        case PocketOSEventType::TextInsert:
            insert( e.character );
            break;
        case PocketOSEventType::TextErase:
            erase();
            break;
        case PocketOSEventType::KeyLeft:
            move( -1 );
            break;
        case PocketOSEventType::KeyRight:
            move( 1 );
            break;
        default:
            return false;
        }

        c.invalidate();
        return true;
    }

    void render( PocketOSAppContext& c ) override {
        if ( visible_ ) render_at( c, bounds_ );
    }

    void render_at( PocketOSAppContext& c, PocketGUIRect r ) const {
        if ( r.w < 8 || r.h < 6 ) return;

        const int pad = r.h / 7 + 2, height = r.h * 3 / 5;
        if ( r.w <= 2 * pad + 2 ) return;

        const auto surface = c.theme_color( PocketOSThemeColor::Surface );
        const auto muted = c.theme_color( PocketOSThemeColor::TextMuted );
        const auto ink = c.theme_color( PocketOSThemeColor::Background ) > 0x7fff
            ? muted
            : c.theme_color( PocketOSThemeColor::Text );

        c.fill_rect( r.x, r.y, r.w, r.h, r.h / 4, surface );

        const int space = r.w - 2 * pad - 2;
        const auto size = PocketOSTextSize::Normal;
        char visible[capacity] = {};
        const size_t first = first_visible( c, height, space );

        for ( size_t i = first; i < cursor_; ++i )
            visible[i - first] = value_[i];

        const int caret_x = r.x + pad + c.text_width_at_height( visible, size, height );
        const char* source = length_ ? value_ + first : hint_;
        size_t n = 0;

        while ( source[n] && n + 1 < capacity ) {
            visible[n] = source[n];
            visible[n + 1] = 0;

            if ( c.text_width_at_height( visible, size, height ) > space ) {
                visible[n] = 0;
                break;
            }

            ++n;
        }

        const int y = r.y + ( r.h - height ) / 2;
        c.text_at_height( r.x + pad, y, size, height, length_ ? ink : muted, visible );

        if ( focused_ && ( !c.animations_enabled() || c.millis() % 1000 < 600 ) )
            c.fill_rect( caret_x, y, 2, height, 0, c.rgb565( 20, 90, 145 ) );
    }

private:

    size_t first_visible( PocketOSAppContext& c, int height, int space ) const {
        char prefix[capacity] = {};
        size_t first = 0;

        while ( first < cursor_ ) {
            size_t n = 0;

            for ( size_t i = first; i < cursor_; ++i )
                prefix[n++] = value_[i];

            prefix[n] = 0;
            if ( c.text_width_at_height( prefix, PocketOSTextSize::Normal, height ) <= space ) break;
            ++first;
        }

        return first;
    }

    char value_[capacity] = {}, hint_[capacity] = {};
    size_t limit_ = capacity, length_ = 0, cursor_ = 0;
    bool focused_ = false;
};

// Vincent's six-band layout: edit field / suggestion band / QWERTY rows /
// bottom row. Backspace above, L-shaped Enter, blue special keys, press bubble.
// A single layout visitor is used for painting and hit-testing.
class PocketGUIOnScreenKeyboard final {
public:

    enum Key : uint16_t { None = 0, Shift = 1, Mode, Emoji, Cancel, Erase, Submit };

    struct Hit {
        PocketGUIRect rect{};
        uint16_t code = 0;
    };

    void reset( bool initial_shift = true ) {
        shift_ = initial_shift;
        mode_ = 0;
        pressed_ = {};
        held_ = false;
        pressed_at_ = released_ = 0;
    }

    bool numbers() const { return mode_ == 1; }

    bool shifted() const { return shift_; }

    // Original TODO timing: immediate visual feedback, 75 ms expansion,
    // 130 ms return. No scheduler reference to app-local animation state.
    unsigned preview_percent( uint32_t now, bool animations ) const {
        if ( !pressed_.code ) return 0;
        if ( !animations ) return held_ ? 100 : 0;

        const uint32_t elapsed = now - ( held_ ? pressed_at_ : released_ );
        if ( held_ ) return elapsed >= 75 ? 100 : 75 + unsigned( elapsed * 25 / 75 );
        return elapsed >= 130 ? 0 : 100 - unsigned( elapsed * 100 / 130 );
    }

    PocketGUIRect field( PocketGUIRect b ) const {
        auto r = cell( b, 0, 0, 17, 1 );
        const int pad = r.h / 10;

        r.x += pad;
        r.w -= 2 * pad;
        r.y += pad;
        r.h -= 2 * pad;
        return r;
    }

    Hit hit( PocketGUIRect b, int x, int y ) const {
        Hit result{};
        visit( b, [&]( PocketGUIRect r, uint16_t key, const char*, bool ) {
            if ( r.contains( x, y ) ) result = { r, key };
        } );
        return result;
    }

    uint16_t event( PocketGUIRect b, const PocketOSEvent& e, uint32_t now ) {
        if ( e.type == PocketOSEventType::DragStart || e.type == PocketOSEventType::Drag ) {
            const auto next = hit( b, e.x, e.y );
            if ( !held_ || next.code != pressed_.code ) pressed_at_ = now;
            pressed_ = next;
            held_ = true;
            return None;
        }

        if ( e.type == PocketOSEventType::DragEnd ) {
            held_ = false;
            released_ = now;
            return None;
        }

        if ( e.type != PocketOSEventType::Tap ) {
            held_ = false;
            pressed_ = {};
            return None;
        }

        pressed_ = hit( b, e.x, e.y );
        held_ = false;
        released_ = now;

        const auto key = pressed_.code;

        if ( key == Shift ) {
            shift_ = !shift_;
            return None;
        }

        if ( key == Mode ) {
            mode_ = mode_ == 1 ? 0 : 1;
            return None;
        }

        if ( key == Emoji ) {
            mode_ = mode_ == 2 ? 0 : 2;
            return None;
        }

        if ( key >= 33 && key <= 126 && mode_ == 0 ) shift_ = false;
        return key;
    }

    void render( PocketOSAppContext& c, PocketGUIRect b, const PocketGUITextField& edit ) const {
        if ( b.w < 40 || b.h < 36 ) return;

        const auto bg = c.theme_color( PocketOSThemeColor::Background );
        const auto surface = c.theme_color( PocketOSThemeColor::Surface );
        const auto ink = bg > 0x7fff ? c.theme_color( PocketOSThemeColor::TextMuted )
                                     : c.theme_color( PocketOSThemeColor::Text );
        const auto band = uint16_t( ( ( ( ( ( bg >> 11 ) & 31 ) + ( ( surface >> 11 ) & 31 ) ) / 2 ) << 11 ) |
            ( ( ( ( ( bg >> 5 ) & 63 ) + ( ( surface >> 5 ) & 63 ) ) / 2 ) << 5 ) |
            ( ( ( bg & 31 ) + ( surface & 31 ) ) / 2 ) );
        const auto blue = c.rgb565( 20, 90, 145 ), preview = c.rgb565( 36, 143, 226 ),
                   white = uint16_t( 0xffff );

        c.fill_rect( b.x, b.y, b.w, b.h, 0, band );
        c.fill_rect( b.x, b.y + b.h / 6, b.w, b.h * 2 / 6 - b.h / 6, 0, bg );
        edit.render_at( c, field( b ) );

        // No fabricated word predictions: reserve this band for future suggestions,
        // with Cancel providing a touch-only way to abandon an edit.
        visit( b, [&]( PocketGUIRect r, uint16_t key, const char* label, bool special ) {
            if ( r.w < 3 || r.h < 3 ) return;

            const int radius = ( r.w < r.h ? r.w : r.h ) / 4;
            const bool active =
                pressed_.code == key && preview_percent( c.millis(), c.animations_enabled() ) > 0;
            const auto color = active ? preview : ( special ? blue : surface );

            c.fill_rect( r.x, r.y, r.w, r.h, radius, color );
            if ( key == Submit && r.y < b.y + b.h * 5 / 6 ) return; // upper leg, no duplicate icon

            if ( key == Submit ) {
                const auto upper = cell( b, 17, 4, 3, 1 );

                // The right edge is continuous across the two rows; no notch
                // between the two areas of Vincent's original L-shaped key.
                const int top = upper.y + upper.h / 2, bottom = r.y + r.h / 2;

                c.fill_rect( upper.x, top, upper.w, bottom - top, 0, color );
            }

            const auto fg = special || active ? white : ink;
            const int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
            int d = ( r.w < r.h ? r.w : r.h ) / 3;

            if ( d < 2 ) return;

            if ( key == Shift ) {
                c.fill_triangle( cx, cy - d, cx - d, cy + 1, cx + d, cy + 1, fg );
                c.fill_rect( cx - d / 2, cy, d, d, 0, fg );
            } else if ( key == Erase ) {
                if ( d > r.w / 5 ) d = r.w / 5;
                if ( d < 2 ) return;
                c.fill_triangle( cx - d * 2, cy, cx - d, cy - d, cx - d, cy + d, fg );
                c.fill_rect( cx - d, cy - d, 2 * d, 2 * d + 1, 0, fg );

                for ( int i = -d / 6; i <= d / 6; ++i ) {
                    c.line( cx - d / 2 + i, cy - d / 2, cx + d / 2 + i, cy + d / 2, color );
                    c.line( cx + d / 2 + i, cy - d / 2, cx - d / 2 + i, cy + d / 2, color );
                }
            } else if ( key == Submit ) {
                const auto upper = cell( b, 17, 4, 3, 1 );
                const int stem = upper.x + upper.w / 2, thick = d;
                const int tip = r.x + r.w / 3, joint = tip + d;
                const int start = upper.y + upper.h * 2 / 3;

                c.fill_rect( stem - thick / 2, start, thick, cy + thick / 2 - start, 0, fg );
                if ( stem > joint ) c.fill_rect( joint, cy - thick / 2, stem - joint, thick, 0, fg );
                c.fill_triangle( tip, cy, joint, cy - d, joint, cy + d, fg );
            } else if ( key == Emoji ) {
                c.fill_circle( cx, cy, d, fg );
                c.fill_circle( cx - d / 3, cy - d / 4, d / 7, color );
                c.fill_circle( cx + d / 3, cy - d / 4, d / 7, color );
                c.fill_circle( cx, cy + d / 4, d / 2, color );
                c.fill_rect( cx - d / 2, cy - d / 4, d + 1, d / 2, 0, fg );
                c.fill_rect( cx - d / 3, cy + d / 5, 2 * d / 3 + 1, d / 7 + 1, 0, fg );
            } else {
                int h = key == Cancel ? r.h / 3 : r.h * 3 / 5;

                while ( h > 1 && c.text_width_at_height( label, PocketOSTextSize::Normal, h ) > r.w - 2 )
                    --h;

                const int w = c.text_width_at_height( label, PocketOSTextSize::Normal, h );

                if ( w <= r.w - 2 )
                    c.text_at_height( cx - w / 2, cy - h / 2, PocketOSTextSize::Normal, h, fg, label );
            }
        } );

        // Draw the pop-up LAST, above every key, while held and briefly after release.
        const unsigned progress = preview_percent( c.millis(), c.animations_enabled() );

        if ( pressed_.code > 32 && pressed_.code <= 126 && pressed_.code != ' ' && progress ) {
            const auto r = pressed_.rect;
            int radius = r.w * 3 / 5;

            if ( radius > r.h * 2 / 3 ) radius = r.h * 2 / 3;
            radius = radius * int( 60 + progress * 40 / 100 ) / 100;
            if ( radius < 2 ) return;

            int cx = r.x + r.w / 2;
            if ( cx - radius < b.x ) cx = b.x + radius;
            if ( cx + radius >= b.x + b.w ) cx = b.x + b.w - radius - 1;

            const int cy = r.y - radius - r.h / 6;

            if ( cy - radius >= b.y ) {
                c.fill_triangle( cx - radius / 2, cy + radius / 2, cx + radius / 2, cy + radius / 2,
                    r.x + r.w / 2, r.y + r.h / 3, preview );
                c.fill_circle( cx, cy, radius, preview );

                char ch[2] = { char( pressed_.code ), 0 };
                const int h = radius * 6 / 5;
                const int w = c.text_width_at_height( ch, PocketOSTextSize::Normal, h );

                if ( w <= 2 * radius )
                    c.text_at_height( cx - w / 2, cy - h / 2, PocketOSTextSize::Normal, h, white, ch );
            }
        }
    }

private:
    bool shift_ = true, held_ = false;
    uint8_t mode_ = 0;
    Hit pressed_{};
    uint32_t pressed_at_ = 0, released_ = 0;

    static PocketGUIRect cell( PocketGUIRect b, int column, int row, int span, int rows ) {
        int gap = b.w / 700 + 1;
        if ( gap > b.h / 30 + 1 ) gap = b.h / 30 + 1;

        const int x = b.x + b.w * column / 20, y = b.y + b.h * row / 6;
        return { x + gap, y + gap, b.w * ( column + span ) / 20 - b.w * column / 20 - 2 * gap,
            b.h * ( row + rows ) / 6 - b.h * row / 6 - 2 * gap };
    }

    template <class Visitor> void visit( PocketGUIRect b, Visitor emit ) const {
        if ( b.w < 40 || b.h < 36 ) return;
        emit( cell( b, 17, 0, 3, 1 ), Erase, "", true );
        emit( cell( b, 0, 1, 3, 1 ), Cancel, "Cancel", false );

        static const char* alpha[] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
        static const char* numbers[] = { "1234567890", "-/:;()$&@", ".,?!'_\"" };
        static const char* symbols[] = { "!@#$%^&*()", "[]{}<>~|/", ";:=_+-?" };

        for ( int row = 0; row < 3; ++row ) {
            const char* keys = mode_ == 1 ? numbers[row] : mode_ == 2 ? symbols[row] : alpha[row];
            const int count = row == 0 ? 10 : row == 1 ? 9 : 7;
            const int start = row == 0 ? 0 : row == 1 ? 1 : 3;

            for ( int i = 0; i < count; ++i ) {
                char ch = keys[i];
                if ( !mode_ && !shift_ ) ch = char( ch + 'a' - 'A' );

                char label[2] = { ch, 0 };
                emit( cell( b, start + 2 * i, row + 2, 2, 1 ), uint16_t( ch ), label, false );
            }
        }

        emit( cell( b, 0, 4, 3, 1 ), Shift, "", true );
        emit( cell( b, 17, 4, 3, 1 ), Submit, "", true );
        emit( cell( b, 0, 5, 3, 1 ), Mode, mode_ == 1 ? "ABC" : "123", true );
        emit( cell( b, 3, 5, 3, 1 ), Emoji, "", true );
        emit( cell( b, 6, 5, 9, 1 ), ' ', "", false );
        emit( cell( b, 15, 5, 5, 1 ), Submit, "", true );
    }
};
} // namespace pocketos
