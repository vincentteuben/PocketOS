//
//   ###  #   # ####  ####   ###  ##### ####
//  #   # ##  # #   # #   # #   #   #   #   #
//  ##### # # # #   # ####  #   #   #   #   #
//  #   # #  ## #   # #  #  #   #   #   #   #
//  #   # #   # ####  #   #  ###  ##### ####
//
//  PocketOS - android - launcher ui test
//

// Includes
#include "apps/launcher/layout.h"
#include "ui_size.h"
#include "touch.h"
#include "apps/launcher/vector_icons.h"
#include <cassert>
#include <cstddef>

int main() {
    using pocketos_launcher::Layout;
    auto check = []( int w, int h, int tile, int font, int icon ) {
        Layout l( w, h, 13 ); // Launcher + twelve Android apps.
        assert( l.valid() );
        assert( l.columns == 6 && l.rows == 2 && l.page_count == 1 );
        assert( l.tile_width == tile && l.tile_height == tile );
        assert( l.label_height == font && l.icon == icon );
        assert( l.grid_left > 0 && l.grid_top == pocketos::launcher_display_tokens( w, h ).titlebar + l.gap );

        for ( int i = 0; i < 12; ++i ) {
            const int x = l.x( i % l.columns ), y = l.y( i / l.columns );
            assert( l.slot_at( x + tile / 2, y + tile / 2 ) == i );
            assert( l.slot_at( x + tile / 2, y + tile + l.label_gap ) == i );
            assert( l.slot_at( x + tile, y + tile / 2 ) == -1 );
        }

        assert( l.slot_at( w / 2, l.top - 1 ) == -1 );

        pocketos_launcher_icons::Raster raster;
        bool reused = false;

        assert( raster.render( "TODO", l.icon, &reused ) && !reused );

        size_t nonzero = 0;

        for ( int i = 0; i < ( l.icon * l.icon + 1 ) / 2; ++i )
            if ( raster.pixels[i] ) ++nonzero;

        assert( nonzero > 0 );
        assert( raster.render( "TODO", l.icon, &reused ) && reused );
    };

    check( 2400, 1080, 288, 45, 186 );
    check( 3200, 1440, 384, 60, 248 );

    Layout portrait( 1080, 2400, 13 );
    assert( portrait.valid() && portrait.tile_width == 288 && portrait.page_size >= 12 );

    Layout many( 2400, 1080, 25 );
    assert( many.valid() && many.page_count == 2 && many.dots > 0 );
    assert( many.footer_page( many.dot_x( 1 ), many.bottom, 0 ) == 1 );

    constexpr auto a = pocketos_android::ui_size( 2400, 1080 );
    constexpr auto b = pocketos_android::ui_size( 3200, 1440 );

    static_assert( a.width == 1600 && a.height == 720 && b.width == 1600 && b.height == 720 );
    static_assert( pocketos_android::ui_size( 1280, 720 ).width == 1280 );
    static_assert( pocketos_android::ui_size( 1080, 2400 ).height == 1600 );
    static_assert( pocketos_android::ui_size( 0, 720 ).width == 0 );

    Layout phone( a.width, a.height, 16 ); // fifteen apps including Time, Alarm and RIDDIM
    assert( phone.valid() && phone.columns == 6 && phone.rows == 2 && phone.page_count == 2 );
    assert( phone.tile_width == 192 && phone.label_height == 30 );

    pocketos_android::TouchPoint contact;
    assert( pocketos_android::map_touch( 1600, 720, 3200, 1440, b.width, b.height, contact ) );
    assert( contact.x == 800 && contact.y == 360 );

    // Other target profile tokens remain unchanged.
    static_assert( pocketos::display_tokens( 2400, 1080 ).tile == 144 );
    static_assert( pocketos::display_tokens( 1280, 720 ).tile == 168 );
}
