//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - render quality
//

#pragma once
// Includes
#include "graphics/rasta/include/raster_kernel.h"
#include "graphics/kehmra/include/curve_kernel.h"

// PocketGUI policy only: engine math lives in the vendored graphics sources.
// Compact UI retains exact integer primitives; UI vector masks have a smaller
// explicit depth bound than the standalone KEHMRA path renderer.
namespace pocketos {
namespace render_quality {
namespace raster = pocketos_graphics::native::raster;
namespace curves = pocketos_graphics::native::curves;
using raster::maximum_radius;
using raster::maximum_line_length;
using raster::line_samples;
using curves::Point;
using curves::middle;
using curves::flat;

inline bool ui_enabled( int width, int height ) {
    return width >= 320 && height >= 320;
}

inline uint16_t blend64( uint16_t dst, uint16_t src, unsigned coverage ) {
    return raster::blend565( dst, src, coverage );
}

constexpr unsigned max_curve_depth = 10;

template <class Emit> void quadratic( Point a, Point c, Point b, const Emit& emit, unsigned depth = 0 ) {
    curves::quadratic(
        a, c, b, .125f, max_curve_depth, true,
        [&]( Point from, Point to ) {
            emit( from, to );
            return true;
        },
        depth );
}

template <class Emit>
void cubic( Point a, Point c1, Point c2, Point b, const Emit& emit, unsigned depth = 0 ) {
    curves::cubic(
        a, c1, c2, b, .125f, max_curve_depth, true,
        [&]( Point from, Point to ) {
            emit( from, to );
            return true;
        },
        depth );
}
}
}
