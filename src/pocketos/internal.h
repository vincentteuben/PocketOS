//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - internal
//

#pragma once

// Includes
#include "pocketos/settings.h"
#include "pocketos/color.h"
// The active target contributes pocket_os_settings.h through its include path.
// Core code consumes feature flags only; it never names the concrete target.

#define POCKETOS_INTERNAL_ABI 1
#include "pocketos/pocket_os.h"
#undef POCKETOS_INTERNAL_ABI
#include "core/core.h"
#include "pocketos/render_profile.h"
#include "pocketos/frame_pacing.h"
#include "drivers/drivers.h"
#include "services/services.h"

#include <new>

#ifndef POCKETOS_CORE_REGISTRY_CAPACITY
#define POCKETOS_CORE_REGISTRY_CAPACITY 32
#endif
#ifndef POCKETOS_DRIVER_REGISTRY_CAPACITY
#define POCKETOS_DRIVER_REGISTRY_CAPACITY 96
#endif
#ifndef POCKETOS_SERVICE_REGISTRY_CAPACITY
#if POCKET_OS_SERVICE_VIDEO
// Video publishes timing stages with last/mean/peak plus source and workload metadata.
#define POCKETOS_SERVICE_REGISTRY_CAPACITY 320
#else
#define POCKETOS_SERVICE_REGISTRY_CAPACITY 240
#endif
#endif
#ifndef POCKETOS_APP_REGISTRY_CAPACITY
#define POCKETOS_APP_REGISTRY_CAPACITY 80
#endif
#ifndef POCKETOS_CONSOLE_OUTPUT_LINES
#define POCKETOS_CONSOLE_OUTPUT_LINES 96
#endif
#ifndef POCKETOS_CONSOLE_DRAW_OPS
#define POCKETOS_CONSOLE_DRAW_OPS 64
#endif

#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#endif

