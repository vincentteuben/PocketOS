//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - render profile
//

#pragma once
// Includes
#include <stdint.h>
#include "pocketos/platform.h"
#include "pocketos/app.h"

namespace pocketos {

// Top-level stages partition a rendered interval. App and Present child
// stages subdivide their parent, never add them again to the total.
enum class ProfileStage : uint8_t {
    Total,
    Platform,
    Console,
    Driver,
    Service,
    PreDraw,
    App,
    Silk,
    Present,
    Bridge,
    Idle,
    Other,
    Rasta,
    Kehmra,
    Fenix,
    ClearCopy,
    AppOther,
    Rotate,
    Copy,
    Cache,
    Submit,
    DmaWait,
    Diff,
    Shadow,
    PresentOther,
    Count
};

constexpr unsigned profile_stage_count = static_cast<unsigned>( ProfileStage::Count );

constexpr unsigned profile_index( ProfileStage p ) {
    return static_cast<unsigned>( p );
}

inline constexpr const char* profile_names[] = { "total", "platform", "console", "driver", "service",
    "pre_draw", "app", "silk", "present", "bridge", "idle", "other", "rasta", "kehmra", "fenix", "clear_copy",
    "app_other", "rotate", "copy", "cache", "submit", "dma_wait", "diff", "shadow", "present_other" };
static_assert( sizeof( profile_names ) / sizeof( profile_names[0] ) == profile_stage_count, "profile names" );

inline int32_t profile_us( uint32_t value ) {
    return value <= uint32_t( INT32_MAX ) ? int32_t( value ) : -1;
}

// One outcome per actual core render attempt. A legacy blitter without its
// optional outcome callback reports API completion, not a physical DMA fence.
enum class PresentOutcome : uint8_t { Presented, NoDamage, SamePixels, Failed, Count };

constexpr unsigned present_index( PresentOutcome outcome ) {
    return static_cast<unsigned>( outcome );
}

struct FrameCounts {
    uint32_t values[present_index( PresentOutcome::Count )] = {};

    void add( PresentOutcome outcome ) { ++values[present_index( outcome )]; }

    uint32_t get( PresentOutcome outcome ) const { return values[present_index( outcome )]; }

    uint32_t attempts() const { return values[0] + values[1] + values[2] + values[3]; }
};

struct ProfileSample {
    int32_t us[profile_stage_count];
    int32_t rotate_path = -1, changed_permille = -1, rotated_permille = -1;
    bool skipped = false;
    PresentOutcome outcome = PresentOutcome::Failed;

    ProfileSample() {
        for ( auto& x : us )
            x = -1;
    }

    int32_t& operator[]( ProfileStage p ) { return us[profile_index( p )]; }

    int32_t operator[]( ProfileStage p ) const { return us[profile_index( p )]; }

    // Unknown children are not counted. Residual time includes them and
    // instrumentation/adapter overhead; invalid child splits stay unknown.
    void split( ProfileStage parent, ProfileStage first, ProfileStage last, ProfileStage residual,
        bool allow_unknown = false ) {
        uint64_t sum = 0;
        bool known = false;

        for ( unsigned i = profile_index( first ); i <= profile_index( last ); ++i )
            if ( us[i] >= 0 ) {
                sum += uint32_t( us[i] );
                known = true;
            }

        if ( ( *this )[parent] >= 0 && sum <= uint32_t( ( *this )[parent] ) && ( known || allow_unknown ) )
            ( *this )[residual] = ( *this )[parent] - static_cast<int32_t>( sum );
        else {
            for ( unsigned i = profile_index( first ); i <= profile_index( last ); ++i )
                us[i] = -1;
            ( *this )[residual] = -1;
        }
    }

