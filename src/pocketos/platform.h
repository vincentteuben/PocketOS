//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - platform
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>
#include "pocketos/storage_result.h"
#include "pocketos/damage_tiles.h"

struct Resource;
struct PocketOSContractBackends;

constexpr size_t POCKETOS_MAX_BUTTONS = 32;

// ============================================================================
// PocketOS platform ABI
// ============================================================================
// The platform layer owns hardware and memory backing for the framebuffer.
// It does *not* own drawing primitives. Video is deliberately just a blitter:
// PocketOS Core renders RGB565 pixels; the platform moves those pixels to the
// physical display as efficiently as the target allows. IMU values use g for
// acceleration and degrees/second for angular velocity on every platform.
// ============================================================================

enum class PocketOSPixelFormat : uint8_t { None = 0, Mono1 = 1, Gray2 = 2, RGB565 = 16, RGB888 = 24 };

// Ordered text keys, independent of the CONSOLE and navigation queues.
// Printable ASCII uses its character value.
enum PocketOSTextKey : uint16_t {
    TextKeyErase = 256,
    TextKeySubmit,
    TextKeyCancel,
    TextKeyLeft,
    TextKeyRight,
    TextKeyUp,
    TextKeyDown
};

// US boot keyboard fallback for HID/scancode transports. Layout-aware hosts
// should supply their translated printable characters instead.
inline uint16_t pocket_os_hid_text_key( uint16_t usage, bool shift = false ) {
    if ( usage >= 4 && usage <= 29 ) return uint16_t( ( shift ? 'A' : 'a' ) + usage - 4 );
    if ( usage >= 30 && usage <= 39 ) return ( shift ? "!@#$%^&*()" : "1234567890" )[usage - 30];
    if ( usage >= 45 && usage <= 56 ) return ( shift ? "_+{}|~:\"~<>?" : "-=[]\\#;'`,./" )[usage - 45];

    switch ( usage ) {
    case 40:
        return TextKeySubmit;
    case 41:
        return TextKeyCancel;
    case 42:
        return TextKeyErase;
    case 44:
        return ' ';
    case 79:
        return TextKeyRight;
    case 80:
        return TextKeyLeft;
    case 81:
        return TextKeyDown;
    case 82:
        return TextKeyUp;
    default:
        return 0;
    }
}

struct PocketOSPlatformState {
    bool video_ready = false;
    bool touch_ready = false;
    bool buttons_ready = false;
    bool imu_ready = false;
    bool rtc_ready = false;
    bool power_ready = false;
    bool storage_ready = false;
    bool audio_ready = false;
    bool network_ready = false;
    bool serial_ready = false;

    bool touching = false;
    uint16_t touch_x = 0;
    uint16_t touch_y = 0;
    uint32_t button_left_count = 0;
    uint32_t button_right_count = 0;
    uint32_t button_press_count[POCKETOS_MAX_BUTTONS] = {};

    float accel_x = 0.0f;
    float accel_y = 0.0f;
    float accel_z = 1.0f;
    float gyro_x = 0.0f;
    float gyro_y = 0.0f;
    float gyro_z = 0.0f;

    int rtc_hour = 0;
    int rtc_minute = 0;
    int rtc_second = 0;

    bool charging = false;
    bool usb_power = false;
    int battery_mv = 0;
    int battery_percent = 0;
    uint32_t storage_mb = 0;
    float microphone_level = 0.0f;

    bool wifi_scanning = false;
    int wifi_count = 0;
    int wifi_rssi = 0;
    char wifi_ssid[32] = "-";

    // Video telemetry published by the platform blitter.
    uint32_t video_blit_us = 0;
    uint32_t video_bytes_last = 0;
    uint16_t video_regions_last = 0;

    // Transient CONSOLE input produced by the platform during update(). Core
    // consumes and clears these fields once per loop. Text is UTF-8 transport;
    // the current system font renders its supported byte range.
    char console_text[96] = {};
    uint8_t console_text_length = 0;
    uint8_t console_backspace_count = 0;
    uint8_t console_submit_count = 0;
    int8_t console_history_delta = 0;
    bool text_input_focus = false;

