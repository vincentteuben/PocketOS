//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - graphics
//

// Includes
#include "pocketos/internal.h"
#if defined( POCKETOS_RAITH_LINUX )
#include "resources/fonts/clock_outlines.h"
#endif
#include "pocketos/display_profile.h"
#include "pocketos/render_quality.h"
#include "core/graph_delta.h"

namespace {

// Two pixels in one store. The word is copied in, not written through a
// uint32_t pointer, so this holds with strict aliasing as well; `aligned`
// is on a four-byte boundary.
inline void store_pair( uint16_t* aligned, uint32_t pair ) {
#if defined( __GNUC__ )
    aligned = static_cast<uint16_t*>( __builtin_assume_aligned( aligned, 4 ) );
#endif
    memcpy( aligned, &pair, sizeof pair );
}

inline void span_fill( uint16_t* dst, int count, uint16_t color ) {
    if ( !dst || count <= 0 ) return;

    if ( count >= 32 && uint8_t( color ) == uint8_t( color >> 8 ) ) {
        memset( dst, uint8_t( color ), size_t( count ) * 2 );
        return;
    }

    // Align once, then write two RGB565 pixels per store. This matters on
    // external RAM targets and is also cheaper for long CPU-rendered spans.
    if ( reinterpret_cast<uintptr_t>( dst ) & 3u ) {
        *dst++ = color;
        --count;
    }

    const uint32_t pair = static_cast<uint32_t>( color ) | ( static_cast<uint32_t>( color ) << 16 );

    // Four stores per step: the loop itself was half the cost of a fill.
    uint16_t* const blocks_end = dst + ( count & ~7 );

    for ( ; dst != blocks_end; dst += 8 ) {
        store_pair( dst, pair );
        store_pair( dst + 2, pair );
        store_pair( dst + 4, pair );
        store_pair( dst + 6, pair );
    }

    uint16_t* const pairs_end = dst + ( count & 6 );

    for ( ; dst != pairs_end; dst += 2 )
        store_pair( dst, pair );

    if ( count & 1 ) *dst = color;
}

// Two pixels as one word, for comparing a pair at a time. The pixels are
// copied out, not read through a uint32_t pointer, so this holds with
// strict aliasing as well; `aligned` is on a four-byte boundary.
inline uint32_t pixel_pair( const uint16_t* aligned ) {
#if defined( __GNUC__ )
    aligned = static_cast<const uint16_t*>( __builtin_assume_aligned( aligned, 4 ) );
#endif
    uint32_t pair;
    memcpy( &pair, aligned, sizeof pair );
    return pair;
}

// How many of the `count` pairs from `aligned` on are this pair, before the
// first that is not.
inline size_t pair_run( const uint16_t* aligned, size_t count, uint32_t pair ) {
    size_t n = 0;

    while ( count - n >= 4 && pixel_pair( aligned + 2 * n ) == pair &&
        pixel_pair( aligned + 2 * n + 2 ) == pair && pixel_pair( aligned + 2 * n + 4 ) == pair &&
        pixel_pair( aligned + 2 * n + 6 ) == pair )
        n += 4;

    while ( n < count && pixel_pair( aligned + 2 * n ) == pair )
        ++n;

    return n;
}

inline void hline_clipped( uint16_t* pixels, int width, int height, int x0, int x1, int y, uint16_t color ) {
    if ( !pixels || y < 0 || y >= height ) return;

    if ( x0 > x1 ) {
        const int swap = x0;
        x0 = x1;
        x1 = swap;
    }

    if ( x1 < 0 || x0 >= width ) return;
    if ( x0 < 0 ) x0 = 0;
    if ( x1 >= width ) x1 = width - 1;
    span_fill( pixels + static_cast<size_t>( y ) * width + x0, x1 - x0 + 1, color );
}

inline void vline_clipped( uint16_t* pixels, int width, int height, int x, int y0, int y1, uint16_t color ) {
    if ( !pixels || x < 0 || x >= width ) return;

    if ( y0 > y1 ) {
        const int swap = y0;
        y0 = y1;
        y1 = swap;
    }

    if ( y1 < 0 || y0 >= height ) return;
    if ( y0 < 0 ) y0 = 0;
    if ( y1 >= height ) y1 = height - 1;

    uint16_t* dst = pixels + static_cast<size_t>( y0 ) * width + x;

    for ( int y = y0; y <= y1; ++y ) {
        *dst = color;
        dst += width;
    }
}

inline void plot_clipped( uint16_t* pixels, int width, int height, int x, int y, uint16_t color ) {
    if ( !pixels || x < 0 || y < 0 || x >= width || y >= height ) return;
    pixels[static_cast<size_t>( y ) * width + x] = color;
}

inline uint8_t alpha_from_sample( unsigned sample, int bpp ) {
    switch ( bpp ) {
    case 1:
        return static_cast<uint8_t>( sample ? 255u : 0u );
    case 2:
        return static_cast<uint8_t>( sample * 85u );
    case 4:
        return static_cast<uint8_t>( sample * 17u );
    case 8:
        return static_cast<uint8_t>( sample );
    default:
        return 0;
    }
}

// Validate the full packed surface before any sampler can read it.
// Guard bit-index arithmetic too, including on 32-bit embedded targets.
inline bool valid_mask( const PocketOSSurface& surface ) {
    const int bpp = static_cast<int>( surface.format );

    if ( !surface.data || !surface.width || !surface.height ||
        ( bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8 ) )
        return false;

    const size_t count = static_cast<size_t>( surface.width ) * surface.height;
    if ( count > static_cast<size_t>( -1 ) / static_cast<size_t>( bpp ) ) return false;

    const size_t bits = count * static_cast<size_t>( bpp );
    const size_t required = bits / 8u + ( bits % 8u != 0 );

    return surface.data_size >= required;
}

inline uint8_t mask_alpha( const uint8_t* data, int surface_width, int x, int y, int bpp ) {
    const size_t bit = ( static_cast<size_t>( y ) * surface_width + x ) * static_cast<size_t>( bpp );
    const uint8_t byte = data[bit >> 3u];
    const int shift = 8 - bpp - static_cast<int>( bit & 7u );

    return alpha_from_sample( ( byte >> shift ) & ( ( 1u << bpp ) - 1u ), bpp );
}

// A glyph drawn larger than its atlas cell. Every pixel lies between four
// cell pixels and blends them by its distance to each. A row blends the cell
// rows above and below it once per cell column; a pixel then blends the two
// columns beside it. The position in the cell is counted in 1/256 of a cell
// pixel and advances by additions: no division and no atlas read per pixel.
struct EnlargedGlyph {
    const uint8_t* data; // the packed atlas
    int atlas_width, bpp;
    int sx, sy; // the glyph's cell in the atlas
    int cell_width, cell_height;
    int w, h; // the size the glyph is drawn at

    // The columns left up to right and the rows top up to bottom of the
    // glyph that can hold ink. A pixel outside them lies between empty cell
    // pixels only, so it is not worth a visit.
    struct Box {
        int left, top, right, bottom;
    };

    Box ink() const {
        // The same for the cell: its columns and rows that hold ink.
        Box cell{ cell_width, cell_height, 0, 0 };

        for ( int cy = 0; cy < cell_height; ++cy )
            for ( int cx = 0; cx < cell_width; ++cx ) {
                if ( !mask_alpha( data, atlas_width, sx + cx, sy + cy, bpp ) ) continue;
                if ( cx < cell.left ) cell.left = cx;
                if ( cx >= cell.right ) cell.right = cx + 1;
                if ( cy < cell.top ) cell.top = cy;
                cell.bottom = cy + 1;
            }

        if ( !cell.right ) return { 0, 0, 0, 0 };

        // A pixel blends the cell column it lies in with the next one, so
        // the ink starts one column early; and likewise for the rows. The
        // first pixel in cell column c is c*w/cell_width, rounded up.
        const auto first = []( int c, int size, int cell_size ) {
            return c > 0 ? ( c * size + cell_size - 1 ) / cell_size : 0;
        };
        return { first( cell.left - 1, w, cell_width ), first( cell.top - 1, h, cell_height ),
            first( cell.right, w, cell_width ), first( cell.bottom, h, cell_height ) };
    }