    void present( const PocketOSPresentProfile& p ) {
        if ( p.valid_mask & PocketOSPresentProfile::Rotate )
            ( *this )[ProfileStage::Rotate] = profile_us( p.rotate_us );

        if ( p.valid_mask & PocketOSPresentProfile::Copy )
            ( *this )[ProfileStage::Copy] = profile_us( p.copy_us );

        if ( p.valid_mask & PocketOSPresentProfile::Cache )
            ( *this )[ProfileStage::Cache] = profile_us( p.cache_us );

        if ( p.valid_mask & PocketOSPresentProfile::Submit )
            ( *this )[ProfileStage::Submit] = profile_us( p.submit_us );

        if ( p.valid_mask & PocketOSPresentProfile::Fence )
            ( *this )[ProfileStage::DmaWait] = profile_us( p.fence_us );

        if ( p.valid_mask & PocketOSPresentProfile::Diff )
            ( *this )[ProfileStage::Diff] = profile_us( p.diff_us );

        if ( p.valid_mask & PocketOSPresentProfile::Shadow )
            ( *this )[ProfileStage::Shadow] = profile_us( p.shadow_us );

        if ( p.rotate_path >= 0 && p.rotate_path <= 2 ) rotate_path = p.rotate_path;
        changed_permille = p.changed_permille;
        rotated_permille = p.rotated_permille;
        skipped = p.skipped;
        split(
            ProfileStage::Present, ProfileStage::Rotate, ProfileStage::Shadow, ProfileStage::PresentOther );
    }
};

struct ProfileStat {
    uint64_t sum = 0;
    int32_t last = -1, peak = -1;

    void add( int32_t value ) {
        last = value;
        if ( value >= 0 ) {
            sum += uint32_t( value );
            if ( value > peak ) peak = value;
        }
    }

    // A stage not measured on the latest sample is unavailable, rather than
    // returning an old timing for a different render path.
    int32_t average( uint32_t samples ) const {
        return last >= 0 && samples ? static_cast<int32_t>( sum / samples ) : -1;
    }

    int32_t maximum() const { return last >= 0 ? peak : -1; }
};

// Exact nearest-rank percentiles of the last 128 render attempts for a
// single app/orientation, independent of present path and 1 s stage windows.
struct FrameHistory {
    static constexpr unsigned Capacity = 128;
    int32_t values[Capacity] = {};
    PresentOutcome outcomes[Capacity] = {};
    FrameCounts frames{};
    uint64_t elapsed_us = 0;
    unsigned count = 0, next = 0;

    void add( int32_t value, PresentOutcome outcome = PresentOutcome::Failed ) {
        if ( value < 0 ) return;

        if ( count == Capacity ) {
            elapsed_us -= uint32_t( values[next] );
            --frames.values[present_index( outcomes[next] )];
        } else
            ++count;

        values[next] = value;
        outcomes[next] = outcome;
        elapsed_us += uint32_t( value );
        frames.add( outcome );
        next = ( next + 1 ) % Capacity;
    }

    // Same time denominator for render and present rates, across rotate /
    // skip routes; no actual panel-refresh-rate claim is made.
    float render_fps() const {
        return elapsed_us ? float( count ) * 1000000.0f / float( elapsed_us ) : -1.0f;
    }

    float present_fps() const {
        return elapsed_us
            ? float( frames.get( PresentOutcome::Presented ) ) * 1000000.0f / float( elapsed_us )
            : -1.0f;
    }