    uint32_t cpu_mhz = 0;
    uint8_t cpu_cores = 1;
    float cpu_load_percent = 0.0f;

    // Append-only semantic game/navigation input. Platforms map native
    // controls to axes and monotonic action counters; applications consume
    // them through the INPUT service and never depend on a platform backend.
    float move_x = 0.0f;
    float move_y = 0.0f;
    float look_x = 0.0f;
    float look_y = 0.0f;
    int16_t look_delta_x = 0;
    int16_t look_delta_y = 0;
    uint32_t look_sequence = 0;
    uint32_t jump_count = 0;
    uint32_t primary_count = 0;
    uint32_t secondary_count = 0;
    uint32_t reset_count = 0;
    uint32_t select_count = 0;
    int8_t selected_slot = -1;
    // Ordered transient navigation events, consumed by the shell each loop.
    uint8_t navigation_keys[16] = {};
    uint8_t navigation_count = 0;

    // Optional alarm calendar snapshot (local civil time on hosted targets,
    // UTC on null targets). Zero year means unavailable. The original RTC
    // fields retain the platform clock contract without timezone conversion.
    uint16_t rtc_year = 0;
    uint8_t rtc_month = 0;
    uint8_t rtc_day = 0;
    uint8_t rtc_alarm_hour = 0;
    uint8_t rtc_alarm_minute = 0;
    uint8_t rtc_alarm_second = 0;

    // Report a usable hardware text keyboard, not merely navigation buttons.
    bool hardware_keyboard = false;
    bool field_text_focus = false;
    uint16_t text_keys[32] = {};
    uint8_t text_key_count = 0;
    // Append-only storage telemetry. The historical storage_mb field has
    // target-specific semantics; never use it to infer a fill percentage.
    // Unknown is -1, even when a storage service or removable slot exists.
    int32_t storage_total_mb = -1;
    int32_t storage_free_mb = -1;
    int32_t heap_total_bytes = -1;
    int32_t heap_free_bytes = -1;
    // Native document focus is distinct from a single-line SILK field.
    bool document_text_focus = false;

    bool enqueue_text_key( uint16_t key ) {
        if ( text_key_count >= sizeof( text_keys ) / sizeof( text_keys[0] ) ) return false;
        text_keys[text_key_count++] = key;
        return true;
    }
};

// MiB fits the signed registry value without wrapping very large media.
inline constexpr int32_t pocket_os_storage_mib( uint64_t bytes ) {
    return bytes / 1048576u > 2147483647u ? -1 : int32_t( bytes / 1048576u );
}

// Optional detail for the just-completed synchronous presentation. Each
// bit identifies a measured, non-overlapping phase; absent bits mean unknown.
// A zero with a set bit really was measured (e.g. no rotation or copy).
struct PocketOSPresentProfile {
    enum : uint32_t {
        Rotate = 1u << 0,
        Copy = 1u << 1,
        Cache = 1u << 2,
        Submit = 1u << 3,
        Fence = 1u << 4,
        Diff = 1u << 5,
        Shadow = 1u << 6
    };

    uint32_t valid_mask = 0, rotate_us = 0, copy_us = 0, cache_us = 0, submit_us = 0, fence_us = 0;
    int32_t rotate_path = -1; // 0 none, 1 CPU, 2 PPA, -1 unknown
    uint32_t diff_us = 0, shadow_us = 0;
    int32_t changed_permille = -1, rotated_permille = -1; // fraction of screen, -1 unknown
    bool skipped = false; // measured identical content, no hardware presentation
};

struct PocketOSPlatform {
    void* user = nullptr;
    uint16_t video_width = 368;
    uint16_t video_height = 448;
    PocketOSPixelFormat video_format = PocketOSPixelFormat::RGB565;
    uint8_t button_count = 2;

    // Optional early reservation hook for memory-constrained targets. The
    // dynamic embedded entry point calls this before allocating Core state.
    // Implementations must be idempotent.
    bool ( *reserve_memory )( void* user ) = nullptr;
    bool ( *init )( void* user, PocketOSPlatformState* state ) = nullptr;
    void ( *shutdown )( void* user ) = nullptr;
    void ( *update )( void* user, PocketOSPlatformState* state ) = nullptr;
    uint32_t ( *millis )( void* user ) = nullptr;
    uint32_t ( *micros )( void* user ) = nullptr;
    void ( *delay_ms )( void* user, uint32_t ms ) = nullptr;