    // Calls out(dx, alpha) for the columns left up to right of row dy.
    template <class Out> void row( int dy, int left, int right, Out out ) const {
        const int fy = dy * cell_height * 256 / h;
        const int ay = fy >> 8, by = ay + 1 < cell_height ? ay + 1 : ay;
        const int wy = fy & 255;

        // One cell column between its rows ay and by: 0 up to 255*256.
        const auto between_rows = [&]( int column ) {
            return mask_alpha( data, atlas_width, sx + column, sy + ay, bpp ) * ( 256 - wy ) +
                mask_alpha( data, atlas_width, sx + column, sy + by, bpp ) * wy;
        };

        // fx is dx*cell_width*256/w rounded down, and rest is the remainder
        // of that division. A step to the next pixel adds cell_width*256/w
        // to fx and its remainder to rest; a whole w in rest is one in fx.
        const int step = cell_width * 256 / w, step_rest = cell_width * 256 % w;
        int fx = left * cell_width * 256 / w, rest = left * cell_width * 256 % w;

        // Cell column ax and the one after it, each between its two rows.
        int ax = -2, here = 0, next = 0;

        for ( int dx = left; dx < right; ++dx ) {
            if ( fx >> 8 != ax ) {
                here = fx >> 8 == ax + 1 ? next : between_rows( fx >> 8 );
                ax = fx >> 8;
                next = ax + 1 < cell_width ? between_rows( ax + 1 ) : here;
            }

            out( dx, static_cast<unsigned>( here * 256 + ( next - here ) * ( fx & 255 ) + 32768 ) >> 16 );
            fx += step;
            rest += step_rest;

            if ( rest >= w ) {
                rest -= w;
                ++fx;
            }
        }
    }
};

inline void blend_mask_region( uint16_t* pixels, int target_width, int target_height,
    const PocketOSSurface& surface, int src_x, int src_y, int src_w, int src_h, int dst_x, int dst_y,
    int scale, uint16_t color ) {
    const int bpp = static_cast<int>( surface.format );
    if ( !pixels || scale < 1 || !valid_mask( surface ) ) return;

    const uint8_t* data = static_cast<const uint8_t*>( surface.data );
    const bool fully_visible = dst_x >= 0 && dst_y >= 0 && dst_x + src_w * scale <= target_width &&
        dst_y + src_h * scale <= target_height;

    if ( scale == 1 ) {
        if ( fully_visible ) {
            for ( int sy = 0; sy < src_h; ++sy ) {
                size_t bit = ( static_cast<size_t>( src_y + sy ) * surface.width + src_x ) *
                    static_cast<size_t>( bpp );
                uint16_t* target = pixels + static_cast<size_t>( dst_y + sy ) * target_width + dst_x;

                if ( bpp == 1 ) {
                    for ( int sx = 0; sx < src_w; ++sx, ++bit ) {
                        if ( data[bit >> 3u] & ( 0x80u >> ( bit & 7u ) ) ) {
                            target[sx] = color;
                        }
                    }
                } else {
                    const unsigned sample_mask = ( 1u << bpp ) - 1u;
                    for ( int sx = 0; sx < src_w; ++sx, bit += static_cast<size_t>( bpp ) ) {
                        const int shift = 8 - bpp - static_cast<int>( bit & 7u );
                        const unsigned sample = ( data[bit >> 3u] >> shift ) & sample_mask;

                        if ( !sample ) continue;

                        const uint8_t alpha = alpha_from_sample( sample, bpp );
                        target[sx] = alpha == 255 ? color : pocketos::mix565( target[sx], color, alpha );
                    }
                }
            }
            return;
        }

        for ( int sy = 0; sy < src_h; ++sy ) {
            const int py = dst_y + sy;
            if ( py < 0 || py >= target_height ) continue;

            size_t bit =
                ( static_cast<size_t>( src_y + sy ) * surface.width + src_x ) * static_cast<size_t>( bpp );
            uint16_t* row = pixels + static_cast<size_t>( py ) * target_width;

            for ( int sx = 0; sx < src_w; ++sx, bit += static_cast<size_t>( bpp ) ) {
                const int px = dst_x + sx;
                if ( px < 0 || px >= target_width ) continue;

                const uint8_t byte = data[bit >> 3u];
                const int shift = 8 - bpp - static_cast<int>( bit & 7u );
                const uint8_t alpha = alpha_from_sample( ( byte >> shift ) & ( ( 1u << bpp ) - 1u ), bpp );

                if ( alpha == 0 ) continue;

                uint16_t& target = row[px];
                target = alpha == 255 ? color : pocketos::mix565( target, color, alpha );
            }
        }

        return;
    }

    if ( fully_visible ) {
        for ( int sy = 0; sy < src_h; ++sy ) {
            size_t bit =
                ( static_cast<size_t>( src_y + sy ) * surface.width + src_x ) * static_cast<size_t>( bpp );
            for ( int sx = 0; sx < src_w; ++sx, bit += static_cast<size_t>( bpp ) ) {
                const uint8_t byte = data[bit >> 3u];
                const int shift = 8 - bpp - static_cast<int>( bit & 7u );
                const uint8_t alpha = alpha_from_sample( ( byte >> shift ) & ( ( 1u << bpp ) - 1u ), bpp );

                if ( alpha == 0 ) continue;

                const int base_x = dst_x + sx * scale;
                const int base_y = dst_y + sy * scale;

                if ( scale == 2 && alpha != 255 ) {
                    uint16_t* top = pixels + static_cast<size_t>( base_y ) * target_width + base_x;
                    uint16_t* bottom = top + target_width;

                    if ( top[0] == top[1] && top[0] == bottom[0] && top[0] == bottom[1] ) {
                        const uint16_t blended = pocketos::mix565( top[0], color, alpha );
                        top[0] = blended;
                        top[1] = blended;
                        bottom[0] = blended;
                        bottom[1] = blended;
                    } else {
                        top[0] = pocketos::mix565( top[0], color, alpha );
                        top[1] = pocketos::mix565( top[1], color, alpha );
                        bottom[0] = pocketos::mix565( bottom[0], color, alpha );
                        bottom[1] = pocketos::mix565( bottom[1], color, alpha );
                    }

                    continue;
                }

                for ( int yy = 0; yy < scale; ++yy ) {
                    uint16_t* target = pixels + static_cast<size_t>( base_y + yy ) * target_width + base_x;
                    if ( alpha == 255 ) {
                        span_fill( target, scale, color );
                    } else {
                        for ( int xx = 0; xx < scale; ++xx ) {
                            target[xx] = pocketos::mix565( target[xx], color, alpha );
                        }
                    }
                }
            }
        }
        return;
    }

    for ( int sy = 0; sy < src_h; ++sy ) {
        size_t bit =
            ( static_cast<size_t>( src_y + sy ) * surface.width + src_x ) * static_cast<size_t>( bpp );
        for ( int sx = 0; sx < src_w; ++sx, bit += static_cast<size_t>( bpp ) ) {
            const uint8_t byte = data[bit >> 3u];
            const int shift = 8 - bpp - static_cast<int>( bit & 7u );
            const uint8_t alpha = alpha_from_sample( ( byte >> shift ) & ( ( 1u << bpp ) - 1u ), bpp );

            if ( alpha == 0 ) continue;

            const int base_x = dst_x + sx * scale;
            const int base_y = dst_y + sy * scale;

            for ( int yy = 0; yy < scale; ++yy ) {
                const int py = base_y + yy;
                if ( py < 0 || py >= target_height ) continue;

                uint16_t* row = pixels + static_cast<size_t>( py ) * target_width;

                for ( int xx = 0; xx < scale; ++xx ) {
                    const int px = base_x + xx;
                    if ( px < 0 || px >= target_width ) continue;

                    uint16_t& target = row[px];
                    target = alpha == 255 ? color : pocketos::mix565( target, color, alpha );
                }
            }
        }
    }
}

} // namespace


namespace pocketos {

void Graphics::attach( uint16_t* b, size_t cap, int w, int h ) {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
    for ( auto& region : retained_ )
        region = {};
#endif
    bind_surface( b, cap, w, h );
}

void Graphics::bind_surface( uint16_t* b, size_t cap, int w, int h ) {
    previous_ = nullptr;
    covered_ = nullptr;
    pixels_ = b;
    capacity_ = cap;
    width_ = w;
    height_ = h;
    reset_damage();
#if defined( POCKETOS_GRAPHICS_PRESERVED_CLEAR ) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    clear_history_index_ = -1;
    if ( b && w > 0 && h > 0 ) {
        for ( int i = 0; i < ClearHistoryCount; ++i ) {
            const ClearHistory& history = clear_history_[i];
            if ( history.pixels == b && history.width == w && history.height == h ) {
                clear_history_index_ = i;
                break;
            }
        }
        if ( clear_history_index_ < 0 ) {
            clear_history_index_ = next_clear_history_;
            next_clear_history_ = ( next_clear_history_ + 1 ) % ClearHistoryCount;

            ClearHistory& history = clear_history_[clear_history_index_];
            history = {};
            history.pixels = b;
            history.width = w;
            history.height = h;
        }
    }
#endif
}

// The scanout provider has fenced reuse of the new writable page. The old
// page remains readable, but must never be written until it is returned.
void Graphics::attach_next( uint16_t* b, size_t cap ) {
    if ( !b || b == pixels_ || cap < size_t( width_ ) * height_ ) return;

    const auto* displayed = static_cast<const Graphics&>( *this ).pixels();
    bind_surface( b, cap, width_, height_ );
    previous_ = displayed;
}

void Graphics::restore_previous() {
    invalidate_retained();
    copy_pixels( pixels_, previous_, size_t( width_ ) * height_ );
    previous_ = nullptr;
#if defined( POCKETOS_GRAPHICS_PRESERVED_CLEAR ) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    if ( clear_history_index_ >= 0 ) clear_history_[clear_history_index_].background_valid = false;
#endif
}

#if defined( POCKETOS_RAITH_LINUX ) ||                                                                       \
    ( defined( POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS ) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0 )
namespace {
// Frames begun on any surface. The filtered glyph cache of text_at_height()
// reads it to tell a glyph that is being drawn from one that has gone.
uint32_t frames_begun = 0;
}


void Graphics::begin_frame() {
    reset_damage();
    ++frames_begun;
}
#else
void Graphics::begin_frame() {
    reset_damage();
}
#endif

// The caller now replaces the whole page. So the displayed page need not be
// copied in before a partial draw, as preserve() would do.
void Graphics::uncover() {
    if ( !covered_ ) return;
    pixels_ = covered_;
    covered_ = nullptr;
    previous_ = nullptr;
    invalidate_retained();
}

void Graphics::damage( int x, int y, int w, int h ) {
    if ( w <= 0 || h <= 0 ) return;

    int x2 = x + w;
    int y2 = y + h;

    x = clamp_int( x, 0, width_ );
    y = clamp_int( y, 0, height_ );
    x2 = clamp_int( x2, 0, width_ );
    y2 = clamp_int( y2, 0, height_ );
    if ( x2 <= x || y2 <= y ) return;
#ifdef POCKETOS_NATIVE_DAMAGE_TILES
    if ( width_ <= PocketOSDamageTiles::Extent && height_ <= PocketOSDamageTiles::Extent )
        damage_tiles_.mark( x, y, x2 - x, y2 - y );
#endif
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
    if ( auto* region = retained_page() ) {
        const auto& r = region->rect;
        if ( r.valid && x < r.x + r.w && r.x < x2 && y < r.y + r.h && r.y < y2 ) region->rect.valid = false;
    }
#endif
    if ( !damage_.valid ) {
        damage_ = { x, y, x2 - x, y2 - y, true };
    } else {
        const int old_x2 = damage_.x + damage_.w;
        const int old_y2 = damage_.y + damage_.h;
        const int nx = x < damage_.x ? x : damage_.x;
        const int ny = y < damage_.y ? y : damage_.y;
        const int ex = x2 > old_x2 ? x2 : old_x2;
        const int ey = y2 > old_y2 ? y2 : old_y2;

        damage_ = { nx, ny, ex - nx, ey - ny, true };
    }
#if defined( POCKETOS_GRAPHICS_PRESERVED_CLEAR ) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    if ( clear_history_index_ >= 0 ) {
        ClearHistory& history = clear_history_[clear_history_index_];
        if ( !history.overflow ) {
            bool merged = false;

            for ( int i = 0; i < history.region_count; ++i ) {
                DamageRect& old = history.region[i];
                const int old_x2 = old.x + old.w;
                const int old_y2 = old.y + old.h;

                if ( x > old_x2 || x2 < old.x || y > old_y2 || y2 < old.y ) continue;

                const int nx = x < old.x ? x : old.x;
                const int ny = y < old.y ? y : old.y;
                const int ex = x2 > old_x2 ? x2 : old_x2;
                const int ey = y2 > old_y2 ? y2 : old_y2;

                old = { nx, ny, ex - nx, ey - ny, true };
                merged = true;
                break;
            }

            if ( !merged ) {
                if ( history.region_count < ClearRegionCapacity ) {
                    history.region[history.region_count++] = { x, y, x2 - x, y2 - y, true };
                } else {
                    history.overflow = true;
                }
            }
        }
    }
#endif
}