namespace pocketos {

inline int clamp_int( int v, int lo, int hi ) {
    return v < lo ? lo : ( v > hi ? hi : v );
}

inline float clamp_float( float v, float lo, float hi ) {
    return v < lo ? lo : ( v > hi ? hi : v );
}

inline int str_len( const char* s ) {
    int n = 0;

    while ( s && *s++ ) {
        ++n;
    }

    return n;
}

inline bool str_eq( const char* a, const char* b ) {
    if ( !a ) a = "";
    if ( !b ) b = "";

    while ( *a && *b && *a == *b ) {
        ++a;
        ++b;
    }

    return *a == *b;
}

inline void str_copy( char* d, size_t n, const char* s ) {
    if ( !d || !n ) return;
    if ( !s ) s = "";

    size_t i = 0;

    for ( ; i + 1 < n && s[i]; ++i )
        d[i] = s[i];

    d[i] = 0;
}

inline uint16_t rgb565( uint8_t r, uint8_t g, uint8_t b ) {
    return (uint16_t)( ( ( r & 0xF8u ) << 8 ) | ( ( g & 0xFCu ) << 3 ) | ( b >> 3 ) );
}

// Copy a block of pixels. The ESP32-P4 ROM memmove moves one byte per step
// in either direction; memcpy moves words. Keep memmove for real overlap.
inline void copy_pixels( uint16_t* to, const uint16_t* from, size_t count ) {
    const uintptr_t a = reinterpret_cast<uintptr_t>( to ), b = reinterpret_cast<uintptr_t>( from );
    const size_t bytes = count * sizeof( uint16_t );

    if ( a + bytes <= b || b + bytes <= a )
        memcpy( to, from, bytes );
    else
        memmove( to, from, bytes );
}

inline void make_path( char* out, size_t n, const char* owner, const char* key ) {
    snprintf( out, n, "/%s/%s", owner ? owner : "", key ? key : "" );
}

struct RegistryEntry {
    uint32_t hash = 0;
    char path[64] = {};
    PocketOSValue value = {};
    uint32_t changed_ms = 0;
};

uint32_t registry_hash( const char* text );
bool value_equal( const PocketOSValue& a, const PocketOSValue& b );

template <size_t N> class FixedRegistry {
public:

    bool set( const char* path, const PocketOSValue& value, uint32_t now ) {
        if ( !path || !path[0] ) return reject();

        size_t length = 0;

        while ( length < sizeof( RegistryEntry::path ) && path[length] )
            ++length;

        if ( length == sizeof( RegistryEntry::path ) ) return reject();

        const uint32_t h = registry_hash( path );
        size_t slot = 0;
        const size_t found = find_entry( path, h, slot );

        if ( found != N ) {
            RegistryEntry& e = entries_[found];
            if ( e.value.type != value.type ) return reject();
            if ( value_equal( e.value, value ) ) return true;
            e.value = value;
            e.changed_ms = now;
            return true;
        }

        if ( count_ >= N ) return reject();

        RegistryEntry& e = entries_[count_];
        e.hash = h;
        str_copy( e.path, sizeof( e.path ), path );
        e.value = value;
        e.changed_ms = now;
#if defined( POCKETOS_REGISTRY_HASH_INDEX ) && POCKETOS_REGISTRY_HASH_INDEX
        index_[slot] = static_cast<uint16_t>( count_ + 1 );
#endif
        ++count_;
        return true;
    }

    bool get( const char* path, PocketOSValue& out ) const {
        if ( !path ) return false;

        size_t slot = 0;
        const size_t found = find_entry( path, registry_hash( path ), slot );

        if ( found == N ) return false;
        out = entries_[found].value;
        return true;
    }

    bool get_bool( const char* p, bool fb = false ) const {
        PocketOSValue v;
        if ( !get( p, v ) ) return fb;
        if ( v.type == PocketOSValueType::Bool ) return v.b;
        if ( v.type == PocketOSValueType::Int ) return v.i != 0;
        return fb;
    }

    int get_int( const char* p, int fb = 0 ) const {
        PocketOSValue v;
        if ( !get( p, v ) ) return fb;
        if ( v.type == PocketOSValueType::Int ) return (int)v.i;
        if ( v.type == PocketOSValueType::Bool ) return v.b ? 1 : 0;
        if ( v.type == PocketOSValueType::Float ) return (int)v.f;
        return fb;
    }

    float get_float( const char* p, float fb = 0 ) const {
        PocketOSValue v;
        if ( !get( p, v ) ) return fb;
        if ( v.type == PocketOSValueType::Float ) return v.f;
        if ( v.type == PocketOSValueType::Int ) return (float)v.i;
        return fb;
    }

    const char* get_string( const char* p, const char* fb = "" ) const {
        PocketOSValue v;
        if ( !get( p, v ) || v.type != PocketOSValueType::String ) return fb;

        static char scratch[4][40];
        static uint8_t slot = 0;

        slot = ( slot + 1 ) & 3;
        str_copy( scratch[slot], sizeof( scratch[slot] ), v.s );
        return scratch[slot];
    }

    size_t size() const { return count_; }

    uint32_t rejected_writes() const { return rejected_; }

    const RegistryEntry* nth( size_t n ) const { return n < count_ ? &entries_[n] : nullptr; }

private:

    bool reject() {
        if ( rejected_ < INT32_MAX ) ++rejected_;
        return false;
    }
    // Dense entries retain insertion order and are the canonical values.
    // The optional append-only index holds entry number + 1 (0 = empty).
#if defined( POCKETOS_REGISTRY_HASH_INDEX ) && POCKETOS_REGISTRY_HASH_INDEX
    static_assert( N > 0 && N < 65535, "Registry index requires 16-bit entry IDs" );

    static constexpr size_t index_capacity( size_t n, size_t v = 1 ) {
        return v >= n * 2 ? v : index_capacity( n, v * 2 );
    }

    static constexpr size_t IndexCapacity = index_capacity( N );
    uint16_t index_[IndexCapacity] = {};
#endif
    size_t find_entry( const char* path, uint32_t h, size_t& slot ) const {
#if defined( POCKETOS_REGISTRY_HASH_INDEX ) && POCKETOS_REGISTRY_HASH_INDEX
        slot = h & ( IndexCapacity - 1 );
        // Load factor <= 0.5; an empty slot always exists. Compare the
        // full hash AND path so even identical 32-bit hashes stay distinct.
        while ( index_[slot] ) {
            const size_t i = index_[slot] - 1;
            const RegistryEntry& e = entries_[i];

            if ( e.hash == h && str_eq( e.path, path ) ) return i;
            slot = ( slot + 1 ) & ( IndexCapacity - 1 );
        }
#else
        (void)slot;
        for ( size_t i = 0; i < count_; ++i ) {
            const RegistryEntry& e = entries_[i];
            if ( e.hash == h && str_eq( e.path, path ) ) return i;
        }
#endif
        return N;
    }

    RegistryEntry entries_[N] = {};
    size_t count_ = 0;
    uint32_t rejected_ = 0;
};

struct DamageRect {
    int x = 0, y = 0, w = 0, h = 0;
    bool valid = false;
};

class Graphics {
public:

