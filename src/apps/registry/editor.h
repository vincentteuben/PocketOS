//
//  ####  #####  #### #####  #### ##### ####  #   #
//  #   # #     #       #   #       #   #   #  # #
//  ####  ####  #  ##   #    ###    #   ####    #
//  #  #  #     #   #   #       #   #   #  #    #
//  #   # #####  #### ##### ####    #   #   #   #
//
//  PocketOS - registry - editor
//

#pragma once
// Includes
#include "pocketos/registry_schema.h"
#include "apps/system/layout.h"
#include "apps/app_support.h"

namespace pocketos_registry_ui {
using namespace pocketos_system;
using namespace pocketos_registry;

struct Editor {
    int spec = -1, draft = 0;
    bool failed = false;
};

inline const char* group( PocketOSRegistryLayer layer ) {
    constexpr const char* names[] = { "CORE", "DRIVERS", "SERVICES", "APPS" };
    return names[static_cast<unsigned>( layer )];
}

inline void format( const PocketOSValue& v, char* out, size_t size ) {
    switch ( v.type ) {
    case Type::Bool:
        snprintf( out, size, "%s", v.b ? "true" : "false" );
        break;
    case Type::Int:
        snprintf( out, size, "%ld", static_cast<long>( v.i ) );
        break;
    case Type::Float:
        snprintf( out, size, "%.3f", v.f );
        break;
    case Type::String:
        snprintf( out, size, "%s", v.s );
        break;
    default:
        snprintf( out, size, "--" );
        break;
    }
}

inline bool control_row( PocketOSAppContext& c, const Control& spec, PocketOSRegistryRow& out ) {
    if ( !spec.enabled || !spec.editable ) return false;
    out = {};
    out.layer = PocketOSRegistryLayer::Services;
    snprintf( out.path, sizeof( out.path ), "/%s/%s", spec.service, spec.key );
    return c.service_read( spec.service, spec.key, out.value ) && out.value.type == spec.type;
}

inline int count( PocketOSAppContext& c, bool settings ) {
    if ( !settings ) return static_cast<int>( c.registry_count() );

    int n = 0;
    PocketOSRegistryRow out{};

    for ( const auto& spec : controls )
        if ( control_row( c, spec, out ) ) ++n;

    return n;
}

inline bool read( PocketOSAppContext& c, bool settings, int index, PocketOSRegistryRow& out ) {
    if ( index < 0 ) return false;
    if ( !settings ) return c.registry_read( static_cast<size_t>( index ), out );

    for ( const auto& spec : controls )
        if ( control_row( c, spec, out ) && index-- == 0 ) return true;

    return false;
}

inline int spec_index( const PocketOSRegistryRow& row ) {
    if ( row.layer != PocketOSRegistryLayer::Services ) return -1;

    for ( size_t i = 0; i < sizeof( controls ) / sizeof( controls[0] ); ++i ) {
        const auto& spec = controls[i];
        char path[64];

        snprintf( path, sizeof( path ), "/%s/%s", spec.service, spec.key );

        if ( spec.enabled && spec.editable && spec.type == row.value.type && equal( row.path, path ) )
            return static_cast<int>( i );
    }

    return -1;
}

inline bool begin( Editor& e, const PocketOSRegistryRow& row ) {
    const int index = spec_index( row );
    if ( index < 0 ) return false;

    const auto& s = controls[index];
    e = { index, clamp( number( row.value ), edit_min( s ), edit_max( s ) ), false };
    return true;
}

inline void adjust( Editor& e, int direction ) {
    const auto& s = controls[e.spec];

    if ( s.type == Type::Bool )
        e.draft = !e.draft;
    else
        e.draft = clamp( e.draft + direction * s.step, edit_min( s ), edit_max( s ) );

    e.failed = false;
}

inline bool save( PocketOSAppContext& c, Editor& e ) {
    const auto& s = controls[e.spec];
    PocketOSRegistryRow row{};

    if ( !control_row( c, s, row ) || !c.registry_write( row, value( s, e.draft ) ) ) {
        e.failed = true;
        return false;
    }

    e = {};
    return true;
}

inline void text(
    PocketOSAppContext& c, Rect r, const char* value, int h, uint16_t color, bool center = true ) {
    if ( r.w <= 0 || r.h <= 0 ) return;
    h = clamp( h, 1, r.h );

    char copy[96];
    snprintf( copy, sizeof( copy ), "%s", value );

    const auto size = PocketOSTextSize::Normal;

    while ( h > 5 && c.text_width_at_height( copy, size, h ) > r.w )
        --h;

    size_t n = strlen( copy );

    while ( n && c.text_width_at_height( copy, size, h ) > r.w )
        copy[--n] = 0;

    c.text_at_height( r.x + ( center ? ( r.w - c.text_width_at_height( copy, size, h ) ) / 2 : 0 ),
        r.y + ( r.h - h ) / 2, size, h, color, copy );
}

inline void button( PocketOSAppContext& c, Rect r, const char* label, int h ) {
    c.ui_round_rect( r.x, r.y, r.w, r.h, larger( 1, r.h / 6 ), c.theme_color( PocketOSThemeColor::Surface ) );
    text( c, r, label, h, c.theme_color( PocketOSThemeColor::Text ) );
}

inline Rect minus_box( const Layout& l ) {
    return l.ref( 30, 104, 62, 47 );
}

inline Rect plus_box( const Layout& l ) {
    return l.ref( 268, 104, 62, 47 );
}

inline void draw_editor( PocketOSAppContext& c, const Layout& l, const Editor& e ) {
    const auto& spec = controls[e.spec];
    char path[64], value_text[40], range[50];

    snprintf( path, sizeof( path ), "/%s/%s", spec.service, spec.key );

    if ( spec.type == Type::Bool )
        snprintf( value_text, sizeof( value_text ), "%s", e.draft ? "ON" : "OFF" );
    else
        snprintf( value_text, sizeof( value_text ), "%d %s", e.draft, spec.unit );

    snprintf( range, sizeof( range ), "%s | %ld .. %ld", type_name( spec.type ), (long)edit_min( spec ),
        (long)edit_max( spec ) );

    const auto ink = c.theme_color( PocketOSThemeColor::Text ),
               muted = c.theme_color( PocketOSThemeColor::TextMuted );
    text( c, l.header, "Registry editor", l.font( 16 ), ink );
    text( c, l.ref( 18, 43, 324, 26 ), path, l.font( 16 ), ink );
    text( c, l.ref( 18, 72, 324, 18 ), range, l.font( 11 ), muted );
    button( c, minus_box( l ), "-", l.font( 24 ) );
    button( c, plus_box( l ), "+", l.font( 24 ) );
    text( c, l.ref( 96, 104, 168, 47 ), value_text, l.font( 26 ), ink );
    text( c, l.ref( 18, 162, 324, 38 ), e.failed ? "Rejected - value unchanged" : "Apply to running system",
        l.font( 12 ), muted );
    button( c, l.previous, "Cancel", l.font( 11 ) );
    button( c, l.details, "Apply", l.font( 13 ) );
}

inline bool edit_event( PocketOSAppContext& c, const Layout& l, Editor& e, const PocketOSEvent& event ) {
    const auto t = event.type;

    if ( t == PocketOSEventType::KeyEscape ||
        ( t == PocketOSEventType::Tap && l.previous.contains( event.x, event.y ) ) ) {
        e = {};
        c.invalidate();
        return true;
    }

    if ( t == PocketOSEventType::KeyActivate ||
        ( t == PocketOSEventType::Tap && l.details.contains( event.x, event.y ) ) ) {
        save( c, e );
        c.invalidate();
        return true;
    }

    if ( t == PocketOSEventType::KeyLeft || t == PocketOSEventType::KeyDown ||
        ( t == PocketOSEventType::Tap && minus_box( l ).contains( event.x, event.y ) ) ) {
        adjust( e, -1 );
        c.invalidate();
        return true;
    }

    if ( t == PocketOSEventType::KeyRight || t == PocketOSEventType::KeyUp ||
        ( t == PocketOSEventType::Tap && plus_box( l ).contains( event.x, event.y ) ) ) {
        adjust( e, 1 );
        c.invalidate();
        return true;
    }

    return false;
}
}