#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
Graphics::RetainedRegion* Graphics::retained_page() {
    for ( auto& region : retained_ )
        if ( region.page == pixels_ ) return &region;
    return nullptr;
}
#endif

void Graphics::invalidate_retained() {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
    if ( auto* region = retained_page() ) region->rect.valid = false;
#endif
}

bool Graphics::clear_retaining( int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes ) {
    return clear_retaining_prefix( x, y, w, h, bg, key, bytes, bytes, nullptr );
}

bool Graphics::clear_retaining_prefix( int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes,
    size_t prefix, void* previous_key ) {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
    if ( !ready() || !key || !prefix || prefix > bytes || bytes > RetainedKeyBytes ||
        ( prefix < bytes && !previous_key ) )
        return false;
    // A complete unchanged scene already on scanout needs no new writable
    // page. This is safe even if that page is stale: keep the displayed
    // page as the read-only logical image until an actual draw. A prefix
    // match alone is insufficient; every key byte must match the front.
    if ( previous_ && !damage_.valid && x == 0 && y == 0 && w == width_ && h == height_ ) {
        for ( const auto& front : retained_ ) {
            const auto& r = front.rect;
            if ( front.page == previous_ && r.valid && r.x == x && r.y == y && r.w == w && r.h == h &&
                front.bytes == bytes && memcmp( front.key, key, bytes ) == 0 ) {
                if ( previous_key ) memcpy( previous_key, front.key, bytes );
                ++retained_hits_;
                return true;
            }
        }
    }
    auto* cached = retained_page();
    if ( !cached || !cached->rect.valid || cached->bytes != bytes ) return false;
    const auto& r = cached->rect;
    if ( r.x != x || r.y != y || r.w != w || r.h != h || memcmp( cached->key, key, prefix ) != 0 )
        return false;
    if ( previous_key ) memcpy( previous_key, cached->key, bytes );
    // A fully retained region on the same persistent surface writes no
    // pixels. Keep exact damage from subsequent cell/overlay draws only.
    // The alternate unpreserved back page still needs a full declaration.
    if ( !previous_ && x == 0 && y == 0 && w == width_ && h == height_ ) {
        ++retained_hits_;
        return true;
    }
    // The full frame is now defined by the old back-page region plus
    // the surrounding background. No read or copy from the active page.
    previous_ = nullptr;
    auto fill = [bg]( uint16_t* dst, int count ) {
        if ( uint8_t( bg ) == uint8_t( bg >> 8 ) )
            memset( dst, uint8_t( bg ), size_t( count ) * 2 );
        else
            span_fill( dst, count, bg );
    };
    fill( pixels_, y * width_ );
    if ( x || x + w < width_ )
        for ( int row = y; row < y + h; ++row ) {
            auto* dst = pixels_ + size_t( row ) * width_;
            if ( x ) fill( dst, x );
            if ( x + w < width_ ) fill( dst + x + w, width_ - x - w );
        }
    fill( pixels_ + size_t( y + h ) * width_, ( height_ - y - h ) * width_ );
    full_damage();
    ++retained_hits_;
#if defined( POCKETOS_GRAPHICS_PRESERVED_CLEAR ) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    if ( clear_history_index_ >= 0 ) clear_history_[clear_history_index_].background_valid = false;
#endif
    return true;
#else
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)bg;
    (void)key;
    (void)bytes;
    (void)prefix;
    (void)previous_key;
    return false;
#endif
}

void Graphics::remember_region( int x, int y, int w, int h, const void* key, size_t bytes ) {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
    if ( !ready() || previous_ || !key || !bytes || bytes > RetainedKeyBytes || x < 0 || y < 0 || w <= 0 ||
        h <= 0 || w > width_ || h > height_ || x > width_ - w || y > height_ - h )
        return;
    auto* cached = retained_page();
    if ( !cached ) {
        cached = &retained_[next_retained_];
        next_retained_ = ( next_retained_ + 1 ) % 2;
    }
    cached->page = pixels_;
    cached->rect = { x, y, w, h, true };
    cached->bytes = bytes;
    memcpy( cached->key, key, bytes );
#else
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)key;
    (void)bytes;
#endif
}

void Graphics::clear( uint16_t c ) {
    if ( !ready() ) return;
    invalidate_retained();
    previous_ = nullptr; // clear defines the entire new page; no restore needed

    uint16_t* dst = pixels_;
    const size_t total = static_cast<size_t>( width_ ) * height_;
#if defined( POCKETOS_GRAPHICS_PRESERVED_CLEAR ) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    if ( clear_history_index_ >= 0 ) {
        ClearHistory& history = clear_history_[clear_history_index_];

        if ( history.background_valid && history.background == c && !history.overflow ) {
            for ( int i = 0; i < history.region_count; ++i ) {
                const DamageRect& region = history.region[i];
                for ( int yy = 0; yy < region.h; ++yy ) {
                    span_fill( dst + static_cast<size_t>( region.y + yy ) * width_ + region.x, region.w, c );
                }
            }

            history.region_count = 0;
            full_damage();
            return;
        }

        history.region_count = 0;
        history.overflow = false;
        history.background = c;
        history.background_valid = true;
    }
#endif
    // RGB565 black, white, and any other byte-uniform color can use libc's
    // highly optimized bulk fill. Other colors use paired 32-bit stores.
    if ( static_cast<uint8_t>( c ) == static_cast<uint8_t>( c >> 8 ) ) {
        memset( dst, static_cast<uint8_t>( c ), total * sizeof( uint16_t ) );
    } else {
        span_fill( dst, static_cast<int>( total ), c );
    }

    full_damage();
}

void Graphics::slide_up( int rows, uint16_t background ) {
    if ( !ready() || rows <= 0 ) return;

    if ( rows >= height_ ) {
        clear( background );
        return;
    }

    const size_t exposed = size_t( rows ) * width_;
    const size_t remaining = size_t( height_ - rows ) * width_;

    // On a page-flipping provider read directly from the displayed page. On
    // a single buffer copy_pixels handles overlapping addresses safely.
    const uint16_t* source = static_cast<const Graphics&>( *this ).pixels();
    uint16_t* destination = overwrite_pixels();

    copy_pixels( destination, source + exposed, remaining );
    span_fill( destination + remaining, static_cast<int>( exposed ), background );
    damage( 0, 0, width_, height_ );
}

void Graphics::pixel( int x, int y, uint16_t c ) {
    if ( !ready() || x < 0 || y < 0 || x >= width_ || y >= height_ ) return;
    preserve();
    pixels_[static_cast<size_t>( y ) * width_ + x] = c;
    damage( x, y, 1, 1 );
}

void Graphics::line( int x0, int y0, int x1, int y1, uint16_t c ) {
    if ( !ready() ) return;
    preserve();

    const int min_x = x0 < x1 ? x0 : x1;
    const int max_x = x0 > x1 ? x0 : x1;
    const int min_y = y0 < y1 ? y0 : y1;
    const int max_y = y0 > y1 ? y0 : y1;

    if ( y0 == y1 ) {
        hline_clipped( pixels_, width_, height_, x0, x1, y0, c );
        damage( min_x, min_y, max_x - min_x + 1, 1 );
        return;
    }

    if ( x0 == x1 ) {
        vline_clipped( pixels_, width_, height_, x0, y0, y1, c );
        damage( min_x, min_y, 1, max_y - min_y + 1 );
        return;
    }

    int dx = abs( x1 - x0 );
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs( y1 - y0 );
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    for ( ;; ) {
        plot_clipped( pixels_, width_, height_, x0, y0, c );
        if ( x0 == x1 && y0 == y1 ) break;

        const int e2 = err * 2;

        if ( e2 >= dy ) {
            err += dy;
            x0 += sx;
        }

        if ( e2 <= dx ) {
            err += dx;
            y0 += sy;
        }
    }

    damage( min_x, min_y, max_x - min_x + 1, max_y - min_y + 1 );
}

// Striped graph fill: the original gradient, but RGB565 colours are looked
// up once and writes run along rows instead of jumping by a PSRAM stride.
// No per-pixel clipping, floating-point divide or damage bookkeeping.
void Graphics::graph_gradient( int x0, int y0, int x1, int y1, int floor, const uint16_t ( &palette )[71] ) {
    if ( !ready() || x1 < x0 || x1 < 0 || x0 >= width_ || floor <= 0 ) return;

    const int left = x0 < 0 ? 0 : x0, right = x1 >= width_ ? width_ - 1 : x1;
    const int bottom = floor < height_ ? floor : height_;
    const int min_y = y0 < y1 ? y0 : y1;
    const int top = min_y < 0 ? 0 : min_y + 1;

    if ( top >= bottom ) return;
    preserve();

    if ( y0 == y1 || x0 == x1 ) {
        const int first = ( y0 < 0 ? 0 : y0 + 1 ) + ( ( ( y0 < 0 ? 0 : y0 + 1 ) - y0 ) % 2 == 0 ? 1 : 0 );
        const int denominator = floor - y0 + 1;

        if ( denominator <= 1 ) return;

        for ( int y = first; y < bottom; y += 2 ) {
            span_fill( pixels_ + size_t( y ) * width_ + left, right - left + 1,
                palette[( 70 * ( floor - y ) ) / denominator] );
        }

        if ( first < bottom ) damage( left, first, right - left + 1, ( ( bottom - 1 - first ) / 2 ) * 2 + 1 );
        return;
    }

    constexpr int Tile = 32;

    for ( int start = left; start <= right; start += Tile ) {
        const int count = right - start + 1 < Tile ? right - start + 1 : Tile;
        int curve[Tile], low = bottom, max_y = -1, min_x = right + 1, max_x = -1;
        graph_delta::GradientIndex grad[Tile];

        for ( int i = 0; i < count; ++i ) {
            const float t = x1 == x0 ? 0.f : ( start + i - x0 ) / float( x1 - x0 );
            curve[i] = static_cast<int>( y0 + ( y1 - y0 ) * t );
            grad[i] = graph_delta::GradientIndex( floor - curve[i] + 1 );

            int first = curve[i] < 0 ? 0 : curve[i] + 1;
            if ( ( first - curve[i] ) % 2 == 0 ) ++first;

            if ( first < bottom ) {
                if ( first < low ) low = first;

                const int last = first + ( ( bottom - 1 - first ) / 2 ) * 2;
                if ( last > max_y ) max_y = last;
                if ( start + i < min_x ) min_x = start + i;
                if ( start + i > max_x ) max_x = start + i;
            }
        }

        if ( max_y < low ) continue;

        for ( int y = low; y <= max_y; ++y ) {
            uint16_t* row = pixels_ + size_t( y ) * width_ + start;
            const int numerator = 70 * ( floor - y );

            for ( int i = 0; i < count; ++i ) {
                if ( y > curve[i] && ( ( y - curve[i] ) & 1 ) ) row[i] = palette[grad[i].at( numerator )];
            }
        }

        damage( min_x, low, max_x - min_x + 1, max_y - low + 1 );
    }
}

