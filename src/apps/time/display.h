//
//  ##### ##### #   # #####
//    #     #   ## ## #
//    #     #   # # # ####
//    #     #   #   # #
//    #   ##### #   # #####
//
//  PocketOS - time - display
//

#pragma once
// Includes
#include "resources/fonts/clock_outlines.h"

// TIME's portable, bold clock face. The shared clock outline font supplies
// the digit shapes; this scanline renderer needs no framebuffer-sized glyph
// cache or desktop-only text path.
namespace pocketos_time {
inline constexpr int weight = 220; // outline units, 1/256 design unit
inline constexpr int digit_advance = 19 * 256;
inline constexpr int colon_advance = 9 * 256;

inline bool valid_time( const char* t ) {
    return t && t[0] >= '0' && t[0] <= '2' && t[1] >= '0' && t[1] <= '9' && ( t[0] != '2' || t[1] <= '3' ) &&
        t[2] == ':' && t[3] >= '0' && t[3] <= '5' && t[4] >= '0' && t[4] <= '9' && t[5] == '\0';
}

struct Bounds {
    int left, top, right, bottom;
};

inline Bounds bounds( int index ) {
    using namespace pocketos_clock_font;
    const auto g = glyphs[index];
    const auto p = points[g.first];
    Bounds b{ p.x, p.y, p.x, p.y };

    for ( unsigned j = 1; j < g.count; ++j ) {
        const auto q = points[g.first + j];
        if ( q.x < b.left ) b.left = q.x;
        if ( q.x > b.right ) b.right = q.x;
        if ( q.y < b.top ) b.top = q.y;
        if ( q.y > b.bottom ) b.bottom = q.y;
    }

    return { b.left - weight, b.top - weight, b.right + weight, b.bottom + weight };
}

struct Shape {
    int index;
    int x, y;
    Bounds box;
};

struct Layout {
    Shape shapes[5]{};
    float scale = 0, x = 0, y = 0;
};

// Use tabular digit advances and a narrower colon. Fit the actual outline
// bounds to 90% of the screen width (or height on very wide displays).
// The visible ink, not a font's em box, is centered in both dimensions.
inline Layout layout( int width, int height, const char* text ) {
    Layout l;
    if ( width <= 0 || height <= 0 ) return l;

    const char* t = valid_time( text ) ? text : "--:--";
    int cursor = 0;
    Bounds total{};

    for ( int i = 0; i < 5; ++i ) {
        const int idx = pocketos_clock_font::index( t[i] );
        Bounds b = bounds( idx );

        // Vertically align the punctuation with the digit ink.
        const int y = idx == 10 ? -750 : idx == 11 ? -436 : 0;

        b.top += y;
        b.bottom += y;

        const int advance = idx == 10 ? colon_advance : digit_advance;
        const int x = cursor + ( advance - b.left - b.right ) / 2;

        l.shapes[i] = { idx, x, y, b };

        if ( !i )
            total = { x + b.left, b.top, x + b.right, b.bottom };
        else {
            if ( x + b.left < total.left ) total.left = x + b.left;
            if ( x + b.right > total.right ) total.right = x + b.right;
            if ( b.top < total.top ) total.top = b.top;
            if ( b.bottom > total.bottom ) total.bottom = b.bottom;
        }

        cursor += advance;
    }

    const float sx = width * 0.9f / ( total.right - total.left );
    const float sy = height * 0.9f / ( total.bottom - total.top );

    l.scale = sx < sy ? sx : sy;
    l.x = width * 0.5f - ( total.left + total.right ) * 0.5f * l.scale;
    l.y = height * 0.5f - ( total.top + total.bottom ) * 0.5f * l.scale;
    return l;
}

struct Span {
    float left, right;
};

// The twelve known outlines have at most a handful of crossings per scanline.
// Keep a fixed bound (no heap), and handle sorted unions before coverage.
inline constexpr int max_spans = 32;

inline void insert_span( Span* spans, int& count, Span span ) {
    if ( span.right <= span.left ) return;

    int i = 0;

    while ( i < count && spans[i].right < span.left )
        ++i;

    int end = i;

    while ( end < count && spans[end].left <= span.right ) {
        if ( spans[end].left < span.left ) span.left = spans[end].left;
        if ( spans[end].right > span.right ) span.right = spans[end].right;
        ++end;
    }

    if ( end == i ) {
        if ( count == max_spans ) return;

        for ( int k = count; k > i; --k )
            spans[k] = spans[k - 1];

        ++count;
    } else {
        for ( int k = end; k < count; ++k )
            spans[i + 1 + k - end] = spans[k];
        count -= end - i - 1;
    }

    spans[i] = span;
}

// A scanline crosses a handful of an outline's edges ('8' has 294). The
// index lists, for each of `bands` equal slices of a glyph's height, the
// edges that reach into that slice, in outline order, so a sample tests a
// few edges instead of all of them and finds the same crossings in the
// same order. The entry count of the largest glyph is fixed at compile
// time: an index always fits and needs no heap.
inline constexpr int bands = 64;

struct EdgeBands {
    int top, bottom, shift;
}; // rows [top,bottom), 2^shift per band

constexpr EdgeBands edge_bands( int index ) {
    using namespace pocketos_clock_font;
    const auto g = glyphs[index];
    EdgeBands e{ points[g.first].y, points[g.first].y, 0 };

    for ( unsigned j = 1; j < g.count; ++j ) {
        const int y = points[g.first + j].y;
        if ( y < e.top ) e.top = y;
        if ( y > e.bottom ) e.bottom = y;
    }

    while ( ( e.bottom - e.top - 1 ) >> e.shift >= bands )
        ++e.shift;

    return e;
}

// Calls visit(j,band) for each band that edge j (point j-1 to point j) can
// be crossed in. Edge j is crossed on rows lo <= y < hi; horizontal edges
// and the jump to a new contour are never crossed.
template <class Visit> constexpr void each_edge_band( int index, EdgeBands e, Visit visit ) {
    using namespace pocketos_clock_font;
    const auto g = glyphs[index];

    for ( unsigned j = 1; j < g.count; ++j ) {
        const auto a = points[g.first + j - 1], b = points[g.first + j];
        if ( b.move || a.y == b.y ) continue;

        const int lo = a.y < b.y ? a.y : b.y, hi = a.y < b.y ? b.y : a.y;

        for ( int band = ( lo - e.top ) >> e.shift; band <= ( hi - 1 - e.top ) >> e.shift; ++band )
            visit( j, band );
    }
}

constexpr unsigned edge_index_entries( int index ) {
    unsigned n = 0;
    each_edge_band( index, edge_bands( index ), [&]( unsigned, int ) { ++n; } );
    return n;
}

inline constexpr unsigned max_edge_index_entries = [] {
    unsigned most = 0;

    for ( int i = 0; i < 12; ++i )
        if ( edge_index_entries( i ) > most ) most = edge_index_entries( i );

    return most;
}();

struct EdgeIndex {
    EdgeBands rows;
    const pocketos_clock_font::Point* point;
    uint16_t first[bands + 1] = {}; // band b: edges[first[b]] up to edges[first[b+1]]
    uint16_t edges[max_edge_index_entries]; // each edge by its second point

