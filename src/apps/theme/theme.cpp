//
//  ##### #   # ##### #   # #####
//    #   #   # #     ## ## #
//    #   ##### ####  # # # ####
//    #   #   # #     #   # #
//    #   #   # ##### #   # #####
//
//  PocketOS - theme
//

// Includes
#include "apps/app_state.h"
#include "apps/theme/runtime.h"

// ----------------------------------------------------------------------------
// THEME
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_THEME
namespace {
using namespace pocketos_app;

constexpr uint16_t THEME_ACCENT = 0x55BF;

struct ThemeState {
    int edit = -1;
    uint16_t color = 0;
};

static void theme_update( PocketOSAppContext& c ) {
    ScopedAppState<ThemeState> state( c );

    if ( state.value.edit >= 0 ) {
        c.clear( c.theme_color( BG0 ) );
        c.center_text( "COLOR PICKER", 18, PocketOSTextSize::Normal, c.theme_color( STD1 ) );
        c.fill_rect( 24, 68, c.width() - 48, 70, 18, state.value.color );

        const int red = ( ( state.value.color >> 11 ) & 31 ) * 255 / 31;
        const int green = ( ( state.value.color >> 5 ) & 63 ) * 255 / 63;
        const int blue = ( state.value.color & 31 ) * 255 / 31;
        const int values[] = { red, green, blue };
        const uint16_t colors[] = {
            c.rgb565( 255, 45, 45 ), c.rgb565( 45, 220, 80 ), c.rgb565( 55, 120, 255 ) };
        const char* labels[] = { "R", "G", "B" };

        for ( int i = 0; i < 3; ++i ) {
            const int y = 176 + i * 66;
            c.text( 22, y, PocketOSTextSize::Small, colors[i], labels[i] );
            c.gui_progress( 52, y + 4, c.width() - 78, values[i] / 255.0f, colors[i], true );
        }

        c.gui_button( 54, c.height() - 70, c.width() - 108, 54, "DONE", false, true );
        return;
    }

    c.gui_page( "THEME", "GUI" );

    const bool dark = c.service_bool( "THEME", "dark" );
    c.gui_button( 18, 90, 156, 62, "LIGHT", false, !dark );
    c.gui_button( 194, 90, 156, 62, "DARK", false, dark );

    for ( int i = 0; i < 6; ++i ) {
        char key[8];
        snprintf( key, sizeof( key ), "c%d", i );

        const uint16_t color = static_cast<uint16_t>( c.service_int( "THEME", key ) );
        const int x = 58 + ( i % 3 ) * 124;
        const int y = 220 + ( i / 3 ) * 94;

        c.fill_circle( x, y, 26, color );
        c.circle( x, y, 26, c.theme_color( STD1 ) );
    }
}

static bool theme_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    ScopedAppState<ThemeState> state( c );
    if ( !state ) return false;

    if ( state.value.edit >= 0 ) {
        if ( event.type == PocketOSEventType::Tap && event.y >= c.height() - 78 ) {
            state.value.edit = -1;
            c.service_set_bool( "SILK", "titlebar", true );
            c.invalidate();
            return true;
        }

        if ( ( event.type == PocketOSEventType::Tap || event.type == PocketOSEventType::Drag ) &&
            event.y >= 166 && event.y < 364 ) {
            const int channel = ( event.y - 166 ) / 66;
            const int value = static_cast<int>(
                clamp_unit( ( event.x - 52 ) / static_cast<float>( c.width() - 78 ) ) * 255.0f );
            int red = ( ( state.value.color >> 11 ) & 31 ) * 255 / 31;
            int green = ( ( state.value.color >> 5 ) & 63 ) * 255 / 63;
            int blue = ( state.value.color & 31 ) * 255 / 31;

            if ( channel == 0 )
                red = value;
            else if ( channel == 1 )
                green = value;
            else
                blue = value;

            state.value.color = c.rgb565( red, green, blue );
            c.service_set_int( "THEME", "edit_color", state.value.color );
            c.service_set_int( "THEME", "edit_index", state.value.edit );
            c.invalidate();
            return true;
        }

        return false;
    }

    if ( event.type == PocketOSEventType::Tap && event.y < 180 ) {
        c.service_set_bool( "THEME", "toggle", true );
        return true;
    }

    if ( event.type == PocketOSEventType::Tap && event.y >= 190 && event.y < 340 ) {
        const int column = ( event.x - 20 ) / 124;
        const int row = ( event.y - 190 ) / 94;
        const int index = row * 3 + column;

        if ( column >= 0 && column < 3 && index >= 0 && index < 6 ) {
            char key[8];
            snprintf( key, sizeof( key ), "c%d", index );
            state.value.edit = index;
            state.value.color = static_cast<uint16_t>( c.service_int( "THEME", key ) );
            c.service_set_bool( "SILK", "titlebar", false );
            c.invalidate();
            return true;
        }
    }

    return false;
}

} // namespace


PocketOSApp pocket_os_theme_app() {
    return pocketos_app::make_descriptor( "THEME", "Theme", pocket_os_app_icon( "THEME" ), nullptr,
        theme_update, nullptr, theme_event, nullptr, 0, nullptr, 0, THEME_ACCENT, false );
}
#endif
