//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - display profile
//

#pragma once

namespace pocketos {
enum class DisplayProfile { XXS, XS, S, M, L, XL };

struct DisplayTokens {
    int titlebar, small_font, normal_font, large_font;
    int tile, icon, gap, radius;
};

constexpr DisplayProfile display_profile( int w, int h ) {
    const int s = w < h ? w : h;
    return s <= 64 ? DisplayProfile::XXS
        : s < 160  ? DisplayProfile::XS
        : s < 320  ? DisplayProfile::S
        : s < 600  ? DisplayProfile::M
        : s < 900  ? DisplayProfile::L
                   : DisplayProfile::XL;
}

constexpr DisplayTokens display_tokens( DisplayProfile p ) {
    switch ( p ) {
    case DisplayProfile::XXS:
        return { 10, 6, 8, 10, 16, 10, 4, 0 };
    case DisplayProfile::XS:
        return { 18, 8, 10, 14, 40, 26, 6, 6 };
    case DisplayProfile::S:
        return { 24, 10, 12, 18, 56, 36, 8, 8 };
    case DisplayProfile::M:
        return { 32, 12, 16, 24, 96, 62, 12, 16 };
    case DisplayProfile::L:
        return { 60, 24, 30, 48, 168, 108, 24, 27 };
    default:
        return { 48, 20, 24, 40, 144, 92, 20, 24 };
    }
}

constexpr DisplayTokens display_tokens( int w, int h ) {
    return display_tokens( display_profile( w, h ) );
}

// Touch-first Android launcher chrome scales from the Tab5 height, not
// desktop XL pixel sizes. Keep app-specific layouts and other targets intact.
constexpr DisplayTokens launcher_display_tokens( int w, int h ) {
#if defined( POCKETOS_NATIVE_TOUCH_UI )
    const int short_edge = w < h ? w : h;
    if ( short_edge >= 600 ) {
        const int base = short_edge > 1800 ? 1800 : short_edge;
        // A slightly larger tile than the Tab5 baseline, six across on phones.
        return { ( 60 * base + 360 ) / 720, ( 24 * base + 360 ) / 720, ( 30 * base + 360 ) / 720,
            ( 48 * base + 360 ) / 720, ( 192 * base + 360 ) / 720, ( 124 * base + 360 ) / 720,
            ( 24 * base + 360 ) / 720, ( 30 * base + 360 ) / 720 };
    }
#endif
    return display_tokens( w, h );
}

static_assert( display_profile( 240, 135 ) == display_profile( 135, 240 ), "rotation invariant" );
static_assert( display_tokens( 240, 135 ).small_font == 8, "Cardputer typography" );
static_assert( display_tokens( 1280, 720 ).tile == 168, "Tab5 tile" );
}