    explicit EdgeIndex( int index )
        : rows( edge_bands( index ) ),
          point( pocketos_clock_font::points + pocketos_clock_font::glyphs[index].first ) {
        // Counting sort by band: count, turn the counts into where each
        // band starts, then file every edge under its bands.
        each_edge_band( index, rows, [&]( unsigned, int band ) { ++first[band + 1]; } );

        for ( int b = 0; b < bands; ++b )
            first[b + 1] = uint16_t( first[b + 1] + first[b] );

        uint16_t next[bands];

        for ( int b = 0; b < bands; ++b )
            next[b] = first[b];

        each_edge_band( index, rows, [&]( unsigned j, int band ) { edges[next[band]++] = uint16_t( j ); } );
    }
};

inline void outline_sample(
    const EdgeIndex& outline, float yy, float scale, float origin, Span* spans, int& count ) {
    if ( !( yy >= outline.rows.top && yy < outline.rows.bottom ) ) return; // clear of every edge

    int row = int( yy );
    if ( row > yy ) --row; // round down: the outlines rise above y=0

    const int band = ( row - outline.rows.top ) >> outline.rows.shift;
    const uint16_t* edge = outline.edges + outline.first[band];
    const uint16_t* const end = outline.edges + outline.first[band + 1];
    float hits[2 * max_spans];
    int signs[2 * max_spans];
    int n = 0;

    for ( ; edge != end; ++edge ) {
        const auto a = outline.point[*edge - 1], b = outline.point[*edge];

        // Whole outline rows: a.y<=yy is a.y<=row, and b.y>yy is b.y>row.
        if ( !( ( a.y <= row && b.y > row ) || ( b.y <= row && a.y > row ) ) ) continue;
        if ( n == 2 * max_spans ) return;

        const float x = a.x + ( yy - a.y ) * ( b.x - a.x ) / ( b.y - a.y );
        int k = n++;

        while ( k > 0 && hits[k - 1] > x ) {
            hits[k] = hits[k - 1];
            signs[k] = signs[k - 1];
            --k;
        }

        hits[k] = x;
        signs[k] = b.y > a.y ? 1 : -1;
    }

    int winding = 0;

    for ( int k = 0; k + 1 < n; ++k ) {
        winding += signs[k];
        if ( winding )
            insert_span( spans, count,
                { origin + ( hits[k] - weight ) * scale, origin + ( hits[k + 1] + weight ) * scale } );
    }
}

// Emit horizontal runs of alpha coverage in screen coordinates. Four
// vertical samples per pixel and fractional horizontal coverage preserve
// smooth curves at both watch and large desktop resolutions.
template <class Run> void render( int width, int height, const char* text, Run run ) {
    const Layout l = layout( width, height, text );
    if ( l.scale <= 0 ) return;

    constexpr int samples = 4, chunk = 128;

    for ( const auto& shape : l.shapes ) {
        const float origin = l.x + shape.x * l.scale;
        int left = int( origin + shape.box.left * l.scale );
        int right = int( origin + shape.box.right * l.scale + 1 );
        int top = int( l.y + shape.box.top * l.scale );
        int bottom = int( l.y + shape.box.bottom * l.scale + 1 );

        if ( left < 0 ) left = 0;
        if ( top < 0 ) top = 0;
        if ( right > width ) right = width;
        if ( bottom > height ) bottom = height;

        const EdgeIndex outline( shape.index );

        for ( int y = top; y < bottom; ++y ) {
            Span spans[samples][max_spans];
            int counts[samples] = {};

            for ( int sy = 0; sy < samples; ++sy ) {
                const float yy = ( y + ( sy + 0.5f ) / samples - l.y ) / l.scale;
                // Embolden in both axes while leaving the interior counters open.
                for ( int offset = -weight; offset <= weight; offset += weight )
                    outline_sample( outline, yy + offset - shape.y, l.scale, origin, spans[sy], counts[sy] );
            }

            for ( int x0 = left; x0 < right; x0 += chunk ) {
                const int n = right - x0 < chunk ? right - x0 : chunk;

                // step[i] is how much pixel i's coverage differs from pixel
                // i-1's, so a span costs its two ends, not its whole length.
                unsigned step[chunk + 1] = {};

                for ( int sy = 0; sy < samples; ++sy )
                    for ( int j = 0; j < counts[sy]; ++j ) {
                        const Span s = spans[sy][j];
                        const float lo = s.left > x0 ? s.left : float( x0 );
                        const float hi = s.right < x0 + n ? s.right : float( x0 + n );

                        if ( hi <= lo ) continue;

                        // Only the two end pixels of a span are partly covered.
                        const int first = int( lo ), last = int( hi );
                        const auto end_pixel = [&]( int x ) {
                            const float a = lo > x ? lo : float( x );
                            const float b = hi < x + 1 ? hi : float( x + 1 );

                            if ( b > a ) {
                                const unsigned part = unsigned( ( b - a ) * 255 + 0.5f );
                                step[x - x0] += part;
                                step[x - x0 + 1] -= part;
                            }
                        };

                        end_pixel( first );
                        if ( last == first ) continue;
                        step[first + 1 - x0] += 255;
                        step[last - x0] -= 255;
                        if ( last < x0 + n ) end_pixel( last );
                    }

                unsigned alpha = step[0];

                for ( int i = 0; i < n; ) {
                    const unsigned a = ( alpha + samples / 2 ) / samples;
                    int end = i + 1;

                    for ( ; end < n; ++end ) {
                        if ( !step[end] ) continue;
                        alpha += step[end];
                        if ( ( alpha + samples / 2 ) / samples != a ) break;
                    }

                    if ( a ) run( x0 + i, y, end - i, a > 255 ? 255 : a );
                    i = end;
                }
            }
        }
    }
}

// Both theme endpoints are exact RGB565 black/white; only outline edges have
// intermediate grayscale coverage.
inline uint16_t color( bool dark, unsigned alpha ) {
    const unsigned gray = dark ? alpha : 255 - alpha;
    return uint16_t( ( ( gray >> 3 ) << 11 ) | ( ( gray >> 2 ) << 5 ) | ( gray >> 3 ) );
}
}
