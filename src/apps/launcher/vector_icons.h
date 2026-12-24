//
//  #      ###  #   # #   #  #### #   # ##### ####
//  #     #   # #   # ##  # #     #   # #     #   #
//  #     ##### #   # # # # #     ##### ####  ####
//  #     #   # #   # #  ## #     #   # #     #  #
//  ##### #   #  ###  #   #  #### #   # ##### #   #
//
//  PocketOS - launcher - vector icons
//

#pragma once
// Includes
#include "pocketos/resource.h"
#include "pocketos/render_quality.h"

// PocketOS Design Language: a 24-unit vector grid, consistent 1.7-unit
// round strokes. M/L/Q/C/Z are absolute SVG-style path commands.
// Native/freestanding mask raster with bounded KEHMRA-adapted curve flattening.
namespace pocketos_launcher_icons {
struct IconPath {
    const char* id;
    const char* path;
};

inline constexpr IconPath paths[] = {
#include "vector_icon_paths.inc"
};

inline const char* find( const char* id ) {
    if ( !id ) return nullptr;

    for ( const auto& entry : paths ) {
        const char* a = id;
        const char* b = entry.id;

        while ( *a && *a == *b ) {
            ++a;
            ++b;
        }

        if ( !*a && !*b ) return entry.path;
    }

    return nullptr;
}

inline constexpr int min_size = 24;
#if defined( POCKETOS_NATIVE_TOUCH_UI )
// Android has room for native-density vector masks; embedded RAM is unchanged.
inline constexpr int max_size = 320;
#else
inline constexpr int max_size = 120;
#endif
inline constexpr int capacity = ( max_size * max_size + 1 ) / 2;

using Point = pocketos::render_quality::Point;

inline Point lerp( Point a, Point b, float t ) {
    return { a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t };
}

inline float distance2( Point p, Point a, Point b ) {
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float len = dx * dx + dy * dy;
    float t = len > 0 ? ( ( p.x - a.x ) * dx + ( p.y - a.y ) * dy ) / len : 0;

    if ( t < 0 ) t = 0;
    if ( t > 1 ) t = 1;

    const float x = p.x - a.x - t * dx, y = p.y - a.y - t * dy;
    return x * x + y * y;
}

inline int number( const char*& p ) {
    while ( *p == ' ' )
        ++p;

    int n = 0;

    while ( *p >= '0' && *p <= '9' ) {
        n = n * 10 + ( *p - '0' );
        ++p;
    }

    return n;
}

inline Point point( const char*& p, float scale ) {
    const int x = number( p ), y = number( p );
    return { x * scale, y * scale };
}

// Each nibble first stores a 2x2 subpixel bitmask. Segment coverage is
// unioned, then converted to ordinary 4bpp alpha. No heap or libm.
class Raster {
public:
    uint8_t pixels[capacity] = {};

    bool render( const char* id, int size, bool* reused = nullptr ) {
        if ( reused ) *reused = false;

        const char* p = find( id );
        if ( !p || size < min_size || size > max_size ) return false;

        // The source is an immutable catalogue entry; pointer and physical
        // size are a complete key. Color is applied when drawing the mask.
        if ( p == cached_path_ && size == size_ ) {
            if ( reused ) *reused = true;
            return true;
        }

        cached_path_ = nullptr;
        size_ = size;

        const int bytes = ( size * size + 1 ) / 2;

        for ( int i = 0; i < bytes; ++i )
            pixels[i] = 0;

        const float scale = size / 24.0f;
        radius_ = 0.85f * scale;

        Point current{}, start{};

        while ( *p ) {
            if ( *p == ' ' ) {
                ++p;
                continue;
            }

            const char command = *p++;

            if ( command == 'M' ) {
                current = point( p, scale );
                start = current;
            } else if ( command == 'L' ) {
                const Point end = point( p, scale );
                stroke( current, end );
                current = end;
            } else if ( command == 'Z' ) {
                stroke( current, start );
                current = start;
            } else if ( command == 'Q' || command == 'C' ) {
                const Point a = point( p, scale );
                const Point b = point( p, scale );
                const Point end = command == 'C' ? point( p, scale ) : b;

                if ( size >= 48 ) {
                    // The pinned KEHMRA flatness rule requests only as many
                    // segments as physical curvature needs (subpixel error).
                    const auto emit = [this]( Point p0, Point p1 ) { stroke( p0, p1 ); };
                    if ( command == 'C' )
                        pocketos::render_quality::cubic( current, a, b, end, emit );
                    else
                        pocketos::render_quality::quadratic( current, a, end, emit );
                } else {
                    // Keep the accepted compact-display raster byte-for-byte.
                    Point previous = current;
                    for ( int i = 1; i <= 16; ++i ) {
                        const float t = i / 16.0f;
                        const Point ab = lerp( current, a, t ), bc = lerp( a, b, t );
                        Point q = lerp( ab, bc, t );

                        if ( command == 'C' ) q = lerp( q, lerp( bc, lerp( b, end, t ), t ), t );
                        stroke( previous, q );
                        previous = q;
                    }
                }

                current = end;
            } else
                return false;
        }

        constexpr uint8_t coverage[16] = { 0, 4, 4, 8, 4, 8, 8, 11, 4, 8, 8, 11, 8, 11, 11, 15 };

        for ( int i = 0; i < bytes; ++i )
            pixels[i] = static_cast<uint8_t>( ( coverage[pixels[i] >> 4] << 4 ) | coverage[pixels[i] & 15] );

        cached_path_ = pocketos_launcher_icons::find( id );
        return true;
    }

private:
    const char* cached_path_ = nullptr;
    int size_ = 0;
    float radius_ = 0;

    void stroke( Point a, Point b ) {
        int x0 = static_cast<int>( ( a.x < b.x ? a.x : b.x ) - radius_ - 1 );
        int y0 = static_cast<int>( ( a.y < b.y ? a.y : b.y ) - radius_ - 1 );
        int x1 = static_cast<int>( ( a.x > b.x ? a.x : b.x ) + radius_ + 1 );
        int y1 = static_cast<int>( ( a.y > b.y ? a.y : b.y ) + radius_ + 1 );

        if ( x0 < 0 ) x0 = 0;
        if ( y0 < 0 ) y0 = 0;
        if ( x1 >= size_ ) x1 = size_ - 1;
        if ( y1 >= size_ ) y1 = size_ - 1;

        const float rr = radius_ * radius_;
        const float inner = radius_ > 0.36f ? radius_ - 0.36f : 0;
        const float outer = radius_ + 0.36f;

        for ( int y = y0; y <= y1; ++y )
            for ( int x = x0; x <= x1; ++x ) {
                const int index = y * size_ + x;
                const int shift = ( index & 1 ) ? 0 : 4;
                uint8_t& packed = pixels[index / 2];

                if ( ( ( packed >> shift ) & 15 ) == 15 ) continue;

                const float d = distance2( { x + 0.5f, y + 0.5f }, a, b );
                if ( d >= outer * outer ) continue;

                unsigned bits = 0;

                if ( d <= inner * inner )
                    bits = 15;
                else
                    for ( int sy = 0; sy < 2; ++sy )
                        for ( int sx = 0; sx < 2; ++sx )
                            if ( distance2( { x + 0.25f + 0.5f * sx, y + 0.25f + 0.5f * sy }, a, b ) <= rr )
                                bits |= 1u << ( sy * 2 + sx );

                packed = static_cast<uint8_t>( packed | ( bits << shift ) );
            }
    }
};
} // namespace pocketos_launcher_icons
