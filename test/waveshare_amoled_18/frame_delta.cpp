//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - waveshare amoled 18 - frame delta
//

// Includes
#include "scanout_delta.h"
#include "pocket_os_settings.h"
#include "apps/launcher/layout.h"
#include "apps/launcher/vector_icons.h"
#include <cassert>
#include <initializer_list>

using namespace waveshare18;

static void check( Rect r, unsigned x, unsigned y, unsigned w, unsigned h ) {
    assert( r.x == x && r.y == y && r.w == w && r.h == h );
}

int main() {
    for ( const int r : { 0, 90, 180, 270 } ) {
        const unsigned w = width( r ), h = height( r );
        Rect dirty{};
        RaithPixels::WireDelta d{ w, h, 1, 0, 0, w, h };

        assert( scanout_rect( d, r, true, dirty ) );
        check( dirty, 0, 0, w, h );
        assert( !scanout_rect( d, r, false, dirty ) );
        d = { w, h, 0, 0, 0, 0, 0 };
        assert( scanout_rect( d, r, false, dirty ) );
        check( dirty, 0, 0, 0, 0 );
        d = { w, h, 0, 6, 3, 14, 6 };
        assert( scanout_rect( d, r, false, dirty ) );
        check( dirty, 6, 3, 8, 3 );
        assert( valid_rect( physical( dirty, r ), W, H ) );
        d = { w, h, 0, w - 2, h - 1, w, h };
        assert( scanout_rect( d, r, false, dirty ) );
        check( dirty, w - 2, h - 1, 2, 1 );
        d.x1 = w + 1;
        assert( !scanout_rect( d, r, false, dirty ) );
        d = { w, h, 1, 0, 0, w - 2, h };
        assert( !scanout_rect( d, r, true, dirty ) );
        d = { h, w, 0, 0, 0, 0, 0 };
        assert( !scanout_rect( d, r, false, dirty ) );
        d = { w, h, 0, 3, 0, 0, 0 };
        assert( !scanout_rect( d, r, false, dirty ) );

        pocketos_launcher::Layout layout( int( w ), int( h ), 15 );
        assert( layout.valid() && layout.page_size <= POCKETOS_LAUNCHER_ICON_CACHE_SLOTS );

        const char* names[] = {
            "CORE", "VIDEO", "INPUT", "STORAGE", "LOG", "APPMGR", "THEME", "ANIMATION", "FOUNTAIN" };
        static pocketos_launcher_icons::Raster cache[POCKETOS_LAUNCHER_ICON_CACHE_SLOTS];

        for ( int repeat = 0; repeat < 2; ++repeat )
            for ( int i = 0; i < layout.page_size; ++i ) {
                bool reused = false;
                assert( cache[i].render( names[i], layout.icon, &reused ) );
                if ( repeat == 1 ) assert( reused );
            }
    }
}