    Graphics() = default;

    void attach( uint16_t* buffer, size_t capacity, int width, int height );
    // A provider-owned back page may still hold the previous image. Keep the
    // displayed page read-only until a partial draw needs its pixels.
    void attach_next( uint16_t* buffer, size_t capacity );

    bool ready() const { return pixels_ && capacity_ >= (size_t)width_ * height_; }

    int width() const { return width_; }

    int height() const { return height_; }

    const uint16_t* pixels() const { return previous_ ? previous_ : pixels_; }

    uint16_t* pixels() {
        preserve();
        invalidate_retained();
        return pixels_;
    }

    // The provider reads the complete writable page, never modifies it.
    const uint16_t* present_pixels() {
        preserve();
        return pixels_;
    }

    // For a compositor which explicitly promises to replace every pixel.
    uint16_t* overwrite_pixels() {
        previous_ = nullptr;
        invalidate_retained();
        return pixels_;
    }

    int stride() const { return width_; }

    void begin_frame();

    // From cover() to uncover() there is no surface, so every drawing call
    // returns at once. For a layer that an opaque one hides completely in the
    // same frame: it still runs and keeps its state, but writes no pixels
    // that nobody will see. After uncover() the caller must replace every
    // pixel or clear: the page still holds an older image.
    void cover() {
        if ( pixels_ ) {
            covered_ = pixels_;
            pixels_ = nullptr;
        }
    }

    void uncover();

    bool covered() const { return covered_ != nullptr; }

    DamageRect damage() const { return damage_; }
#ifdef POCKETOS_NATIVE_DAMAGE_TILES
    const PocketOSDamageTiles* damage_tiles() const {
        return width_ <= PocketOSDamageTiles::Extent && height_ <= PocketOSDamageTiles::Extent
            ? &damage_tiles_
            : nullptr;
    }
#endif
    // Native RGB565 compositors writing through pixels() must report their clipped bounds.
    void mark_damage( int x, int y, int w, int h ) { damage( x, y, w, h ); }

    void clear( uint16_t c );
    // Move the existing RGB565 frame upward; exposed pixels become background.
    void slide_up( int rows, uint16_t background );
    // Exact, page-local opaque region reuse. The caller must draw that region
    // over a known background and use a key covering all visual inputs.
    // On a miss nothing is modified. On a hit all pixels outside it are cleared.
    bool clear_retaining( int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes );
    // Reuse a region with identical geometry and immutable key prefix.
    // Copies the previous full key out for a caller that can patch the region.
    bool clear_retaining_prefix( int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes,
        size_t prefix, void* previous_key );
    void remember_region( int x, int y, int w, int h, const void* key, size_t bytes );

    uint32_t retained_hits() const {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
        return retained_hits_;
#else
        return 0;
#endif
    }

    void pixel( int x, int y, uint16_t c );
    void line( int x0, int y0, int x1, int y1, uint16_t c );
    void graph_gradient( int x0, int y0, int x1, int y1, int floor, const uint16_t ( &palette )[71] );
    // Replace only pixels whose exact column raster differs. Preconditions:
    // a retained graph over an opaque panel, unique x positions, fully in bounds.
    void update_graph_delta( int left, int right, int bottom, const uint16_t* old_heights,
        const uint16_t* new_heights, int count, uint16_t panel, uint16_t accent,
        const uint16_t ( &palette )[71] );