void Graphics::update_graph_delta( int left, int right, int bottom, const uint16_t* old_heights,
    const uint16_t* new_heights, int count, uint16_t panel, uint16_t accent,
    const uint16_t ( &palette )[71] ) {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
    using namespace graph_delta;
    if ( !ready() || previous_ || !old_heights || !new_heights || count < 2 || left < 0 || right >= width_ ||
        right - left < count - 1 || bottom < 0 || bottom >= height_ )
        return;
    if ( memcmp( old_heights, new_heights, size_t( count ) * sizeof( uint16_t ) ) == 0 ) return;
    for ( int i = 0; i < count; ++i )
        if ( old_heights[i] > bottom || new_heights[i] > bottom ) return;
    constexpr int Tile = 32;
    uint32_t changed_pixels = 0;
    int xlo = width_, xhi = -1, ylo = height_, yhi = -1;
    const int floor = bottom + 1;
    for ( int first = left; first <= right; first += Tile ) {
        const int length = right - first + 1 < Tile ? right - first + 1 : Tile;

        if ( !tile_changes( first, first + length - 1, left, right, old_heights, new_heights, count ) )
            continue;

        Column old[Tile], next[Tile];
        build_columns( old, first, length, left, right, bottom, old_heights, count );
        build_columns( next, first, length, left, right, bottom, new_heights, count );

        // Find only changed columns. Walk exact color intervals in a
        // small RAM tile, then write the dirty pixels in scanline order.
        // Unchanged rows/columns never incur per-pixel comparisons or
        // reads from the PSRAM-backed page.
        struct Patch {
            int x, lo, hi;
        };

        Patch patches[Tile];
        int n = 0, top = height_, end = -1;

        for ( int i = 0; i < length; ++i ) {
            if ( old[i].equals( next[i] ) ) continue;

            const int lo = min_y( old[i], next[i] ), hi = max_y( old[i], next[i], bottom );
            patches[n++] = { i, lo, hi };
            if ( lo < top ) top = lo;
            if ( hi > end ) end = hi;
        }

        constexpr int Rows = 32;

        for ( int y0 = top; y0 <= end; y0 += Rows ) {
            uint32_t dirty[Rows] = {};
            uint16_t colors[Rows][Tile];
            const int y1 = y0 + Rows - 1 < end ? y0 + Rows - 1 : end;

            for ( int i = 0; i < n; ++i ) {
                const auto& p = patches[i];
                const int lo = p.lo > y0 ? p.lo : y0, hi = p.hi < y1 ? p.hi : y1;

                if ( lo > hi ) continue;

                for ( int parity = 0; parity < 2; ++parity ) {
                    int y = lo + ( ( lo ^ parity ) & 1 );
                    while ( y <= hi ) {
                        const auto a = color_run( old[p.x], y, floor, panel, accent, palette );
                        const auto b = color_run( next[p.x], y, floor, panel, accent, palette );
                        int stop = a.until < b.until ? a.until : b.until;

                        if ( stop > hi + 1 ) stop = hi + 1;

                        // Exclusive boundary on the same row parity.
                        stop += ( ( stop ^ parity ) & 1 );

                        if ( a.color != b.color ) {
                            const uint32_t bit = uint32_t( 1 ) << p.x;

                            for ( int r = y; r < stop; r += 2 ) {
                                dirty[r - y0] |= bit;
                                colors[r - y0][p.x] = b.color;
                            }

                            changed_pixels += uint32_t( ( stop - y ) / 2 );
                            if ( first + p.x < xlo ) xlo = first + p.x;
                            if ( first + p.x > xhi ) xhi = first + p.x;
                            if ( y < ylo ) ylo = y;
                            if ( stop - 2 > yhi ) yhi = stop - 2;
                        }

                        y = stop;
                    }
                }
            }

            for ( int row = 0; row <= y1 - y0; ++row ) {
                auto* dst = pixels_ + size_t( y0 + row ) * width_ + first;
                uint32_t mask = dirty[row];

                while ( mask ) {
                    const unsigned x = unsigned( __builtin_ctz( mask ) );
                    dst[x] = colors[row][x];
                    mask &= mask - 1;
                }
            }
        }
    }
    if ( changed_pixels ) damage( xlo, ylo, xhi - xlo + 1, yhi - ylo + 1 );
    ++graph_delta_updates_;
    graph_delta_pixels_ += changed_pixels;
#else
    (void)left;
    (void)right;
    (void)bottom;
    (void)old_heights;
    (void)new_heights;
    (void)count;
    (void)panel;
    (void)accent;
    (void)palette;
#endif
}

void Graphics::rect( int x, int y, int w, int h, uint16_t c ) {
    if ( !ready() || w <= 0 || h <= 0 ) return;
    preserve();
    hline_clipped( pixels_, width_, height_, x, x + w - 1, y, c );
    hline_clipped( pixels_, width_, height_, x, x + w - 1, y + h - 1, c );
    vline_clipped( pixels_, width_, height_, x, y, y + h - 1, c );
    vline_clipped( pixels_, width_, height_, x + w - 1, y, y + h - 1, c );
    damage( x, y, w, h );
}

void Graphics::fill_rect( int x, int y, int w, int h, uint16_t c ) {
    if ( !ready() || w <= 0 || h <= 0 ) return;

    const int x0 = clamp_int( x, 0, width_ );
    const int y0 = clamp_int( y, 0, height_ );
    const int x1 = clamp_int( x + w, 0, width_ );
    const int y1 = clamp_int( y + h, 0, height_ );

    if ( x1 <= x0 || y1 <= y0 ) return;

    if ( x0 == 0 && y0 == 0 && x1 == width_ && y1 == height_ )
        previous_ = nullptr;
    else
        preserve();

    const int span = x1 - x0;

    for ( int yy = y0; yy < y1; ++yy ) {
        span_fill( pixels_ + static_cast<size_t>( yy ) * width_ + x0, span, c );
    }

    damage( x0, y0, span, y1 - y0 );
}

void Graphics::round_rect( int x, int y, int w, int h, int r, uint16_t c, bool fill ) {
    if ( !ready() || w <= 0 || h <= 0 ) return;

    if ( r <= 0 ) {
        fill ? fill_rect( x, y, w, h, c ) : rect( x, y, w, h, c );
        return;
    }

    preserve();
    r = clamp_int( r, 1, ( w < h ? w : h ) / 2 );

    if ( fill ) {
        const int left_center = x + r;
        const int right_center = x + w - r - 1;
        const int top_center = y + r;
        const int bottom_center = y + h - r - 1;

        for ( int row = top_center; row <= bottom_center; ++row ) {
            hline_clipped( pixels_, width_, height_, x, x + w - 1, row, c );
        }

        const int radius_squared = r * r;
        int extent = r;

        for ( int offset = 1; offset <= r; ++offset ) {
            while ( extent > 0 && extent * extent + offset * offset > radius_squared ) {
                --extent;
            }

            hline_clipped( pixels_, width_, height_, left_center - extent, right_center + extent,
                top_center - offset, c );
            hline_clipped( pixels_, width_, height_, left_center - extent, right_center + extent,
                bottom_center + offset, c );
        }
    } else {
        const int left_center = x + r;
        const int right_center = x + w - r - 1;
        const int top_center = y + r;
        const int bottom_center = y + h - r - 1;
        int dx = r;
        int dy = 0;
        int error = 1 - r;

        while ( dx >= dy ) {
            plot_clipped( pixels_, width_, height_, left_center - dx, top_center - dy, c );
            plot_clipped( pixels_, width_, height_, left_center - dy, top_center - dx, c );
            plot_clipped( pixels_, width_, height_, right_center + dx, top_center - dy, c );
            plot_clipped( pixels_, width_, height_, right_center + dy, top_center - dx, c );
            plot_clipped( pixels_, width_, height_, left_center - dx, bottom_center + dy, c );
            plot_clipped( pixels_, width_, height_, left_center - dy, bottom_center + dx, c );
            plot_clipped( pixels_, width_, height_, right_center + dx, bottom_center + dy, c );
            plot_clipped( pixels_, width_, height_, right_center + dy, bottom_center + dx, c );
            ++dy;

            if ( error < 0 ) {
                error += 2 * dy + 1;
            } else {
                --dx;
                error += 2 * ( dy - dx ) + 1;
            }
        }

        hline_clipped( pixels_, width_, height_, x + r, x + w - r - 1, y, c );
        hline_clipped( pixels_, width_, height_, x + r, x + w - r - 1, y + h - 1, c );
        vline_clipped( pixels_, width_, height_, x, y + r, y + h - r - 1, c );
        vline_clipped( pixels_, width_, height_, x + w - 1, y + r, y + h - r - 1, c );
    }

    damage( x, y, w, h );
}

void Graphics::circle( int cx, int cy, int r, uint16_t c ) {
    if ( !ready() || r < 0 ) return;
    preserve();

    int x = r;
    int y = 0;
    int err = 0;

    while ( x >= y ) {
        plot_clipped( pixels_, width_, height_, cx + x, cy + y, c );
        plot_clipped( pixels_, width_, height_, cx + y, cy + x, c );
        plot_clipped( pixels_, width_, height_, cx - y, cy + x, c );
        plot_clipped( pixels_, width_, height_, cx - x, cy + y, c );
        plot_clipped( pixels_, width_, height_, cx - x, cy - y, c );
        plot_clipped( pixels_, width_, height_, cx - y, cy - x, c );
        plot_clipped( pixels_, width_, height_, cx + y, cy - x, c );
        plot_clipped( pixels_, width_, height_, cx + x, cy - y, c );
        ++y;
        if ( err <= 0 ) err += 2 * y + 1;

        if ( err > 0 ) {
            --x;
            err -= 2 * x + 1;
        }
    }

    damage( cx - r, cy - r, r * 2 + 1, r * 2 + 1 );
}

