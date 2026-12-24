//
//   #### #####  ###  ####  #####
//  #       #   #   # #   # #
//   ###    #   #   # ####  ####
//      #   #   #   # #  #  #
//  ####    #    ###  #   # #####
//
//  PocketOS - app store - layout
//

#pragma once
// Includes
#include "pocketos/gui.h"
#include "pocketos/display_profile.h"

namespace pocketos_store {
using Rect = pocketos::PocketGUIRect;

constexpr int max_int( int a, int b ) {
    return a > b ? a : b;
}

constexpr int min_int( int a, int b ) {
    return a < b ? a : b;
}

// All view coordinates are generated from the same layout for drawing/hit tests.
// Wide layout matches approved 800x480 body; compact displays stack action buttons.
struct Layout {
    int w, h, top;
    bool compact;

    Layout( int width, int height, bool titlebar = true )
        : w( max_int( 1, width ) ), h( max_int( 1, height ) ),
          top( titlebar ? min_int( height - 1, pocketos::display_tokens( width, height ).titlebar ) : 0 ),
          compact( width < 480 || height > width ) {}

    int x( int design ) const { return design * w / 800; }

    int y( int design ) const { return top + ( design - 52 ) * ( h - top ) / 428; }

    int scale( int design ) const {
        return max_int( 1, min_int( design * w / 800, design * ( h - top ) / 428 ) );
    }

    Rect box( int a, int b, int right, int bottom ) const {
        return { x( a ), y( b ), max_int( 0, x( right ) - x( a ) ), max_int( 0, y( bottom ) - y( b ) ) };
    }

    Rect hero() const { return compact ? box( 24, 60, 776, 145 ) : box( 24, 60, 776, 150 ); }

    Rect section() const { return compact ? box( 24, 145, 776, 180 ) : box( 24, 154, 776, 188 ); }

    Rect card() const { return compact ? box( 24, 182, 776, 290 ) : box( 24, 193, 776, 298 ); }

    Rect open() const { return compact ? box( 579, 209, 754, 268 ) : box( 648, 221, 759, 271 ); }

    Rect create() const { return compact ? box( 24, 308, 776, 356 ) : box( 24, 321, 393, 378 ); }

    Rect chronicles() const { return compact ? box( 24, 365, 776, 414 ) : box( 407, 321, 776, 378 ); }

    Rect footer() const { return box( 24, 431, 776, 475 ); }

    Rect back() const { return box( 24, 60, 150, 106 ); }

    Rect screen_title() const { return box( 162, 60, 776, 106 ); }

    Rect chapter_title() const { return box( 24, 110, 776, 147 ); }

    Rect chapter_meta() const { return box( 24, 147, 776, 176 ); }

    Rect text() const { return box( 24, 179, 776, 397 ); }

    Rect prev() const { return box( 24, 410, 234, 463 ); }

    Rect next() const { return box( 566, 410, 776, 463 ); }

    Rect position() const { return box( 241, 410, 559, 463 ); }

    Rect details_text() const { return box( 24, 110, 776, 306 ); }

    Rect diagnostics() const { return box( 136, 328, 664, 385 ); }

    Rect diagnostics_status() const { return box( 38, 120, 762, 195 ); }

    Rect fetch() const { return box( 34, 222, 766, 280 ); }

    Rect run() const { return box( 34, 302, 766, 360 ); }
};
}
