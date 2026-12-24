//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - rotated scanout
//

#pragma once
// Includes
#include "tab5_logic.h"
#include "pocketos/damage_tiles.h"

namespace tab5 {
// Tile coverage is conservative; the exact comparison path additionally
// verifies RGB565 equality against the last fenced logical shadow.
struct RotationTiles {
    static constexpr int Side = 32, Rows = ( PH + Side - 1 ) / Side;
    uint64_t row[Rows] = {};

    void mark( int x, int y ) { row[y / Side] |= uint64_t( 1 ) << ( x / Side ); }

    bool has( int x, int y ) const { return ( row[y] & ( uint64_t( 1 ) << x ) ) != 0; }

    void merge( const RotationTiles& b ) {
        for ( int y = 0; y < Rows; ++y )
            row[y] |= b.row[y];
    }

    // Bounds are already validated in logical coordinates. A rectangle can
    // be marked in O(tile rows), without touching the actual framebuffer.
    void mark_rect( Rect a ) {
        const int first = a.x / Side, last = ( a.x + a.w - 1 ) / Side;
        const uint64_t bits = ( ( uint64_t( 1 ) << ( last - first + 1 ) ) - 1 ) << first;

        for ( int y = a.y / Side; y <= ( a.y + a.h - 1 ) / Side; ++y )
            row[y] |= bits;
    }

    template <class Visit> void runs( int w, int h, Visit visit ) const {
        const int nx = ( w + Side - 1 ) / Side, ny = ( h + Side - 1 ) / Side;
        for ( int ty = 0; ty < ny; ++ty )
            for ( int tx = 0; tx < nx; ) {
                if ( !has( tx, ty ) ) {
                    ++tx;
                    continue;
                }

                const int start = tx++;

                while ( tx < nx && has( tx, ty ) )
                    ++tx;

                const int x = start * Side, y = ty * Side;
                const int right = tx * Side < w ? tx * Side : w, bottom = y + Side < h ? y + Side : h;

                visit( Rect{ x, y, right - x, bottom - y } );
            }
    }

    // Collapse identical horizontal runs on consecutive rows into one
    // rectangle. PPA setup is per rectangle, not per 32x32 tile.
    template <class Visit> void blocks( int w, int h, Visit visit ) const {
        const int nx = ( w + Side - 1 ) / Side, ny = ( h + Side - 1 ) / Side;
        const auto exact = [&]( int row_index, int first, int end ) {
            if ( row_index < 0 || row_index >= ny ) return false;

            const uint64_t mask = ( ( uint64_t( 1 ) << ( end - first ) ) - 1 ) << first;
            return ( row[row_index] & mask ) == mask && ( first == 0 || !has( first - 1, row_index ) ) &&
                ( end == nx || !has( end, row_index ) );
        };

        for ( int ty = 0; ty < ny; ++ty )
            for ( int tx = 0; tx < nx; ) {
                if ( !has( tx, ty ) ) {
                    ++tx;
                    continue;
                }

                const int first = tx++;

                while ( tx < nx && has( tx, ty ) )
                    ++tx;

                if ( exact( ty - 1, first, tx ) ) continue;

                int end = ty + 1;

                while ( exact( end, first, tx ) )
                    ++end;

                const int x = first * Side, y = ty * Side;
                const int right = tx * Side < w ? tx * Side : w, bottom = end * Side < h ? end * Side : h;

                visit( Rect{ x, y, right - x, bottom - y } );
            }
    }

    unsigned block_count( int w, int h ) const {
        unsigned n = 0;
        blocks( w, h, [&]( Rect ) { ++n; } );
        return n;
    }

    size_t area( int w, int h ) const {
        size_t n = 0;
        runs( w, h, [&]( Rect a ) { n += size_t( a.w ) * a.h; } );
        return n;
    }
};

// Per-orientation elapsed-cost model. All rates are expressed as the
// estimated microseconds of one full logical frame's worth of work. Keep
// initial estimates conservative, then learn from this actual board rather
// than assuming a CPU tile costs the same as a PPA pixel. The submit/fence
// costs are common to either non-skipped scanout path.
struct RotationCosts {
    uint32_t cpu_us = 0, ppa_us = 0, partial_cpu_us = 0, diff_us = 0, shadow_us = 0;
    static constexpr size_t MinRatePixels = Pixels / 128;
    static constexpr uint32_t MaxRateUs = 2000000;