void Graphics::fill_circle( int cx, int cy, int r, uint16_t c ) {
    if ( !ready() || r < 0 ) return;
    preserve();

    const int radius_squared = r * r;
    int extent = r;

    for ( int offset = 0; offset <= r; ++offset ) {
        while ( extent > 0 && extent * extent + offset * offset > radius_squared ) {
            --extent;
        }

        hline_clipped( pixels_, width_, height_, cx - extent, cx + extent, cy + offset, c );

        if ( offset ) {
            hline_clipped( pixels_, width_, height_, cx - extent, cx + extent, cy - offset, c );
        }
    }

    damage( cx - r, cy - r, r * 2 + 1, r * 2 + 1 );
}


namespace {
using namespace render_quality;

struct SmoothTarget {
    uint16_t* pixels;
    int width, height;

    void blend( int64_t x, int64_t y, uint16_t color, unsigned count ) const {
        if ( !count || x < 0 || y < 0 || x >= width || y >= height ) return;
        auto& dst = pixels[static_cast<size_t>( y ) * width + static_cast<size_t>( x )];
        dst = count == 64 ? color : blend64( dst, color, count );
    }

    void span( int64_t x0, int64_t x1, int64_t y, uint16_t color ) const {
        if ( y < 0 || y >= height || x1 < x0 || x1 < 0 || x0 >= width ) return;

        const int lo = x0 < 0 ? 0 : static_cast<int>( x0 );
        const int hi = x1 >= width ? width - 1 : static_cast<int>( x1 );

        span_fill( pixels + static_cast<size_t>( y ) * width + lo, hi - lo + 1, color );
    }

    bool row_visible( int64_t y ) const { return y >= 0 && y < height; }
};
}


void Graphics::round_rect_aa( int x, int y, int w, int h, int radius, uint16_t color ) {
    if ( !ready() || w <= 0 || h <= 0 ) return;

    const int64_t right = int64_t( x ) + w - 1, bottom = int64_t( y ) + h - 1;
    if ( right < 0 || bottom < 0 || x >= width_ || y >= height_ ) return;

    const int maximum = ( ( w < h ? w : h ) - 1 ) / 2;
    const int r = clamp_int( radius, 0, maximum );

    if ( right > INT32_MAX - 1 || bottom > INT32_MAX - 1 ) return;

    if ( r == 0 ) {
        fill_rect( x, y, w, h, color );
        return;
    }

    if ( r > render_quality::maximum_radius ) {
        // The shared fixed-point kernel is deliberately bounded. Unusually
        // large (desktop) UI radii retain the original renderer.
        if ( r <= 16384 ) round_rect( x, y, w, h, r, color, true );
        return;
    }

    preserve();

    const SmoothTarget out{ pixels_, width_, height_ };
    const int64_t left_center = int64_t( x ) + r, right_center = right - r;
    const int64_t top_center = int64_t( y ) + r, bottom_center = bottom - r;
    const int64_t first = top_center < 0 ? 0 : top_center;
    const int64_t last = bottom_center >= height_ ? height_ - 1 : bottom_center;

    for ( int64_t row = first; row <= last; ++row )
        out.span( x, right, row, color );

    // Outer radius extends to the edge of the bounding pixel, so the
    // curved cap meets the fully covered straight side without a dark seam.
    render_quality::raster::cap_rows(
        out, left_center, right_center, top_center, bottom_center, r, 16 * r + 8, 1, color );
    damage( x, y, w, h );
}

void Graphics::fill_circle_aa( int cx, int cy, int r, uint16_t color ) {
    if ( !ready() || r < 0 ) return;

    if ( r == 0 ) {
        pixel( cx, cy, color );
        return;
    }

    if ( int64_t( cx ) + r < 0 || int64_t( cy ) + r < 0 || int64_t( cx ) - r >= width_ ||
        int64_t( cy ) - r >= height_ )
        return;

    if ( r > render_quality::maximum_radius ) {
        if ( r <= 16384 && cx >= INT32_MIN + r && cy >= INT32_MIN + r && cx <= INT32_MAX - 1 - r &&
            cy <= INT32_MAX - 1 - r )
            fill_circle( cx, cy, r, color );
        return;
    }

    preserve();

    const SmoothTarget out{ pixels_, width_, height_ };
    render_quality::raster::cap_rows( out, cx, cx, cy, cy, r, 16 * r, 0, color );

    // Clip in the wide domain before exporting a damage rectangle.
    const int64_t x0 = int64_t( cx ) - r, y0 = int64_t( cy ) - r;
    const int64_t x1 = int64_t( cx ) + r + 1, y1 = int64_t( cy ) + r + 1;
    const int lo_x = x0 < 0 ? 0 : static_cast<int>( x0 ), lo_y = y0 < 0 ? 0 : static_cast<int>( y0 );
    const int hi_x = x1 > width_ ? width_ : static_cast<int>( x1 );
    const int hi_y = y1 > height_ ? height_ : static_cast<int>( y1 );

    damage( lo_x, lo_y, hi_x - lo_x, hi_y - lo_y );
}

void Graphics::line_aa( int x0, int y0, int x1, int y1, uint16_t color ) {
    if ( !ready() ) return;

    int64_t dx = int64_t( x1 ) - x0, dy = int64_t( y1 ) - y0;
    const auto abs64 = []( int64_t v ) { return v < 0 ? -v : v; };
    const bool steep = abs64( dy ) > abs64( dx );
    const auto swap = []( int& a, int& b ) {
        const int t = a;
        a = b;
        b = t;
    };

    if ( steep ) {
        swap( x0, y0 );
        swap( x1, y1 );
    }

    if ( x1 < x0 ) {
        swap( x0, x1 );
        swap( y0, y1 );
    }

    dx = int64_t( x1 ) - x0;
    dy = int64_t( y1 ) - y0;

    const int w = steep ? height_ : width_, h = steep ? width_ : height_;
    if ( x1 < 0 || x0 >= w || ( y0 < 0 && y1 < 0 ) || ( y0 >= h && y1 >= h ) ) return;

    if ( dx > render_quality::maximum_line_length ) {
        // Bounded vector strokes are intended for short UI details, not
        // long raster lines. Preserve hardware-friendly legacy fallback.
        if ( abs64( dx ) <= 32767 && abs64( dy ) <= 32767 ) {
            if ( steep )
                line( y0, x0, y1, x1, color );
            else
                line( x0, y0, x1, y1, color );
        }
        return;
    }

    const int first = x0 < 0 ? 0 : x0, last = x1 >= w ? w - 1 : x1;
    preserve();

    const SmoothTarget out{ pixels_, width_, height_ };

    if ( dy == 0 ) {
        // For an axis-aligned half-pixel-radius stroke the 8x8 sample
        // grid covers every interior pixel completely, and no neighbours.
        // Each endpoint has 32 interior samples plus 26 disk samples;
        // a zero-length segment is just the 52-sample disk. Preserve the
        // same exact AA caps, even when clipped; fill the interior as spans.
        const auto cap = [&]( int along, unsigned coverage ) {
            if ( steep )
                out.blend( y0, along, color, coverage );
            else
                out.blend( along, y0, color, coverage );
        };

        if ( !dx )
            cap( x0, 52 );
        else {
            if ( first == x0 ) cap( x0, 58 );

            const int a = first == x0 ? first + 1 : first;
            const int b = last == x1 ? last - 1 : last;

            if ( steep ) {
                for ( int along = a; along <= b; ++along )
                    out.blend( y0, along, color, 64 );
            } else
                out.span( a, b, y0, color );

            if ( last == x1 ) cap( x1, 58 );
        }

        if ( steep )
            damage( y0, first, 1, last - first + 1 );
        else
            damage( first, y0, last - first + 1, 1 );

        return;
    }

    int left = width_, right = -1, top = height_, bottom = -1;

    for ( int x = first; x <= last; ++x ) {
        const int u = x - x0;
        const int64_t num = int64_t( u ) * dy;
        const int64_t step = dx ? num / dx - ( num % dx < 0 ? 1 : 0 ) : 0;
        const int64_t center = int64_t( y0 ) + step;
        const int64_t lo = center - 1 < 0 ? 0 : center - 1, hi = center + 2 >= h ? h - 1 : center + 2;

        for ( int64_t y = lo; y <= hi; ++y ) {
            const int v = static_cast<int>( y - y0 );
            const int64_t cross = int64_t( u ) * dy - int64_t( v ) * dx;

            // RASTA's conservative 1.25 pixel center rejection.
            if ( 16 * cross * cross > 25 * ( dx * dx + dy * dy ) ) continue;

            const unsigned count =
                render_quality::line_samples( u, v, static_cast<int>( dx ), static_cast<int>( dy ) );
            if ( !count ) continue;

            const int tx = steep ? static_cast<int>( y ) : x, ty = steep ? x : static_cast<int>( y );
            out.blend( tx, ty, color, count );
            if ( tx < left ) left = tx;
            if ( tx > right ) right = tx;
            if ( ty < top ) top = ty;
            if ( ty > bottom ) bottom = ty;
        }
    }

    if ( right >= left && bottom >= top ) damage( left, top, right - left + 1, bottom - top + 1 );
}

void Graphics::ui_round_rect( int x, int y, int w, int h, int r, uint16_t color ) {
    if ( render_quality::ui_enabled( width_, height_ ) )
        round_rect_aa( x, y, w, h, r, color );
    else
        round_rect( x, y, w, h, r, color, true );
}

void Graphics::ui_fill_circle( int x, int y, int r, uint16_t color ) {
    if ( render_quality::ui_enabled( width_, height_ ) )
        fill_circle_aa( x, y, r, color );
    else
        fill_circle( x, y, r, color );
}

void Graphics::ui_line( int x0, int y0, int x1, int y1, uint16_t color ) {
    if ( render_quality::ui_enabled( width_, height_ ) )
        line_aa( x0, y0, x1, y1, color );
    else
        line( x0, y0, x1, y1, color );
}

void Graphics::triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c ) {
    line( x0, y0, x1, y1, c );
    line( x1, y1, x2, y2, c );
    line( x2, y2, x0, y0, c );
}

