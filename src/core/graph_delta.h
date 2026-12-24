//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - graph delta
//

#pragma once
// Includes
#include <stdint.h>

// Pixel-exact helpers for the existing striped RGB565 graph. No surface,
// allocation, OS state, or hardware dependency; only a small tile of columns.
namespace pocketos {
namespace graph_delta {

struct Span {
    int lo = 0, hi = -1;

    void include( int y ) {
        if ( hi < lo ) {
            lo = hi = y;
            return;
        }

        if ( y < lo ) lo = y;
        if ( y > hi ) hi = y;
    }

    bool contains( int y ) const { return y >= lo && y <= hi; }

    bool equals( const Span& b ) const { return lo == b.lo && hi == b.hi; }
};

struct Column {
    int curve = 0;
    Span earlier{}, line{};
    bool assigned = false;

    bool equals( const Column& b ) const {
        return curve == b.curve && earlier.equals( b.earlier ) && line.equals( b.line );
    }
};

// The numerator decreases monotonically. Divide once on first use, then
// walk the exact quotient boundaries, at most 70 decrements per column.
struct GradientIndex {
    int denominator = 1, index = -1, threshold = 0;

    explicit GradientIndex( int d = 1 ) : denominator( d ) {}

    unsigned at( int numerator ) {
        if ( index < 0 ) {
            index = numerator / denominator;
            threshold = index * denominator;
        } else
            while ( numerator < threshold ) {
                --index;
                threshold -= denominator;
            }
        return unsigned( index );
    }
};

// The original graph draws inclusive segments in order: gradient then
// Bresenham line. At a shared endpoint, the later gradient may cover part
// of the earlier line. Keep BOTH spans to reproduce that exact ordering.
inline void build_columns( Column* out, int first, int length, int left, int right, int bottom,
    const uint16_t* heights, int count ) {
    for ( int i = 0; i < length; ++i )
        out[i] = {};

    const int last = first + length - 1;

    for ( int i = 1; i < count; ++i ) {
        const int x0 = left + ( i - 1 ) * ( right - left ) / ( count - 1 );
        const int x1 = left + i * ( right - left ) / ( count - 1 );

        if ( x1 < first || x0 > last ) continue;

        const int y0 = bottom - heights[i - 1], y1 = bottom - heights[i];
        const int from = x0 > first ? x0 : first, to = x1 < last ? x1 : last;

        for ( int x = from; x <= to; ++x ) {
            auto& col = out[x - first];

            if ( col.assigned ) {
                col.earlier = col.line;
                col.line = {};
            }

            col.assigned = true;

            const float t = ( x - x0 ) / float( x1 - x0 );
            col.curve = static_cast<int>( y0 + ( y1 - y0 ) * t );
        }

        // Unclipped Bresenham phase, only record pixels in this tile.
        int x = x0, y = y0;
        const int dx = x1 - x0, dy = -( y1 > y0 ? y1 - y0 : y0 - y1 ), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;

        for ( ;; ) {
            if ( x >= first && x <= last ) out[x - first].line.include( y );
            if ( x == x1 && y == y1 ) break;

            const int e2 = err * 2;

            if ( e2 >= dy ) {
                err += dy;
                ++x;
            }

            if ( e2 <= dx ) {
                err += dx;
                y += sy;
            }
        }
    }
}

inline int min_line( const Column& c ) {
    int lo = c.line.lo;
    if ( c.earlier.hi >= c.earlier.lo && c.earlier.lo < lo ) lo = c.earlier.lo;
    return lo;
}

inline int max_line( const Column& c ) {
    return c.earlier.hi > c.line.hi ? c.earlier.hi : c.line.hi;
}

inline int min_y( const Column& a, const Column& b ) {
    int y = min_line( a );
    if ( min_line( b ) < y ) y = min_line( b );
    if ( a.curve < y ) y = a.curve;
    if ( b.curve < y ) y = b.curve;
    return y;
}

inline int max_y( const Column& a, const Column& b, int bottom ) {
    if ( a.curve != b.curve ) return bottom;
    return max_line( a ) > max_line( b ) ? max_line( a ) : max_line( b );
}

// A color is constant until the next boundary on the same row parity.
// This avoids comparing or dividing on every pixel in a tall stripe.
struct ColorRun {
    uint16_t color;
    int until;
};

inline ColorRun color_run(
    const Column& c, int y, int floor, uint16_t panel, uint16_t accent, const uint16_t ( &palette )[71] ) {
    if ( c.line.contains( y ) ) return { accent, c.line.hi + 1 };

    int until = floor;
    if ( y < c.line.lo && c.line.lo < until ) until = c.line.lo;

    const bool stripe = ( ( y - c.curve ) & 1 ) != 0;

    if ( stripe && y > c.curve && y < floor ) {
        const int denominator = floor - c.curve + 1;
        const int index = 70 * ( floor - y ) / denominator;

        if ( index > 0 ) {
            // Last row whose numerator is still >= index*denominator.
            const int next = floor - ( index * denominator + 69 ) / 70 + 1;
            if ( next < until ) until = next;
        }

        return { palette[index], until };
    }

    if ( stripe && y <= c.curve && c.curve + 1 < until ) until = c.curve + 1;

    if ( c.earlier.contains( y ) ) {
        if ( c.earlier.hi + 1 < until ) until = c.earlier.hi + 1;
        return { accent, until };
    }

    if ( c.earlier.hi >= c.earlier.lo && y < c.earlier.lo && c.earlier.lo < until ) until = c.earlier.lo;
    return { panel, until };
}

inline bool tile_changes(
    int first, int last, int left, int right, const uint16_t* a, const uint16_t* b, int count ) {
    for ( int i = 1; i < count; ++i ) {
        if ( a[i - 1] == b[i - 1] && a[i] == b[i] ) continue;

        const int x0 = left + ( i - 1 ) * ( right - left ) / ( count - 1 );
        const int x1 = left + i * ( right - left ) / ( count - 1 );

        if ( first <= x1 && x0 <= last ) return true;
    }
    return false;
}
}
} // namespace pocketos::graph_delta