    uint32_t graph_delta_updates() const {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
        return graph_delta_updates_;
#else
        return 0;
#endif
    }

    uint32_t graph_delta_pixels() const {
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
        return graph_delta_pixels_;
#else
        return 0;
#endif
    }

    void rect( int x, int y, int w, int h, uint16_t c );
    void fill_rect( int x, int y, int w, int h, uint16_t c );
    void round_rect( int x, int y, int w, int h, int r, uint16_t c, bool fill );
    void circle( int cx, int cy, int r, uint16_t c );
    void fill_circle( int cx, int cy, int r, uint16_t c );
    // Opt-in rounded UI primitives; the integer raster methods above remain exact.
    void round_rect_aa( int x, int y, int w, int h, int r, uint16_t c );
    void fill_circle_aa( int cx, int cy, int r, uint16_t c );
    void line_aa( int x0, int y0, int x1, int y1, uint16_t c );
    void ui_round_rect( int x, int y, int w, int h, int r, uint16_t c );
    void ui_fill_circle( int cx, int cy, int r, uint16_t c );
    void ui_line( int x0, int y0, int x1, int y1, uint16_t c );
    void triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c );
    void fill_triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c );
    void text( int x, int y, PocketOSTextSize size, uint16_t c, const char* text );
    void text_at_height( int x, int y, PocketOSTextSize size, int height, uint16_t c, const char* text );
    int text_width_at_height( const char* text, PocketOSTextSize size, int height ) const;
    void text( const PocketOSFont& font, int x, int y, int scale, uint16_t c, const char* text );
    int text_width( const char* text, PocketOSTextSize size ) const;
    int text_width( const PocketOSFont& font, const char* text, int scale ) const;
    int text_height( PocketOSTextSize size = PocketOSTextSize::Normal ) const;
    int text_height( const PocketOSFont& font, int scale = 1 ) const;
    void image( const PocketOSImage& img, int x, int y, int scale, uint16_t mono_color );
    void image_scaled( const PocketOSImage& img, int x, int y, int w, int h, uint16_t mono_color );
    void image_colorkey( const PocketOSImage& img, int x, int y, int w, int h, uint16_t alpha_key,
        bool flip_x = false, bool flip_y = false, int rotation_degrees = 0 );
    void fade_to( uint16_t color, uint8_t amount );

private:

    void preserve() {
        if ( previous_ ) restore_previous();
    }

    void restore_previous();
    void bind_surface( uint16_t*, size_t, int, int );
    void invalidate_retained();
#if defined( POCKETOS_GRAPHICS_RETAINED_REGIONS ) && POCKETOS_GRAPHICS_RETAINED_REGIONS
    static constexpr size_t RetainedKeyBytes = 128;

    struct RetainedRegion {
        uint16_t* page = nullptr;
        DamageRect rect{};
        size_t bytes = 0;
        uint8_t key[RetainedKeyBytes]{};
    };

    RetainedRegion retained_[2]{};
    unsigned next_retained_ = 0;
    uint32_t retained_hits_ = 0, graph_delta_updates_ = 0, graph_delta_pixels_ = 0;
    RetainedRegion* retained_page();
#endif
    void damage( int x, int y, int w, int h );

    void reset_damage() {
        damage_ = {};
#ifdef POCKETOS_NATIVE_DAMAGE_TILES
        damage_tiles_ = {};
#endif
    }

    void full_damage() {
        damage_ = { 0, 0, width_, height_, true };
#ifdef POCKETOS_NATIVE_DAMAGE_TILES
        if ( width_ > 0 && height_ > 0 && width_ <= PocketOSDamageTiles::Extent &&
            height_ <= PocketOSDamageTiles::Extent )
            damage_tiles_.mark( 0, 0, width_, height_ );
#endif
    }

    void glyph( const PocketOSFont& font, int x, int y, int scale, uint16_t c, uint8_t ch );
    static uint8_t mask_sample( const PocketOSSurface& surface, int x, int y );
    uint16_t* pixels_ = nullptr;
    uint16_t* covered_ = nullptr;
    const uint16_t* previous_ = nullptr;
    size_t capacity_ = 0;
    int width_ = 0, height_ = 0;
    DamageRect damage_ = {};