void Graphics::fill_triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c ) {
    if ( !ready() ) return;
    preserve();

    struct Point {
        int x;
        int y;
    } points[3] = { { x0, y0 }, { x1, y1 }, { x2, y2 } };

    if ( points[1].y < points[0].y ) {
        const Point swap = points[0];
        points[0] = points[1];
        points[1] = swap;
    }

    if ( points[2].y < points[0].y ) {
        const Point swap = points[0];
        points[0] = points[2];
        points[2] = swap;
    }

    if ( points[2].y < points[1].y ) {
        const Point swap = points[1];
        points[1] = points[2];
        points[2] = swap;
    }

    const int min_x = x0 < x1 ? ( x0 < x2 ? x0 : x2 ) : ( x1 < x2 ? x1 : x2 );
    const int max_x = x0 > x1 ? ( x0 > x2 ? x0 : x2 ) : ( x1 > x2 ? x1 : x2 );

    if ( points[0].y == points[2].y ) {
        hline_clipped( pixels_, width_, height_, min_x, max_x, points[0].y, c );
        damage( min_x, points[0].y, max_x - min_x + 1, 1 );
        return;
    }

    auto draw_half = [&]( const Point& a, const Point& b, bool include_last ) {
        if ( a.y == b.y ) return;

        const int y_end = include_last ? b.y : b.y - 1;
        const int long_step = ( ( points[2].x - points[0].x ) * 65536 ) / ( points[2].y - points[0].y );
        const int short_step = ( ( b.x - a.x ) * 65536 ) / ( b.y - a.y );
        int long_x = points[0].x * 65536 + long_step * ( a.y - points[0].y );
        int short_x = a.x * 65536;

        for ( int yy = a.y; yy <= y_end; ++yy ) {
            const int lx = long_x >> 16;
            const int sx = short_x >> 16;

            hline_clipped( pixels_, width_, height_, lx, sx, yy, c );
            long_x += long_step;
            short_x += short_step;
        }
    };
    draw_half( points[0], points[1], false );
    draw_half( points[1], points[2], true );
    damage( min_x, points[0].y, max_x - min_x + 1, points[2].y - points[0].y + 1 );
}

uint8_t Graphics::mask_sample( const PocketOSSurface& surface, int x, int y ) {
    const int bpp = static_cast<int>( surface.format );
    if ( !valid_mask( surface ) || x < 0 || y < 0 || x >= surface.width || y >= surface.height ) return 0;
    return mask_alpha( static_cast<const uint8_t*>( surface.data ), surface.width, x, y, bpp );
}

void Graphics::glyph( const PocketOSFont& font, int x, int y, int scale, uint16_t c, uint8_t ch ) {
    if ( !ready() || !font.atlas || font.atlas_columns == 0 || font.atlas_rows == 0 || ch < font.char_start ||
        ch > font.char_end || scale < 1 ) {
        return;
    }

    const int index = ch - font.char_start;
    if ( index >= font.atlas_columns * font.atlas_rows ) return;

    const int cell_x = ( index % font.atlas_columns ) * font.cell_width;
    const int cell_y = ( index / font.atlas_columns ) * font.cell_height;

    if ( cell_x + font.cell_width > font.atlas->width || cell_y + font.cell_height > font.atlas->height ) {
        return;
    }

    preserve();
    blend_mask_region( pixels_, width_, height_, *font.atlas, cell_x, cell_y, font.cell_width,
        font.cell_height, x, y, scale, c );
}

void Graphics::text( const PocketOSFont& font, int x, int y, int scale, uint16_t c, const char* t ) {
    if ( !t || !font.atlas || !valid_mask( *font.atlas ) ) return;
    if ( scale < 1 ) scale = 1;

    const int origin_x = x;
    const int origin_y = y;
    int line_width = 0;
    int max_width = 0;
    int line_count = 1;

    for ( ; *t; ++t ) {
        uint8_t ch = static_cast<uint8_t>( *t );

        if ( ch == '\n' ) {
            if ( line_width > max_width ) max_width = line_width;
            line_width = 0;
            x = origin_x;
            y += font.cell_height * scale;
            ++line_count;
            continue;
        }

        if ( ch < font.char_start || ch > font.char_end ) {
            ch = ( '?' >= font.char_start && '?' <= font.char_end ) ? '?' : font.char_start;
        }

        glyph( font, x, y, scale, c, ch );

        const int advance = font.advances ? font.advances[ch - font.char_start] : font.cell_width;
        line_width += advance * scale;
        x += advance * scale;
    }

    if ( line_width > max_width ) max_width = line_width;
    if ( max_width > 0 ) damage( origin_x, origin_y, max_width, line_count * font.cell_height * scale );
}


namespace {
int profile_text_height( int w, int h, PocketOSTextSize size ) {
    const auto t = pocketos::display_tokens( w, h );
    return size == PocketOSTextSize::Small ? t.small_font
        : size == PocketOSTextSize::Big    ? t.large_font
                                           : t.normal_font;
}

int profile_advance( const PocketOSFont& font, uint8_t ch, int height ) {
    const int a = font.advances ? font.advances[ch - font.char_start] : font.cell_width;
    const int scaled = ( a * height + font.cell_height / 2 ) / font.cell_height;
    return scaled > 0 ? scaled : 1;
}

uint8_t profile_char( const PocketOSFont& font, uint8_t ch ) {
    return ch >= font.char_start && ch <= font.char_end
        ? ch
        : ( '?' >= font.char_start && '?' <= font.char_end ? '?' : font.char_start );
}
}


void Graphics::text( int x, int y, PocketOSTextSize size, uint16_t c, const char* t ) {
    text_at_height( x, y, size, profile_text_height( width_, height_, size ), c, t );
}

void Graphics::text_at_height( int x, int y, PocketOSTextSize size, int h, uint16_t c, const char* t ) {
#if defined( POCKETOS_RAITH_LINUX )
    if ( ready() && size == PocketOSTextSize::Big && h >= 64 && h <= pocketos_clock_font::Cache::max_h &&
        pocketos_clock_font::supported( t ) ) {
        static pocketos_clock_font::Cache cache;

        for ( ; *t; ++t ) {
            const int i = pocketos_clock_font::index( *t ), w = pocketos_clock_font::advance( i, h );
            const auto* mask = cache.get( i, h );
            const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask8Bpp, static_cast<uint16_t>( w ),
                static_cast<uint16_t>( h ), static_cast<size_t>( w * h ), mask };
            const PocketOSImage image{ PocketOSImageType::Mask, &surface };

            this->image( image, x, y, 1, c );
            x += w;
        }

        return;
    }
#endif
    const PocketOSTextStyle style = pocket_os_text_style( size );
    if ( h < 1 || !ready() || !t || !style.font || !style.font->atlas ) return;
    preserve();
    const auto& f = *style.font;
    if ( !f.cell_height || !f.cell_width || !f.atlas_columns || !valid_mask( *f.atlas ) ) return;
    const int w = ( f.cell_width * h + f.cell_height - 1 ) / f.cell_height;
    // w follows h, so a glyph is larger than its cell when it is taller.
    const bool enlarged = h > f.cell_height;
    const int origin = x;
#if defined( POCKETOS_RAITH_LINUX ) ||                                                                       \
    ( defined( POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS ) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0 )
    // Keep the canonical system font metrics, but cache the filtered coverage.
    // UI text normally uses only a few physical heights; no per-frame resampling.
#if defined( POCKETOS_RAITH_LINUX )
    static constexpr unsigned cache_slots = 128, cache_edge = 64;
#else
    static constexpr unsigned cache_slots = POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS;
    static constexpr unsigned cache_edge = POCKETOS_GRAPHICS_GLYPH_CACHE_EDGE;
    static_assert( cache_slots <= 128 && cache_edge > 0 && cache_edge <= 64, "bounded filtered glyph cache" );
#endif
    // The keys are small and are searched, so they stay out of external RAM.
    // used is the frame that last drew the glyph. The ink fields bound the
    // part of the coverage that is not empty: the columns from ink_left up
    // to ink_right and the rows from ink_top up to ink_bottom. Only that part
    // is drawn. Both cache tiers have dimensions that fit in a byte.
    struct FilteredGlyph {
        const PocketOSFont* font = nullptr;
        uint32_t used = 0;
        uint8_t height = 0;
        uint8_t character = 0;
        uint8_t ink_left = 0, ink_top = 0, ink_right = 0, ink_bottom = 0;
    };

    static FilteredGlyph glyph_cache[cache_slots];
    static POCKETOS_LARGE_BSS uint8_t glyph_alpha[cache_slots * cache_edge * cache_edge];
#if defined( POCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS ) && POCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS > 0
    // Independent bounded tier for the large telemetry/clock digits on high
    // resolution displays. Keep small UI glyphs hot; only opt in on targets
    // with suitable memory. Coverage, not coloured pixels, is cached.
    static constexpr unsigned large_slots = POCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS;
    static constexpr unsigned large_edge = 128;
    static_assert( large_slots <= 16, "bounded large glyph cache" );
    static FilteredGlyph large_cache[large_slots];
    static POCKETOS_LARGE_BSS uint8_t large_alpha[large_slots * large_edge * large_edge];
#endif
    // Text mostly lies on a single background colour. For an ink on a
    // background, the blend for a coverage value is kept once it has been
    // worked out, so that a partly covered pixel on that background costs a
    // lookup. An entry is the blend with bit 16 set, or 0 while it is not
    // known. Four pairs of ink and background are kept, about what a screen
    // of text has; a fifth takes the place of the one that came first.
    struct KeptBlends {
        uint32_t blend[256];
        uint16_t ink, background;
    };

    static KeptBlends kept_blends[4];
    static unsigned blends_begun = 0;
    // The first partly covered pixel of this call names its background;
    // until then there is none. A pixel on another colour is blended as it
    // comes.
    KeptBlends* blends = nullptr;
    int background = -1;