    // Core always renders RGB565. The platform converts each blit to the
    // declared native format when the physical display is 1BPP, 2BPP or RGB888.
    // Core queries this again after each blit. Page-flipping targets can return
    // their next writable buffer; single-buffer targets return the same one.
    uint16_t* ( *video_framebuffer )( void* user, size_t* pixel_capacity ) = nullptr;
    void ( *video_blit_rgb565 )(
        void* user, int x, int y, int w, int h, const uint16_t* pixels, int stride_pixels ) = nullptr;
    void ( *video_brightness )( void* user, int percent ) = nullptr;
    void ( *video_orientation )( void* user, int degrees ) = nullptr;

    // Optional auxiliary display used by hosted targets for the kernel CONSOLE.
    // Core renders this framebuffer with the same graphics/font engine as the
    // device display. A platform only allocates and presents the RGB565 pixels.
    uint16_t console_width = 0;
    uint16_t console_height = 0;
    uint16_t* ( *console_framebuffer )( void* user, size_t* pixel_capacity ) = nullptr;
    void ( *console_blit_rgb565 )( void* user, const uint16_t* pixels, int width, int height ) = nullptr;
    void ( *console_write )( void* user, const char* text ) = nullptr;
    void ( *virtual_keyboard )( void* user, bool visible ) = nullptr;

    void ( *audio_tone )( void* user, int hz, int duration_ms ) = nullptr;
    // Starts playback of signed interleaved PCM without blocking Core. The
    // sample storage remains valid for the duration of playback.
    bool ( *audio_play_pcm_s16 )( void* user, const int16_t* samples, size_t frame_count,
        uint32_t sample_rate, uint8_t channels ) = nullptr;
    void ( *audio_volume )( void* user, int percent ) = nullptr;
    void ( *network_scan )( void* user ) = nullptr;
    // Synchronous, bounded REST primitive. Implementations return the HTTP
    // status (or a negative transport error) and always NUL-terminate output.
    int ( *network_http )( void* user, const char* method, const char* url, const char* body, char* output,
        size_t capacity ) = nullptr;
    bool ( *storage_read )(
        void* user, const char* path, void* output, size_t capacity, size_t* size ) = nullptr;
    bool ( *storage_write )( void* user, const char* path, const void* data, size_t size ) = nullptr;
    void ( *serial_write )( void* user, const char* text ) = nullptr;
    void ( *restart )( void* user ) = nullptr;

    // Process-lifecycle hint for hosted targets. Embedded targets leave this
    // null and keep running forever.
    bool ( *should_quit )( void* user ) = nullptr;

    // Optional repeating PCM clip. Starts/replaces immediately; nullptr and
    // zero frames stop the loop source. Pending device frames may drain.
    // Caller owns immutable samples until replacement or stop returns.
    bool ( *audio_loop_pcm_s16 )(
        void* user, const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) = nullptr;
    // Copy a replacement clip for the next loop boundary. Latest request wins.
    // The backend owns the copy; caller may reuse its buffer after return.
    bool ( *audio_queue_loop_pcm_s16 )(
        void* user, const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) = nullptr;

    // Optional extension provider for non-system resource IDs. The kernel
    // resolves built-in resources itself before invoking this callback.
    const Resource* ( *resource_retrieve )( void* user, uint32_t id ) = nullptr;

    // File::Mode/Result wire values; successful handle is a File* converted
    // to void*. On failure the backend returns a null handle. Kept opaque
    // here to avoid collisions with native SDKs that also declare File.
    uint8_t ( *storage_open )( void* user, const char* path, uint8_t mode, void*& handle ) = nullptr;

    // Optional native PCM pull source, 44100 Hz stereo signed PCM16. Callback
    // receives at most 256 frames, must overwrite both channels, never block.
    // nullptr synchronously detaches the source; queued device frames may drain.
    // The adapter must keep at most a bounded block if a write is partial.
    // Source and context remain alive until successful detach.
    bool ( *audio_stream_pcm_s16 )(
        void* user, void ( *render )( void*, int16_t*, size_t ), void* render_user ) = nullptr;

