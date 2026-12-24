//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - theme
//

// Includes
#include "pocketos/internal.h"
namespace pocketos {
bool service_theme_init( ServiceContext& c ) {
    c.push( "edit_index", PocketOSValue::integer( -1 ) );
    return true;
}

void service_theme_update( ServiceContext& c ) {
    auto* s = S( c.os() );

    if ( s->service_registry.get_bool( "/THEME/toggle", false ) ) {
        const uint16_t old_bg = c.os()->theme_color( ThemeBackgroundLow );
        s->theme_dark = !s->theme_dark;
        s->silk.begin_theme_transition( *c.os(), old_bg, s->theme_dark );
        c.push( "toggle", PocketOSValue::boolean( false ) );
        c.os()->invalidate();
    }

    auto& t = s->theme_dark ? s->dark : s->light;
    const int edit = s->service_registry.get_int( "/THEME/edit_index", -1 );

    if ( edit >= 0 && edit < ThemeSlotCount ) {
        const int value = s->service_registry.get_int( "/THEME/edit_color", t.color[edit] );
        t.color[edit] = (uint16_t)value;
        c.push( "edit_index", PocketOSValue::integer( -1 ) );
        c.os()->invalidate();
    }

    c.push( "dark", PocketOSValue::boolean( s->theme_dark ) );
    c.push( "mode", PocketOSValue::string( s->theme_dark ? "DARK" : "LIGHT" ) );

    for ( int i = 0; i < ThemeSlotCount; ++i ) {
        char k[8];
        snprintf( k, sizeof( k ), "c%d", i );
        c.push( k, PocketOSValue::integer( t.color[i] ) );
    }
}
}