#endif
    const int bpp = static_cast<int>( f.atlas->format );
    const auto* data = static_cast<const uint8_t*>( f.atlas->data );
    for ( ; *t; ++t ) {
        if ( *t == '\n' ) {
            x = origin;
            y += h;
            continue;
        }
        const uint8_t ch = profile_char( f, static_cast<uint8_t>( *t ) );
        const int i = ch - f.char_start;
        const int sx = ( i % f.atlas_columns ) * f.cell_width, sy = ( i / f.atlas_columns ) * f.cell_height;
        if ( i < f.atlas_columns * f.atlas_rows && sx + f.cell_width <= f.atlas->width &&
            sy + f.cell_height <= f.atlas->height ) {
            // A glyph that fits in a cache slot is drawn from its coverage
            // there; hit says that the slot already holds it.
            uint8_t* coverage = nullptr;
            bool hit = false;
#if defined( POCKETOS_RAITH_LINUX ) ||                                                                       \
    ( defined( POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS ) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0 )
            FilteredGlyph* cached = nullptr;
            FilteredGlyph* entries = glyph_cache;
            unsigned slots = cache_slots, edge = cache_edge;
            uint8_t* masks = glyph_alpha;
#if defined( POCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS ) && POCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS > 0
            if ( w > int( edge ) || h > int( edge ) ) {
                entries = large_cache;
                slots = large_slots;
                edge = large_edge;
                masks = large_alpha;
            }
#endif
            if ( w <= int( edge ) && h <= int( edge ) ) {
                const auto holds = [&]( const FilteredGlyph& glyph ) {
                    return glyph.font == &f && glyph.height == h && glyph.character == ch;
                };
                cached = &entries[( unsigned( ch ) * 37u + unsigned( h ) * 17u + unsigned( f.cell_height ) ) %
                    slots];
                hit = holds( *cached );
                if ( !hit ) {
                    // Another glyph has the usual slot. This one may have
                    // taken a different slot before.
                    for ( unsigned n = 0; n < slots; ++n )
                        if ( holds( entries[n] ) ) {
                            cached = &entries[n];
                            hit = true;
                            break;
                        }
                }
                if ( !hit ) {
                    // A new glyph takes its usual slot, unless the glyph there
                    // was drawn in this frame or the one before. Then it takes
                    // the slot that has been idle for longest, if that slot
                    // was not. Two glyphs of one screen then share a slot only
                    // when every slot is in use.
                    const auto idle = []( const FilteredGlyph& glyph ) {
                        return glyph.font ? frames_begun - glyph.used : UINT32_MAX;
                    };

                    if ( idle( *cached ) < 2 ) {
                        FilteredGlyph* longest = cached;

                        for ( unsigned n = 0; n < slots; ++n )
                            if ( idle( entries[n] ) > idle( *longest ) ) longest = &entries[n];

                        if ( idle( *longest ) >= 2 ) cached = longest;
                    }

                    cached->font = &f;
                    cached->height = static_cast<uint8_t>( h );
                    cached->character = ch;
                }
                cached->used = frames_begun;
                coverage = masks + static_cast<size_t>( cached - entries ) * edge * edge;
            }
#endif
            // The glyph box is clipped once, not per pixel: these are the
            // columns and rows of the glyph that lie in the frame. No sum of
            // a position and a size is formed, so a position far outside
            // the frame cannot overflow.
            const int clip_left = x < 0 ? ( x > -w ? -x : w ) : 0,
                      clip_right = x > width_ - w ? ( x < width_ ? width_ - x : 0 ) : w;
            const int clip_top = y < 0 ? ( y > -h ? -y : h ) : 0,
                      clip_bottom = y > height_ - h ? ( y < height_ ? height_ - y : 0 ) : h;
            if ( !hit && enlarged ) {
                const EnlargedGlyph glyph{
                    data, f.atlas->width, bpp, sx, sy, f.cell_width, f.cell_height, w, h };
                if ( coverage ) {
                    // A new cache entry holds the whole glyph and is drawn below.
                    for ( int dy = 0; dy < h; ++dy ) {
                        uint8_t* line = coverage + dy * w;
                        glyph.row( dy, 0, w,
                            [&]( int dx, unsigned alpha ) { line[dx] = static_cast<uint8_t>( alpha ); } );
                    }
                } else {
                    // Only what holds ink and lies in the frame is drawn.
                    const EnlargedGlyph::Box ink = glyph.ink();
                    const int ink_left = ink.left > clip_left ? ink.left : clip_left,
                              ink_right = ink.right < clip_right ? ink.right : clip_right;
                    const int ink_top = ink.top > clip_top ? ink.top : clip_top,
                              ink_bottom = ink.bottom < clip_bottom ? ink.bottom : clip_bottom;

                    for ( int dy = ink_top; dy < ink_bottom; ++dy ) {
                        uint16_t* row = pixels_ + static_cast<size_t>( y + dy ) * width_;
                        glyph.row( dy, ink_left, ink_right, [&]( int dx, unsigned alpha ) {
                            if ( alpha ) {
                                auto& dst = row[x + dx];
                                dst = alpha == 255
                                    ? c
                                    : pocketos::mix565( dst, c, static_cast<uint8_t>( alpha ) );
                            }
                        } );
                    }
                }
            }
            if ( !hit && !enlarged )
                for ( int dy = 0; dy < h; ++dy )
                    for ( int dx = 0; dx < w; ++dx ) {
                        const int px = x + dx, py = y + dy;
                        uint8_t alpha = 0;
                        const int xx = dx * f.cell_width / w, yy = dy * f.cell_height / h;

                        alpha = mask_alpha( data, f.atlas->width, sx + xx, sy + yy, bpp );

                        // Area-filter coverage when shrinking a glyph atlas. Nearest
                        // sampling drops thin strokes and makes diagonal edges jagged.
                        if ( w < f.cell_width || h < f.cell_height ) {
                            const int x0 = dx * f.cell_width, x1 = ( dx + 1 ) * f.cell_width;
                            const int y0 = dy * f.cell_height, y1 = ( dy + 1 ) * f.cell_height;
                            uint32_t sum = 0;

                            for ( int ay = y0 / h; ay <= ( y1 - 1 ) / h; ++ay ) {
                                const int bottom = ( ay + 1 ) * h, top = ay * h;
                                const int wy = ( y1 < bottom ? y1 : bottom ) - ( y0 > top ? y0 : top );

                                for ( int ax = x0 / w; ax <= ( x1 - 1 ) / w; ++ax ) {
                                    const int right = ( ax + 1 ) * w, left = ax * w;
                                    const int wx = ( x1 < right ? x1 : right ) - ( x0 > left ? x0 : left );

                                    sum += uint32_t( wx * wy ) *
                                        mask_alpha( data, f.atlas->width, sx + ax, sy + ay, bpp );
                                }
                            }

                            const uint32_t area = uint32_t( f.cell_width ) * f.cell_height;
                            alpha = static_cast<uint8_t>( ( sum + area / 2 ) / area );
                        }

                        // A new cache entry is filled here and drawn below.
                        if ( coverage ) {
                            coverage[dy * w + dx] = alpha;
                            continue;
                        }

                        if ( px < 0 || py < 0 || px >= width_ || py >= height_ ) continue;

                        if ( alpha ) {
                            auto& dst = pixels_[static_cast<size_t>( py ) * width_ + px];
                            dst = alpha == 255 ? c : pocketos::mix565( dst, c, alpha );
                        }
                    }
#if defined( POCKETOS_RAITH_LINUX ) ||                                                                       \
    ( defined( POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS ) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0 )
            if ( coverage ) {
                if ( !hit ) {
                    // A new entry: find the columns and rows that hold ink.
                    // An empty glyph has none: left stays past right, and
                    // nothing of it is drawn.
                    int left = w, top = h, right = 0, bottom = 0;

                    for ( int dy = 0; dy < h; ++dy )
                        for ( int dx = 0; dx < w; ++dx ) {
                            if ( !coverage[dy * w + dx] ) continue;
                            if ( dx < left ) left = dx;
                            if ( dx >= right ) right = dx + 1;
                            if ( dy < top ) top = dy;
                            bottom = dy + 1;
                        }

                    cached->ink_left = static_cast<uint8_t>( left );
                    cached->ink_top = static_cast<uint8_t>( top );
                    cached->ink_right = static_cast<uint8_t>( right );
                    cached->ink_bottom = static_cast<uint8_t>( bottom );
                }

                // Only what holds ink and lies in the frame is drawn.
                const int ink_left = cached->ink_left > clip_left ? cached->ink_left : clip_left;
                const int ink_right = cached->ink_right < clip_right ? cached->ink_right : clip_right;
                const int ink_top = cached->ink_top > clip_top ? cached->ink_top : clip_top;
                const int ink_bottom = cached->ink_bottom < clip_bottom ? cached->ink_bottom : clip_bottom;

                for ( int dy = ink_top; dy < ink_bottom; ++dy ) {
                    const uint8_t* line = coverage + dy * w;
                    uint16_t* row = pixels_ + static_cast<size_t>( y + dy ) * width_;

                    for ( int dx = ink_left; dx < ink_right; ++dx ) {
                        const uint8_t alpha = line[dx];
                        if ( !alpha ) continue;

                        auto& dst = row[x + dx];

                        if ( alpha == 255 ) {
                            dst = c;
                            continue;
                        }

                        // On the background of the call a blend is worked
                        // out once and kept.
                        if ( dst == background && blends->blend[alpha] ) {
                            dst = static_cast<uint16_t>( blends->blend[alpha] );
                            continue;
                        }

                        if ( background < 0 ) {
                            // The first partly covered pixel of the call
                            // names its background. The blends kept for
                            // this ink on that colour serve again.
                            background = dst;

                            for ( auto& kept : kept_blends )
                                if ( kept.ink == c && kept.background == dst ) blends = &kept;

                            if ( !blends ) {
                                blends = &kept_blends[blends_begun++ % 4];
                                memset( blends->blend, 0, sizeof blends->blend );
                                blends->ink = c;
                                blends->background = dst;
                            }
                        }

                        const uint16_t blend = pocketos::mix565( dst, c, alpha );
                        if ( dst == background ) blends->blend[alpha] = 0x10000u | blend;
                        dst = blend;
                    }
                }
            }
#endif
            damage( x, y, w, h );
        }
        x += profile_advance( f, ch, h );
    }
}

int Graphics::text_width( const PocketOSFont& font, const char* t, int scale ) const {
    if ( !t ) return 0;
    if ( scale < 1 ) scale = 1;

    int line = 0;
    int maximum = 0;

    for ( ; *t; ++t ) {
        uint8_t ch = static_cast<uint8_t>( *t );

        if ( ch == '\n' ) {
            if ( line > maximum ) maximum = line;
            line = 0;
            continue;
        }

        if ( ch < font.char_start || ch > font.char_end ) {
            ch = ( '?' >= font.char_start && '?' <= font.char_end ) ? '?' : font.char_start;
        }

        const int advance = font.advances ? font.advances[ch - font.char_start] : font.cell_width;
        line += advance * scale;
    }

    return line > maximum ? line : maximum;
}

int Graphics::text_width( const char* t, PocketOSTextSize size ) const {
    return text_width_at_height( t, size, profile_text_height( width_, height_, size ) );
}

int Graphics::text_width_at_height( const char* t, PocketOSTextSize size, int h ) const {
#if defined( POCKETOS_RAITH_LINUX )
    if ( size == PocketOSTextSize::Big && h >= 64 && h <= pocketos_clock_font::Cache::max_h &&
        pocketos_clock_font::supported( t ) )
        return pocketos_clock_font::width( t, h );
#endif
    const PocketOSTextStyle style = pocket_os_text_style( size );
    if ( h < 1 || !style.font || !style.font->cell_height || !t ) return 0;

    const auto& f = *style.font;
    int line = 0, maximum = 0;

    for ( ; *t; ++t ) {
        if ( *t == '\n' ) {
            if ( line > maximum ) maximum = line;
            line = 0;
        } else
            line += profile_advance( f, profile_char( f, static_cast<uint8_t>( *t ) ), h );
    }

    return line > maximum ? line : maximum;
}