    // Optional explicit mono PCM16 capture. Callback receives borrowed samples
    // and the actual sample rate (constant throughout one recording).
    // Start can fail (device/permission unavailable). Null synchronously
    // stops delivery and releases capture; no callback after detach.
    bool ( *audio_capture_pcm_s16 )( void* user, void ( *receive )( void*, const int16_t*, size_t, uint32_t ),
        void* receive_user ) = nullptr;
    // Optional precise whole-file read, without changing the existing bool API.
    PocketOSStorageReadResult ( *storage_read_checked )(
        void*, const char*, void*, size_t, size_t* ) = nullptr;
    // Page-flipping provider: newly acquired page need not retain the last
    // frame. The submitted page remains readable until the next present.
    bool video_unpreserved_pages = false;
    // Append-only optional callback, queried immediately after blit; false
    // denotes failed presentation. Succeed with an empty mask if phase
    // details are unavailable. Submit may include hardware cache maintenance.
    bool ( *video_present_profile )( void*, PocketOSPresentProfile* ) = nullptr;
    // Exact monotonic microseconds since provider startup. Optional: never
    // manufacture this by widening a wrapping uint32_t callback.
    uint64_t ( *monotonic_micros )( void* user ) = nullptr;
    // Optional refresh-locked frame-start deadline in the micros() domain.
    // rate=0 disables it; begin commits the currently planned attempt.
    // False means Core must use its ordinary software deadline.
    bool ( *video_frame_pacing )(
        void*, uint32_t now, unsigned rate, bool begin, uint32_t* deadline ) = nullptr;
    // Optional conservative per-frame tile hint, borrowed for the immediately
    // following synchronous video_blit_rgb565. Null means use its bounding rect.
    void ( *video_damage_tiles )( void*, const PocketOSDamageTiles* ) = nullptr;
    // Opt-in runtime telemetry. Providers with this hook boot quiet; normal
    // console input/output and explicit serial driver messages still work.
    void ( *diagnostic_enable )( void*, bool ) = nullptr;
    const PocketOSContractBackends* contract_backends = nullptr;

    // Optional safe replacement of an existing scoped file. Return the
    // File::Result wire value, preserving old contents on failure. Do not
    // supply this callback for backends that can only truncate in place.
    uint8_t ( *storage_replace )( void* user, const char* path, const void* data, uint32_t size ) = nullptr;
};

PocketOSPlatform pocket_os_platform_default();
PocketOSPlatform pocket_os_platform_null();

#if defined( POCKET_OS_PLATFORM_GTEST )
struct PocketOSGTestHooks {
    void* user = nullptr;
    uint32_t ( *millis )( void* ) = nullptr;
    uint32_t ( *micros )( void* ) = nullptr;
    void ( *on_update )( void*, PocketOSPlatformState* ) = nullptr;
    void ( *on_blit )( void*, int x, int y, int w, int h, const uint16_t* pixels, int stride ) = nullptr;
    void ( *on_serial )( void*, const char* ) = nullptr;
    void ( *on_tone )( void*, int hz, int duration_ms ) = nullptr;
    bool ( *on_play_pcm_s16 )(
        void*, const int16_t* samples, size_t frame_count, uint32_t sample_rate, uint8_t channels ) = nullptr;
    void ( *on_volume )( void*, int percent ) = nullptr;
    void ( *on_brightness )( void*, int percent ) = nullptr;
    void ( *on_orientation )( void*, int degrees ) = nullptr;
    void ( *on_console_blit )( void*, const uint16_t* pixels, int width, int height ) = nullptr;
    void ( *on_console_write )( void*, const char* ) = nullptr;
    void ( *on_network_scan )( void* ) = nullptr;
    void ( *on_restart )( void* ) = nullptr;
};

void pocket_os_platform_gtest_set_hooks( const PocketOSGTestHooks& hooks );
PocketOSPlatform pocket_os_platform_gtest();
#endif