    static uint32_t smooth( uint32_t old, uint32_t sample ) {
        if ( !sample ) return old;
        if ( sample > MaxRateUs ) sample = MaxRateUs;
        return old ? uint32_t( ( uint64_t( old ) * 3 + sample + 2 ) / 4 ) : sample;
    }

    static uint32_t rate( uint32_t old, uint32_t elapsed, size_t pixels ) {
        // Tiny calls are dominated by timer/call overhead; do not amplify
        // those measurements into bogus full-frame projections.
        if ( pixels < MinRatePixels || !elapsed ) return old;

        const uint64_t projected = ( uint64_t( elapsed ) * Pixels + pixels / 2 ) / pixels;
        return smooth( old, projected > MaxRateUs ? MaxRateUs : uint32_t( projected ) );
    }

    void full( PresentPath path, uint32_t elapsed ) {
        if ( path == PresentPath::Accelerated )
            ppa_us = smooth( ppa_us, elapsed );
        else if ( path == PresentPath::Software )
            cpu_us = smooth( cpu_us, elapsed );
    }

    void partial( uint32_t elapsed, size_t pixels ) {
        partial_cpu_us = rate( partial_cpu_us, elapsed, pixels );
    }

    void compare( uint32_t elapsed, size_t pixels ) { diff_us = rate( diff_us, elapsed, pixels ); }

    void shadow( uint32_t elapsed, size_t pixels ) { shadow_us = rate( shadow_us, elapsed, pixels ); }

    bool prefer_ppa( bool available ) const {
        // Until measured, prefer the existing verified PPA path. Avoid
        // switching to CPU over a small/noisy difference in elapsed time.
        return available && ( !cpu_us || !ppa_us || uint64_t( cpu_us ) * 9 >= uint64_t( ppa_us ) * 8 );
    }

    size_t direct_budget( bool ppa_available ) const {
        const uint32_t full_us = prefer_ppa( ppa_available ) ? ppa_us : cpu_us;
        constexpr size_t Cap = Pixels / 4;

        if ( !full_us ) return Cap / 2;

        const uint32_t cpu = partial_cpu_us ? partial_cpu_us : cpu_us ? cpu_us + cpu_us / 4 : full_us * 2u;
        const uint64_t allowed = uint64_t( full_us ) * 7 * Pixels / ( uint64_t( cpu ) * 8 );

        return allowed < Cap ? size_t( allowed ) : Cap;
    }

    size_t budget( size_t compare_pixels, bool ppa_available ) const {
        const uint32_t full_us = prefer_ppa( ppa_available ) ? ppa_us : cpu_us;
        constexpr size_t Cap = Pixels / 4;

        if ( !full_us ) return Cap / 2;

        // The unmeasured starting rates are conservative estimates, not
        // claimed timings: charge comparison/shadow at one quarter of full
        // rotate cost each. Learned rates replace them as data arrives.
        const uint32_t diff = diff_us ? diff_us : full_us / 4;
        const uint32_t shadow = shadow_us ? shadow_us : full_us / 4;
        const uint32_t cpu = partial_cpu_us ? partial_cpu_us : cpu_us ? cpu_us + cpu_us / 4 : full_us * 2u;
        const uint64_t comparison = ( uint64_t( diff ) * compare_pixels + Pixels - 1 ) / Pixels;

        // Require margin versus the full path; budget shadow conservatively
        // for every repaired tile (only current changes are copied for real).
        const uint64_t limit = uint64_t( full_us ) * 7 / 8;

        if ( comparison >= limit ) return 0;

        const uint64_t allowed = ( limit - comparison ) * Pixels / ( uint64_t( cpu ) + shadow );
        return allowed < Cap ? size_t( allowed ) : Cap;
    }
};

enum class RotationWork { Skip, Partial, Full };

struct RotationPlan {
    RotationWork work = RotationWork::Full;
    RotationTiles changed{}, repair{};
    int32_t changed_pixels = -1; // exact only after a complete comparison
    size_t rotated_pixels = Pixels, compared_pixels = 0, shadow_pixels = 0, repair_pixels = Pixels;
    Rect declared{};
    bool rebase = false, dense = false, direct = false, cropped = false;
};

// Both scanout pages can be a generation apart. The current back page needs
// the union of new changes and the changes that only reached the front page
// at the previous fence. Never write the current front page.
class RotatedScanout {
    RotationTiles stale_{};
    bool valid_ = false, front_known_ = false, back_unknown_ = true;
    unsigned cooldown_ = 0;

public:
    static constexpr size_t PartialBudget = Pixels / 4;
    static constexpr unsigned DenseCooldown = 8;