#ifdef POCKETOS_NATIVE_DAMAGE_TILES
    PocketOSDamageTiles damage_tiles_{};
#endif
#if defined( POCKETOS_GRAPHICS_PRESERVED_CLEAR ) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    // Opt-in history for page-flipped framebuffers. It lets clear() restore
    // only regions changed on that particular page's previous use.
    static constexpr int ClearHistoryCount = 3;
    static constexpr int ClearRegionCapacity = 48;

    struct ClearHistory {
        uint16_t* pixels = nullptr;
        int width = 0, height = 0;
        uint16_t background = 0;
        bool background_valid = false;
        bool overflow = false;
        int region_count = 0;
        DamageRect region[ClearRegionCapacity] = {};
    };

    ClearHistory clear_history_[ClearHistoryCount] = {};
    int clear_history_index_ = -1;
    int next_clear_history_ = 0;
#endif
};

enum ThemeSlot : uint8_t {
    ThemeBackgroundLow,
    ThemeBackgroundHigh,
    ThemeStandardLow,
    ThemeStandardHigh,
    ThemeAccentLow,
    ThemeAccentHigh,
    ThemeSlotCount
};

struct Theme {
    uint16_t color[ThemeSlotCount] = {};
};

struct Animation {
    float* property = nullptr;
    float from = 0.0f;
    float to = 0.0f;
    uint32_t starts_ms = 0;
    uint32_t duration_ms = 0;
    bool active = false;
};

enum class LogLevel : uint8_t { Trace, Debug, Info, Warn, Error };

struct LogRecord {
    uint32_t seq = 0, ms = 0;
    LogLevel level = LogLevel::Info;
    char source[9] = {};
    char message[64] = {};
};

enum class ConsoleDrawType : uint8_t {
    Pixel,
    Line,
    Rect,
    FillRect,
    RoundRect,
    FillRoundRect,
    Circle,
    FillCircle,
    Triangle,
    FillTriangle,
    Text,
    Crown,
    Icon,
    Panel,
    Button,
    Progress
};

struct ConsoleDrawOp {
    ConsoleDrawType type = ConsoleDrawType::Pixel;
    int16_t a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
    uint16_t color = 0;
    PocketOSTextSize text_size = PocketOSTextSize::Normal;
    char text[48] = {};
};

} // namespace pocketos


struct PocketOSAbiAppHandle {
    PocketOS* os;
    const char* app_id;
};

struct PocketOSContractFileScope;

struct PocketOS::State {
    PocketOSPlatformState hw = {};
    pocketos_peripheral::Provider peripherals{};
    pocketos::FixedRegistry<POCKETOS_CORE_REGISTRY_CAPACITY> core_registry;
    pocketos::FixedRegistry<POCKETOS_DRIVER_REGISTRY_CAPACITY> driver_registry;
    pocketos::FixedRegistry<POCKETOS_SERVICE_REGISTRY_CAPACITY> service_registry;
    pocketos::FixedRegistry<POCKETOS_APP_REGISTRY_CAPACITY> app_registry;
    int registry_view_start = 0; // compatibility cursor; never stored as telemetry
    bool app_metadata_published = false;
    uint32_t last_hardware_registry_ms = 0;
    uint32_t registry_invalid_writes = 0;
    uint32_t contract_random_state = 1;
    PocketOSContractFileScope* contract_file_scope =
        nullptr; // foreground VM owner (including between invocations)
    pocketos::Graphics graphics;
    pocketos::Graphics console_graphics;

    PocketOSApp* apps = nullptr;
    size_t app_count = 0;
    int current_app = 0;
    pocketos::DriverDescriptor drivers[POCKETOS_DRIVER_CAPACITY] = {};
    size_t driver_count = 0;
    pocketos::ServiceDescriptor services[POCKETOS_SERVICE_CAPACITY] = {};
    size_t service_count = 0;