    void percentile( int32_t& p95, int32_t& p99 ) const {
        p95 = p99 = -1;
        if ( !count ) return;

        int32_t sorted[Capacity];

        for ( unsigned i = 0; i < count; ++i ) {
            unsigned j = i;

            while ( j && sorted[j - 1] > values[i] ) {
                sorted[j] = sorted[j - 1];
                --j;
            }

            sorted[j] = values[i];
        }

        p95 = sorted[( count * 95 + 99 ) / 100 - 1];
        p99 = sorted[( count * 99 + 99 ) / 100 - 1];
    }
};

// Consecutive successful presents, not render attempts. A bounded 1 ms
// histogram reports conservative nearest-rank upper bounds in 1 ms buckets
// through 50 ms and wider tail buckets thereafter. The final overflow uses
// the actual session maximum. No frame allocations.
struct PresentCadence {
    static constexpr uint32_t tail[] = { 55000, 60000, 65000, 70000, 80000, 90000, 100000, 125000, 150000,
        200000, 300000, 500000, 750000, 1000000, 2000000 };
    static constexpr unsigned TailCount = sizeof( tail ) / sizeof( tail[0] ), BinCount = 51 + TailCount;
    uint32_t bins[BinCount] = {}, count = 0, maximum = 0, over50 = 0, previous = 0, last = 0;
    uint64_t elapsed = 0, variation = 0;
    bool started = false;

    void add( uint32_t now ) {
        if ( !started ) {
            started = true;
            previous = now;
            return;
        }

        const uint32_t interval = now - previous;
        previous = now;
        if ( count == UINT32_MAX ) return;
        if ( count ) variation += interval > last ? interval - last : last - interval;
        ++count;
        elapsed += interval;
        last = interval;
        if ( interval > maximum ) maximum = interval;

        if ( interval > 50000u ) {
            ++over50;

            unsigned i = 0;

            while ( i < TailCount && interval > tail[i] )
                ++i;

            ++bins[50 + i];
        } else
            ++bins[interval ? ( interval - 1 ) / 1000 : 0];
    }

    int32_t percentile( unsigned percent ) const {
        if ( !count ) return -1;

        const uint64_t rank = ( uint64_t( count ) * percent + 99 ) / 100;
        uint64_t seen = 0;

        for ( unsigned i = 0; i < BinCount; ++i ) {
            seen += bins[i];
            if ( seen >= rank ) {
                if ( i < 50 ) return profile_us( ( i + 1 ) * 1000 );
                const uint32_t bound = i == BinCount - 1 ? maximum : tail[i - 50];
                return profile_us( bound < maximum ? bound : maximum );
            }
        }

        return -1;
    }

    int32_t jitter() const { return count > 1 ? profile_us( uint32_t( variation / ( count - 1 ) ) ) : -1; }
};

struct ProfileWindow {
    static constexpr uint32_t WindowMs = 1000;
    const char* app = nullptr; // stable built-in descriptor ID, never allocated
    int orientation = -1, rotate_path = -1;
    uint32_t started_ms = 0, samples = 0, valid_mask = 0, revision = 0;
    ProfileStat stages[profile_stage_count]{};
    FrameHistory history{};
#if POCKET_OS_SERVICE_VIDEO
    PresentCadence cadence{};
#endif
    int32_t changed_permille = -1, rotated_permille = -1;
    bool skipped = false;

    void add( const char* app_id, int rotation, uint32_t now, const ProfileSample& sample, bool reset,
        uint32_t sequence ) {
        uint32_t mask = 0;

        for ( unsigned i = 0; i < profile_stage_count; ++i )
            if ( sample.us[i] >= 0 ) mask |= uint32_t( 1 ) << i;

        const bool identity_changed = reset || app != app_id || orientation != rotation;

        if ( identity_changed ) {
            history = {};
#if POCKET_OS_SERVICE_VIDEO
            cadence = {};
#endif
        }

        if ( identity_changed || rotate_path != sample.rotate_path || valid_mask != mask ||
            now - started_ms >= WindowMs ) {
            for ( auto& stage : stages )
                stage = {};

            samples = 0;
            app = app_id;
            orientation = rotation;
            started_ms = now;
            valid_mask = mask;
        }

        history.add( sample[ProfileStage::Total], sample.outcome );
        changed_permille = sample.changed_permille;
        rotated_permille = sample.rotated_permille;
        skipped = sample.skipped;
        rotate_path = sample.rotate_path;
        revision = sequence;
        ++samples;

        for ( unsigned i = 0; i < profile_stage_count; ++i )
            stages[i].add( sample.us[i] );
    }
};

struct RenderProfiler {
    // Live selects whichever bucket was rendered most recently. Other apps
    // are not overwritten on the way through HOME and into System.
    enum Slot : unsigned { SystemOrBoot, LastApp, Launcher, Slots };