    void reset() { *this = {}; }

    POCKETOS_TAB5_ROTATION_HOT RotationPlan plan( int r, Rect damage, const uint16_t* frame,
        const uint16_t* shadow, bool force, size_t budget = PartialBudget, size_t direct_budget = 0 ) const {
        RotationPlan p{};
        if ( !rotation_ok( r ) || !r || !frame || !shadow || !logical_valid( r, damage ) ) return p;
        p.declared = force ? Rect{ 0, 0, width( r ), height( r ) } : damage;

        if ( force ) {
            p.rebase = budget > 0;
            p.dense = !budget;
            p.shadow_pixels = p.rebase ? Pixels : 0;
            return p;
        }

        const int w = width( r ), h = height( r ), end = damage.x + damage.w;

        // Core damage is a conservative write bound, not a statement that
        // every pixel changed. Trust that bound for inexpensive repairs:
        // no PSRAM comparison, no shadow copy, no speculative equality.
        // On the first sparse frame after a dense frame, a full transform
        // may repair the older page; the next sparse frame can be partial.
        if ( direct_budget ) {
            p.changed.mark_rect( damage );

            if ( p.changed.area( w, h ) <= direct_budget ) {
                p.direct = true;
                p.repair = p.changed;

                if ( !back_unknown_ ) {
                    p.repair.merge( stale_ );

                    const size_t repair_area = p.repair.area( w, h );

                    if ( repair_area <= direct_budget ) {
                        p.work = RotationWork::Partial;
                        p.rotated_pixels = repair_area;
                    }
                }

                return p;
            }

            p.changed = {};
        }

        if ( cooldown_ ) return p;

        // No cost headroom for a comparison of this damage rectangle. Do
        // not sweep or refresh the shadow only to transform the full frame.
        if ( !budget ) {
            p.dense = true;
            return p;
        }

        if ( !valid_ ) {
            p.rebase = true;
            p.shadow_pixels = Pixels;
            return p;
        }

        int32_t changed = 0;
        size_t area = 0;

        // The next page may be one generation stale. Check its true repair
        // cost immediately when a changed tile is discovered rather than
        // wait until the end of a potentially expensive whole-frame scan.
        if ( !back_unknown_ ) p.repair = stale_;

        size_t repair_area = p.repair.area( w, h );

        // First compare contiguous rows; only inspect differing tile spans.
        // Bail out on dense animation before spending a whole frame comparing.
        for ( int y = damage.y; y < damage.y + damage.h; ++y ) {
            const auto* a = frame + size_t( y ) * w;
            const auto* b = shadow + size_t( y ) * w;

            p.compared_pixels += size_t( damage.w );
            if ( memcmp( a + damage.x, b + damage.x, size_t( damage.w ) * 2 ) == 0 ) continue;

            for ( int x = damage.x; x < end; ) {
                const int edge = ( x / RotationTiles::Side + 1 ) * RotationTiles::Side;
                const int right = edge < end ? edge : end;

                if ( memcmp( a + x, b + x, size_t( right - x ) * 2 ) != 0 ) {
                    if ( !p.changed.has( x / RotationTiles::Side, y / RotationTiles::Side ) ) {
                        p.changed.mark( x, y );

                        const int tx = x / RotationTiles::Side * RotationTiles::Side;
                        const int ty = y / RotationTiles::Side * RotationTiles::Side;
                        const size_t tile_area =
                            size_t( w - tx < RotationTiles::Side ? w - tx : RotationTiles::Side ) *
                            size_t( h - ty < RotationTiles::Side ? h - ty : RotationTiles::Side );

                        area += tile_area;

                        if ( !p.repair.has( x / RotationTiles::Side, y / RotationTiles::Side ) ) {
                            p.repair.mark( x, y );
                            repair_area += tile_area;
                        }

                        if ( area > budget || repair_area > budget ) {
                            p.dense = true;
                            return p;
                        }
                    }
                    for ( int i = x; i < right; ++i )
                        if ( a[i] != b[i] ) ++changed;
                }

                x = right;
            }
        }

        p.changed_pixels = changed;

        if ( !changed ) {
            p.work = RotationWork::Skip;
            p.rotated_pixels = 0;
            return p;
        }

        p.shadow_pixels = area;

        if ( !back_unknown_ && repair_area <= budget ) {
            p.work = RotationWork::Partial;
            p.rotated_pixels = repair_area;
        }

        return p;
    }