    bool boot_active = true;
    bool boot_fade_started = false;
    bool boot_sound_played = false;
    uint32_t boot_started_ms = 0;
    float boot_fade = 0.0f;
    bool driver_init_ok[POCKETOS_DRIVER_CAPACITY] = {};
    bool service_init_ok[POCKETOS_SERVICE_CAPACITY] = {};
    pocketos::Animation animation_slots[POCKETOS_ANIMATION_CAPACITY] = {};
    pocketos::Silk silk{ POCKETOS_TITLE_BAR_ON != 0, POCKETOS_SILK_ENABLED != 0 };

#ifdef POCKETOS_DEADLINE_PACING
    pocketos::FramePacing frame_pacing{};
#endif
    bool dirty = true;
    bool loop_running = false, app_switching = false, shutting_down = false;
    uint32_t last_frame_ms = 0, frame_count = 0, fps_epoch_ms = 0;
    float fps = 0;
    uint32_t draw_us = 0, loop_us = 0, last_bridge_ms = 0;
#if defined( POCKETOS_VIDEO_PROFILE_DRAW ) && POCKETOS_VIDEO_PROFILE_DRAW
    uint32_t last_profile_ms = 0;
#endif
    PocketOSCoreMode core_mode = PocketOSCoreMode::SleepyCore;
    bool one_tick_complete = false;
    pocketos::RenderProfiler render_profiler;
    bool video_frame_seen = false, video_attempt_seen = false, video_rate_known = false;
    uint32_t video_last_present_us = 0, video_last_attempt_us = 0;
    float video_frame_ms = 0, video_render_frame_ms = -1.0f, video_render_fps = -1.0f;
    // Counts for the live VIDEO epoch (elapsed >= 1 second); presented
    // remains mirrored in the historical frame_count field for compatibility.
    pocketos::FrameCounts video_pending_counts{}, video_last_counts{};
    uint32_t video_service_epoch_ms = 0;
#ifdef POCKETOS_RAITH_LINUX
    bool host_perf_visible = false;
    float host_cpu_percent = -1.0f;
    uint64_t host_rss_kib = 0;
#endif
#ifdef POCKETOS_DEADLINE_PACING
    int target_fps = 30;
#else
    int target_fps = 50;
#endif
    bool animations = true;
    int audio_volume = 70;
    bool audio_muted = false;
    int display_brightness = 80;
    int display_orientation = POCKETOS_DEFAULT_ORIENTATION;
    int ui_beep_hz = 760;
    bool theme_dark = false;
    pocketos::Theme light = { { pocketos::rgb565( 255, 255, 255 ), pocketos::rgb565( 225, 225, 225 ),
        pocketos::rgb565( 100, 100, 100 ), pocketos::rgb565( 8, 8, 8 ), pocketos::rgb565( 20, 101, 172 ),
        pocketos::rgb565( 43, 148, 235 ) } };
    pocketos::Theme dark = { { pocketos::rgb565( 0, 22, 40 ), pocketos::rgb565( 34, 34, 34 ),
        pocketos::rgb565( 118, 118, 118 ), pocketos::rgb565( 245, 245, 245 ),
        pocketos::rgb565( 20, 101, 172 ), pocketos::rgb565( 43, 148, 235 ) } };
    static constexpr unsigned LOG_CAPACITY = 24;
    pocketos::LogRecord logs[LOG_CAPACITY] = {};
    uint32_t log_write_seq = 0;
    unsigned log_head = 0, log_count = 0, log_serial_pending = 0;
    int log_min_level = 1;
    bool log_serial = true;
    PocketOSIPCMessage ipc[POCKETOS_IPC_MESSAGE_CAPACITY] = {};
    uint32_t ipc_sequence = 0;
    size_t ipc_count = 0;
    static constexpr size_t ABI_APP_CAPACITY = 64;
    PocketOSAbiAppHandle abi_handles[ABI_APP_CAPACITY + 1] = {};
    uint8_t app_private_memory[POCKETOS_MAX_APPS][POCKETOS_PRIVATE_MEMORY_BYTES] = {};
    char service_string_slots[4][40] = {};
    uint8_t service_string_slot = 0;