int Graphics::text_height( const PocketOSFont& font, int scale ) const {
    return font.cell_height * ( scale < 1 ? 1 : scale );
}

int Graphics::text_height( PocketOSTextSize size ) const {
    const PocketOSTextStyle style = pocket_os_text_style( size );
    return style.font ? profile_text_height( width_, height_, size ) : 0;
}

void Graphics::image( const PocketOSImage& img, int x, int y, int scale, uint16_t mono ) {
    const PocketOSSurface* surface = img.surface;
    if ( !ready() || !surface || !surface->data || scale < 1 ) return;
    if ( x >= width_ || y >= height_ || x + surface->width * scale <= 0 ||
        y + surface->height * scale <= 0 ) {
        return;
    }

    if ( surface->format == PocketOSSurfaceFormat::RGB565 ) {
        if ( img.type != PocketOSImageType::RGB565 ) return;

        const size_t required = static_cast<size_t>( surface->width ) * surface->height * sizeof( uint16_t );
        if ( surface->data_size < required ) return;

        const uint16_t* source = static_cast<const uint16_t*>( surface->data );

        if ( scale == 1 ) {
            if ( x == 0 && y == 0 && surface->width == width_ && surface->height == height_ ) {
                previous_ = nullptr;
                copy_pixels( pixels_, source, required / sizeof( uint16_t ) );
                damage( 0, 0, width_, height_ );
                return;
            }

            preserve();

            const int source_x = x < 0 ? -x : 0;
            const int source_y = y < 0 ? -y : 0;
            const int copy_width = clamp_int( surface->width - source_x, 0, width_ - ( x + source_x ) );
            const int copy_height = clamp_int( surface->height - source_y, 0, height_ - ( y + source_y ) );

            for ( int row = 0; row < copy_height; ++row ) {
                memcpy( pixels_ + static_cast<size_t>( y + source_y + row ) * width_ + x + source_x,
                    source + static_cast<size_t>( source_y + row ) * surface->width + source_x,
                    static_cast<size_t>( copy_width ) * sizeof( uint16_t ) );
            }

            damage( x, y, surface->width, surface->height );
            return;
        }

        preserve();

        for ( int sy = 0; sy < surface->height; ++sy ) {
            for ( int yy = 0; yy < scale; ++yy ) {
                const int py = y + sy * scale + yy;
                if ( py < 0 || py >= height_ ) continue;

                uint16_t* row = pixels_ + static_cast<size_t>( py ) * width_;

                for ( int sx = 0; sx < surface->width; ++sx ) {
                    const uint16_t src = source[static_cast<size_t>( sy ) * surface->width + sx];
                    const int base_x = x + sx * scale;

                    for ( int xx = 0; xx < scale; ++xx ) {
                        const int px = base_x + xx;
                        if ( px < 0 || px >= width_ ) continue;
                        row[px] = src;
                    }
                }
            }
        }

        damage( x, y, surface->width * scale, surface->height * scale );
        return;
    }

    if ( img.type != PocketOSImageType::Mask || !valid_mask( *surface ) ) return;
    preserve();
    blend_mask_region(
        pixels_, width_, height_, *surface, 0, 0, surface->width, surface->height, x, y, scale, mono );
    damage( x, y, surface->width * scale, surface->height * scale );
}

void Graphics::image_scaled( const PocketOSImage& img, int x, int y, int w, int h, uint16_t mono ) {
    const PocketOSSurface* surface = img.surface;

    if ( !ready() || !surface || !surface->data || !surface->width || !surface->height || w <= 0 || h <= 0 )
        return;

    const bool rgb =
        surface->format == PocketOSSurfaceFormat::RGB565 && img.type == PocketOSImageType::RGB565;
    const bool mask = surface->format != PocketOSSurfaceFormat::RGB565 && img.type == PocketOSImageType::Mask;

    if ( ( !rgb && !mask ) || ( mask && !valid_mask( *surface ) ) ) return;
    if ( x >= width_ || y >= height_ || x + w <= 0 || y + h <= 0 ) return;

    const uint16_t* source = rgb ? static_cast<const uint16_t*>( surface->data ) : nullptr;

    if ( rgb &&
        surface->data_size < static_cast<size_t>( surface->width ) * surface->height * sizeof( uint16_t ) ) {
        return;
    }

    if ( rgb && x == 0 && y == 0 && w == width_ && h == height_ )
        previous_ = nullptr;
    else
        preserve();

    const int first_dy = y < 0 ? -y : 0;
    const int last_dy = clamp_int( height_ - y, 0, h );
    const int first_dx = x < 0 ? -x : 0;
    const int last_dx = clamp_int( width_ - x, 0, w );
    const int source_x_step = surface->width / w;
    const int source_x_remainder = surface->width % w;
    const int source_y_step = surface->height / h;
    const int source_y_remainder = surface->height % h;
    int source_y = first_dy * surface->height / h;
    int source_y_error = first_dy * surface->height % h;

    for ( int dy = first_dy; dy < last_dy; ++dy ) {
        const int py = y + dy;
        uint16_t* row = pixels_ + static_cast<size_t>( py ) * width_;
        int source_x = first_dx * surface->width / w;
        int source_x_error = first_dx * surface->width % w;

        for ( int dx = first_dx; dx < last_dx; ++dx ) {
            const int px = x + dx;

            if ( rgb ) {
                row[px] = source[static_cast<size_t>( source_y ) * surface->width + source_x];
            } else {
                const uint8_t alpha = mask_alpha( static_cast<const uint8_t*>( surface->data ),
                    surface->width, source_x, source_y, static_cast<int>( surface->format ) );
                if ( alpha != 0 ) {
                    row[px] = alpha == 255 ? mono : mix565( row[px], mono, alpha );
                }
            }

            source_x += source_x_step;
            source_x_error += source_x_remainder;

            if ( source_x_error >= w ) {
                ++source_x;
                source_x_error -= w;
            }
        }

        source_y += source_y_step;
        source_y_error += source_y_remainder;

        if ( source_y_error >= h ) {
            ++source_y;
            source_y_error -= h;
        }
    }

    damage( x, y, w, h );
}

void Graphics::image_colorkey( const PocketOSImage& img, int x, int y, int w, int h, uint16_t alpha_key,
    bool flip_x, bool flip_y, int rotation_degrees ) {
    const PocketOSSurface* surface = img.surface;
    if ( !ready() || !surface || !surface->data || w <= 0 || h <= 0 ) return;
    if ( img.type != PocketOSImageType::RGB565 || surface->format != PocketOSSurfaceFormat::RGB565 ) return;

    const size_t required = static_cast<size_t>( surface->width ) * surface->height * sizeof( uint16_t );
    if ( surface->data_size < required || x >= width_ || y >= height_ || x + w <= 0 || y + h <= 0 ) return;

    const uint16_t* source = static_cast<const uint16_t*>( surface->data );
    preserve();

    const float angle = -rotation_degrees * 0.0174532925f;
    const float cosine = cosf( angle );
    const float sine = sinf( angle );

    for ( int dy = 0; dy < h; ++dy ) {
        const int py = y + dy;
        if ( py < 0 || py >= height_ ) continue;

        uint16_t* row = pixels_ + static_cast<size_t>( py ) * width_;

        for ( int dx = 0; dx < w; ++dx ) {
            const int px = x + dx;
            if ( px < 0 || px >= width_ ) continue;

            const float centered_x = dx - ( w - 1 ) * 0.5f;
            const float centered_y = dy - ( h - 1 ) * 0.5f;
            const float source_x = cosine * centered_x - sine * centered_y + ( w - 1 ) * 0.5f;
            const float source_y = sine * centered_x + cosine * centered_y + ( h - 1 ) * 0.5f;

            if ( source_x < 0.0f || source_y < 0.0f || source_x >= w || source_y >= h ) continue;

            int sx = static_cast<int>( source_x ) * surface->width / w;
            int sy = static_cast<int>( source_y ) * surface->height / h;

            if ( flip_x ) sx = surface->width - 1 - sx;
            if ( flip_y ) sy = surface->height - 1 - sy;

            const uint16_t sample = source[static_cast<size_t>( sy ) * surface->width + sx];
            if ( sample != alpha_key ) row[px] = sample;
        }
    }

    damage( x, y, w, h );
}

void Graphics::fade_to( uint16_t color, uint8_t amount ) {
    if ( !ready() || amount == 0 ) return;

    if ( amount == 255 ) {
        clear( color );
        return;
    }

    preserve();

    uint16_t* dst = pixels_;
    size_t left = static_cast<size_t>( width_ ) * height_;
    const auto blend = [color, amount]( uint16_t pixel ) {
        return pixel == color ? pixel : mix565( pixel, color, amount );
    };

    // Pixels are taken two at a time, as one word on a four-byte boundary.
    if ( left && ( reinterpret_cast<uintptr_t>( dst ) & 3u ) ) {
        *dst = blend( *dst );
        ++dst;
        --left;
    }

    // Interface frames are mostly flat, and a dithered one repeats two
    // colours. The blend depends on the pixel alone, so one blended pair
    // serves for as long as the pair repeats. A run that the blend leaves as
    // it is, such as the background fading to itself, is only read.
    while ( left >= 2 ) {
        const uint16_t first = dst[0], second = dst[1];
        const uint16_t mixed_first = blend( first );
        const uint16_t mixed_second = second == first ? mixed_first : blend( second );
        const uint32_t pair = pixel_pair( dst );

        if ( left < 4 || pixel_pair( dst + 2 ) != pair ) {
            // A pair on its own.
            dst[0] = mixed_first;
            dst[1] = mixed_second;
            dst += 2;
            left -= 2;
            continue;
        }

        const size_t pairs = 2 + pair_run( dst + 4, left / 2 - 2, pair );

        if ( mixed_first != first || mixed_second != second ) {
            if ( mixed_first == mixed_second ) {
                span_fill( dst, static_cast<int>( 2 * pairs ), mixed_first );
            } else {
                for ( size_t i = 0; i < pairs; ++i ) {
                    dst[2 * i] = mixed_first;
                    dst[2 * i + 1] = mixed_second;
                }
            }
        }

        dst += 2 * pairs;
        left -= 2 * pairs;
    }

    if ( left ) *dst = blend( *dst );
    damage( 0, 0, width_, height_ );
}

} // namespace pocketos