    // Tile coverage is conservative like declared damage, but preserves
    // separated edits (e.g. counter text and animated square). No full
    // logical comparison or shadow copy is required. A full transform
    // still repairs unknown/over-budget pages and records exact tile
    // coverage for the next page, instead of marking the whole frame stale.
    RotationPlan plan_tiles( int r, Rect damage, const PocketOSDamageTiles* tiles, bool force, size_t budget,
        size_t crop_budget = 0 ) const {
        RotationPlan p{};
        if ( !rotation_ok( r ) || !r || !logical_valid( r, damage ) ) return p;
        p.declared = force ? Rect{ 0, 0, width( r ), height( r ) } : damage;
        p.direct = true;

        const int w = width( r ), h = height( r );

        if ( force || !tiles )
            p.changed.mark_rect( p.declared );
        else {
            // Restrict the hint to valid tile coordinates; if the hint
            // has no tiles, conservatively use the original rectangle.
            const uint64_t mask =
                ( uint64_t( 1 ) << ( ( w + RotationTiles::Side - 1 ) / RotationTiles::Side ) ) - 1;

            for ( int y = 0; y < ( h + RotationTiles::Side - 1 ) / RotationTiles::Side; ++y )
                p.changed.row[y] = tiles->row[y] & mask;

            if ( !p.changed.area( w, h ) ) p.changed.mark_rect( p.declared );
        }

        p.repair = p.changed;

        if ( !force && !back_unknown_ ) {
            p.repair.merge( stale_ );

            const size_t repair_area = p.repair.area( w, h );
            p.repair_pixels = repair_area;

            // Small sparse changes stay on CPU. Larger dense bands use
            // verified ROI hardware rather than triggering a full transform.
            if ( crop_budget && repair_area >= 32768 && repair_area <= crop_budget &&
                p.repair.block_count( w, h ) <= 8 ) {
                p.work = RotationWork::Partial;
                p.rotated_pixels = repair_area;
                p.cropped = true;
            } else if ( repair_area <= budget ) {
                p.work = RotationWork::Partial;
                p.rotated_pixels = repair_area;
            }
        }

        return p;
    }

    // Called only for a valid partial plan and the fenced writable page.
    POCKETOS_TAB5_ROTATION_HOT bool rotate_partial(
        const RotationPlan& p, int r, uint16_t* dst, const uint16_t* frame ) const {
        if ( p.work != RotationWork::Partial || !dst || !frame || !rotation_ok( r ) || !r ) return false;

        bool ok = true;
        const int w = width( r );

        p.repair.runs( w, height( r ), [&]( Rect a ) {
            const size_t off = size_t( a.y ) * w + a.x;
            Rect out{};
            if ( !copy_damage( dst, Pixels, r, a, frame + off, Pixels - off, w, out ) ) ok = false;
        } );
        return ok;
    }

    // Advance the history only after the hardware fence succeeds. During
    // dense animation avoid repeated full-shadow copies; probe again later.
    POCKETOS_TAB5_ROTATION_HOT void commit(
        const RotationPlan& p, int r, const uint16_t* frame, uint16_t* shadow ) {
        if ( p.work == RotationWork::Skip ) return;

        if ( !logical_valid( r, p.declared ) ) {
            reset();
            return;
        }

        // Page history is independent of the optional exact logical shadow.
        // The old front is now the back; it missed this frame's conservative
        // damage (or exactly compared tiles). This remains true during cooldown.
        back_unknown_ = !front_known_;
        front_known_ = true;
        stale_ = {};

        if ( p.direct || p.changed_pixels >= 0 )
            stale_ = p.changed;
        else
            stale_.mark_rect( p.declared );

        if ( p.direct ) {
            valid_ = false;
            cooldown_ = 0;
            return;
        }

        if ( p.dense ) {
            valid_ = false;
            cooldown_ = DenseCooldown;
            return;
        }

        if ( cooldown_ && !p.rebase ) {
            --cooldown_;
            return;
        }

        const int w = width( r ), h = height( r );

        if ( p.rebase ) {
            memcpy( shadow, frame, Pixels * 2 );
            valid_ = true;
            cooldown_ = 0;
            return;
        }

        if ( p.changed_pixels < 0 ) {
            valid_ = false;
            return;
        }

        p.changed.runs( w, h, [&]( Rect a ) {
            for ( int y = a.y; y < a.y + a.h; ++y )
                memcpy( shadow + size_t( y ) * w + a.x, frame + size_t( y ) * w + a.x, size_t( a.w ) * 2 );
        } );
        valid_ = true;
    }
};
}