    // A complete generated `?` listing must fit without evicting Core commands.
    static constexpr size_t CONSOLE_OUTPUT_LINES = POCKETOS_CONSOLE_OUTPUT_LINES;
    static constexpr size_t CONSOLE_LINE_BYTES = POCKETOS_CONSOLE_LINE_BYTES;
    char console_output[CONSOLE_OUTPUT_LINES][CONSOLE_LINE_BYTES] = {};
    size_t console_output_head = 0, console_output_count = 0;
    char console_input[CONSOLE_LINE_BYTES] = {};
    size_t console_input_length = 0;
    char console_history[POCKETOS_CONSOLE_HISTORY_CAPACITY][CONSOLE_LINE_BYTES] = {};
    size_t console_history_count = 0;
    int console_history_cursor = -1;
    bool console_dirty = true, console_canvas_enabled = false, console_canvas_clear = false;
    uint16_t console_canvas_color = 0;
    pocketos::ConsoleDrawOp console_draw_ops[POCKETOS_CONSOLE_DRAW_OPS] = {};
    size_t console_draw_count = 0;
};

static_assert(
    sizeof( PocketOS::State ) <= PocketOS::STATE_STORAGE_BYTES, "PocketOS state storage too small" );

namespace pocketos {
inline PocketOS::State* S( PocketOS* os ) {
    return os->state_;
}

inline const LogRecord* log_at_age( const PocketOS::State& state, unsigned age ) {
    if ( age >= state.log_count || age >= PocketOS::State::LOG_CAPACITY ) return nullptr;
    constexpr unsigned capacity = PocketOS::State::LOG_CAPACITY;
    return &state.logs[( state.log_head + capacity - 1 - age ) % capacity];
}

inline PocketOSPlatform& P( PocketOS* os ) {
    return os->platform_;
}

// GUI implementation.
void gui_page( PocketOS& os, const char* title, const char* subtitle );
void gui_page_header(
    PocketOS& os, const char* title, const char* subtitle, int y_offset = 0, int x_offset = 0 );
void gui_panel( PocketOS& os, int x, int y, int w, int h, int radius, bool elevated );
void gui_button( PocketOS& os, int x, int y, int w, int h, const char* label, bool pressed, bool selected,
    bool touched = false );
void gui_toggle( PocketOS& os, int x, int y, int w, bool on );
void gui_progress( PocketOS& os, int x, int y, int w, float value, uint16_t accent, bool knob );
void gui_metric( PocketOS& os, int x, int y, int w, int h, const char* label, const char* value, int style );
void gui_list_row( PocketOS& os, int x, int y, int w, const char* left, const char* right, bool selected );
void gui_status_chip( PocketOS& os, int x, int y, const char* text, bool good );
void gui_sparkline(
    PocketOS& os, int x, int y, int w, int h, const float* values, int count, uint16_t accent );
void gui_line_graph(
    PocketOS& os, int x, int y, int w, int h, const float* values, int count, uint16_t accent );
bool gui_retain_line_graph(
    PocketOS& os, int x, int y, int w, int h, const float* values, int count, uint16_t accent );
void gui_remember_line_graph(
    PocketOS& os, int x, int y, int w, int h, const float* values, int count, uint16_t accent );
void gui_gauge( PocketOS& os, int cx, int cy, int radius, float value, uint16_t accent );
PocketOSListViewLayout gui_list_begin( PocketOS& os, PocketOSListViewState& state, const char* title,
    const char* subtitle, int count, int row_height );
void gui_list_item( PocketOS& os, const PocketOSListViewLayout& layout, int index, const char* primary,
    const char* secondary, const char* badge, bool warning, const PocketOSListViewState* state = nullptr );
void gui_list_end( PocketOS& os, const PocketOSListViewLayout& layout, const PocketOSListViewState& state );
bool gui_list_event( PocketOS& os, PocketOSListViewState& state, const PocketOSEvent& e, int count );

}