    ProfileWindow windows[Slots]{};
    unsigned active = SystemOrBoot;
    bool started = false, recording_app = false;
    uint32_t interval_start = 0, present_end_us = 0;
    bool reset_cadence = false;
    ProfileSample pending{}, app_notes{};
    PocketOSPresentProfile present{};
    PresentOutcome outcome = PresentOutcome::Failed;
    uint32_t published_ms = 0, published_revision = 0, sequence = 0;
    int published_mode = -1;

    void begin( uint32_t now ) {
        if ( !started ) {
            started = true;
            interval_start = now;
        }
    }

    void accumulate( ProfileStage stage, uint32_t elapsed ) {
        auto& current = pending[stage];
        const uint64_t sum = uint64_t( current < 0 ? 0 : current ) + elapsed;
        current = sum <= uint32_t( INT32_MAX ) ? static_cast<int32_t>( sum ) : -1;
    }

    void begin_app() {
        app_notes = {};
        recording_app = true;
    }

    void note( PocketOSRenderStage stage, uint32_t elapsed ) {
        if ( !recording_app ) return;
        if ( static_cast<unsigned>( stage ) > static_cast<unsigned>( PocketOSRenderStage::ClearCopy ) )
            return;

        auto& value = app_notes[static_cast<ProfileStage>(
            profile_index( ProfileStage::Rasta ) + static_cast<unsigned>( stage ) )];
        uint64_t sum = uint64_t( value < 0 ? 0 : value ) + elapsed;

        value = sum <= uint32_t( INT32_MAX ) ? static_cast<int32_t>( sum ) : -1;
    }

    void complete( unsigned slot, const char* app, int orientation, uint32_t now_ms, uint32_t end_us ) {
        recording_app = false;
        pending[ProfileStage::Total] = profile_us( end_us - interval_start );

        // Idle is the timed pacing delay requested by Core, not all OS/RTOS
        // idle. Zero here means no such call in this frame interval.
        if ( pending[ProfileStage::Bridge] < 0 ) pending[ProfileStage::Bridge] = 0;
        if ( pending[ProfileStage::Idle] < 0 ) pending[ProfileStage::Idle] = 0;

        // Other is the remaining untimed scheduler/wait/bookkeeping residual.
        pending.split( ProfileStage::Total, ProfileStage::Platform, ProfileStage::Idle, ProfileStage::Other );

        for ( unsigned i = profile_index( ProfileStage::Rasta );
              i <= profile_index( ProfileStage::ClearCopy ); ++i )
            pending.us[i] = app_notes.us[i];

        pending.split(
            ProfileStage::App, ProfileStage::Rasta, ProfileStage::ClearCopy, ProfileStage::AppOther, true );
        pending.present( present );
        pending.outcome = outcome;
        pending.skipped = outcome == PresentOutcome::NoDamage || outcome == PresentOutcome::SamePixels;
        windows[slot].add( app, orientation, now_ms, pending, active != slot, ++sequence );
#if POCKET_OS_SERVICE_VIDEO
        auto& cadence = windows[slot].cadence;
        if ( reset_cadence ) {
            cadence = {};
            reset_cadence = false;
        }
        if ( outcome == PresentOutcome::Presented ) cadence.add( present_end_us );
#endif
        active = slot;
        interval_start = end_us;
        pending = {};
    }

    const ProfileWindow& selected( int mode ) const {
        return windows[mode == 1 ? LastApp : mode == 2 ? Launcher : active];
    }
};

} // namespace pocketos
