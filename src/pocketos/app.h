//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - app
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

#include "pocketos/resource.h"
#include "pocketos/peripheral.h"
#include "pocketos/storage_result.h"
#include "pocketos/resource_ids.h"
#include "pocketos/settings.h"
#include "pocketos/version.h"

class PocketOS;
struct Resource;

// Native page compositor offsets from SILK. A negative source means settled.
struct PocketOSPageSlide {
    int source = -1, source_focus = -1, source_x = 0, target_x = 0;

    bool active() const { return source >= 0; }
};

constexpr size_t POCKETOS_POS_MAX_BYTES = 768;
constexpr size_t POCKETOS_MAX_APPS = POCKET_OS_APP_SYSTEM ? 40 : 32;
constexpr size_t POCKETOS_PRIVATE_MEMORY_BYTES = 256;
constexpr size_t POCKETOS_IPC_MESSAGE_CAPACITY = 16;
constexpr size_t POCKETOS_IPC_PAYLOAD_BYTES = 48;
constexpr size_t POCKETOS_ANIMATION_CAPACITY = 12;
constexpr size_t POCKETOS_DRIVER_CAPACITY = 12;
constexpr size_t POCKETOS_SERVICE_CAPACITY = 12;

enum PocketOSCapability : uint32_t {
    PocketOSCapabilityNone = 0,
    PocketOSCapabilityVideo = POCKETOS_CAP_VIDEO,
    PocketOSCapabilityTouch = POCKETOS_CAP_TOUCH,
    PocketOSCapabilityButtons = POCKETOS_CAP_BUTTONS,
    PocketOSCapabilityAudioOut = POCKETOS_CAP_AUDIO_OUT,
    PocketOSCapabilityAudioIn = POCKETOS_CAP_AUDIO_IN,
    PocketOSCapabilityOrientation = POCKETOS_CAP_ORIENTATION,
    PocketOSCapabilityRTC = POCKETOS_CAP_RTC,
    PocketOSCapabilityPower = POCKETOS_CAP_POWER,
    PocketOSCapabilityStorage = POCKETOS_CAP_STORAGE,
    PocketOSCapabilityNetwork = POCKETOS_CAP_NETWORK,
    PocketOSCapabilitySerial = POCKETOS_CAP_SERIAL,
};

struct PocketOSAppManifest {
    const char* display_name = nullptr;
    PocketOSVersion version = POCKETOS_VERSION;
    PocketOSVersion minimum_os_version = POCKETOS_VERSION;
    uint32_t required_capabilities = PocketOSCapabilityNone;
    uint32_t optional_capabilities = PocketOSCapabilityNone;
};

enum class PocketOSAppCompatibility : uint8_t {
    Compatible,
    MissingRequiredCapability,
    MinimumOSVersionTooHigh,
};

constexpr uint32_t pocket_os_target_capabilities() {
    return POCKET_OS_TARGET_CAPABILITIES;
}

constexpr PocketOSAppCompatibility pocket_os_app_compatibility( const PocketOSAppManifest& manifest,
    uint32_t target_capabilities = pocket_os_target_capabilities(),
    PocketOSVersion os_version = POCKETOS_VERSION ) {
    return !pocket_os_version_at_least( os_version, manifest.minimum_os_version )
        ? PocketOSAppCompatibility::MinimumOSVersionTooHigh
        : ( ( manifest.required_capabilities & ~target_capabilities ) != 0
                  ? PocketOSAppCompatibility::MissingRequiredCapability
                  : PocketOSAppCompatibility::Compatible );
}

enum class PocketOSThemeColor : uint8_t {
    Background,
    Surface,
    TextMuted,
    Text,
    Accent,
    AccentBright,
};

enum class PocketOSValueType : uint8_t { Empty, Bool, Int, Float, String };

struct PocketOSValue {
    PocketOSValueType type = PocketOSValueType::Empty;

    union {
        bool b;
        int32_t i;
        float f;
    };

    char s[40] = {};

    static PocketOSValue boolean( bool value );
    static PocketOSValue integer( int32_t value );
    static PocketOSValue real( float value );
    static PocketOSValue string( const char* value );
};

// Copy-only inspection of a registry entry. Layer disambiguates identical
// driver/service paths; no caller receives a pointer into Core storage.
enum class PocketOSRegistryLayer : uint8_t { Core, Drivers, Services, Apps };

struct PocketOSRegistryRow {
    PocketOSRegistryLayer layer = PocketOSRegistryLayer::Core;
    char path[64] = {};
    PocketOSValue value = {};
    uint32_t changed_ms = 0;
};

enum class PocketOSSettingType : uint8_t { Bool, Int, Float };

// Settings are deliberately plain typed metadata over stable app-owned
// storage. PocketGUI can render them and the Core CONSOLE can enumerate/get/set
// them without either subsystem knowing an application's implementation.
struct PocketOSSetting {
    const char* key = nullptr;
    const char* label = nullptr;
    PocketOSSettingType type = PocketOSSettingType::Bool;
    void* storage = nullptr;
    float minimum = 0.0f;
    float maximum = 1.0f;
    float step = 1.0f;
    const char* units = "";
};

enum class PocketOSEventType : uint8_t {
    Tap,
    SwipeLeft,
    SwipeRight,
    SwipeUp,
    SwipeDown,
    DragStart,
    Drag,
    DragEnd,
    KeyLeft,
    KeyRight,
    KeyUp,
    KeyDown,
    KeyActivate,
    KeyNextPage,
    KeyPreviousPage,
    KeyEscape,
    TextInsert,
    TextErase,
    TextSubmit,
    TextCancel,
    Notification // Silk-only synchronous system event, never delivered to an app.
};

struct PocketOSEvent {
    PocketOSEventType type = PocketOSEventType::Tap;
    int16_t x = 0;
    int16_t y = 0;
    int16_t dx = 0;
    int16_t dy = 0;
    uint32_t duration_ms = 0;
    uint32_t character = 0; // TextInsert: printable ASCII in the current font repertoire.
};

struct PocketOSListViewState {
    int selected = 0;
    float scroll = 0.0f;
    float target_scroll = 0.0f;
    int row_height = 56;
    float velocity = 0.0f;
    int last_drag_y = 0;
    bool dragging = false;
};

struct PocketOSListViewLayout {
    int first = 0;
    int last = -1;
    int top = 82;
    int bottom = 432;
    int row_height = 56;
    float scroll = 0.0f;
    int item_count = 0;
};

class PocketOSAppContext;
using PocketOSAppInitFn = void ( * )( PocketOSAppContext& );
using PocketOSAppUpdateFn = void ( * )( PocketOSAppContext& );
using PocketOSAppExitFn = void ( * )( PocketOSAppContext& );
using PocketOSAppEventFn = bool ( * )( PocketOSAppContext&, const PocketOSEvent& );
using PocketOSQuickActionFn = void ( * )( PocketOSAppContext& );
using PocketOSQuickActionValueFn = float ( * )( PocketOSAppContext& );
using PocketOSQuickActionSetFn = void ( * )( PocketOSAppContext&, float );

enum class PocketOSQuickActionKind : uint8_t { Button, Toggle, Slider };

// Quick actions form the same shared control surface: the shell renders every
// compiled app's descriptors, while `app quick` discovers and invokes them
// through the public app catalogue. Callbacks can run while their owning app is
// not focused and before its init callback, so they must not depend on active
// app lifecycle state. Put shared state in a service or initialize it statically.
struct PocketOSQuickAction {
    char id[9] = {};
    const char* description = nullptr;
    PocketOSImage icon = {};
    PocketOSQuickActionFn invoke = nullptr;
    PocketOSQuickActionKind kind = PocketOSQuickActionKind::Button;
    PocketOSQuickActionValueFn value = nullptr;
    PocketOSQuickActionSetFn set_value = nullptr;
    float minimum = 0.0f;
    float maximum = 1.0f;
    float step = 1.0f;
    const char* units = "";
};

struct PocketOSApp {
    char id[12] = {};
    const char* description = nullptr;
    PocketOSImage icon = {};
    PocketOSAppInitFn init = nullptr;
    PocketOSAppUpdateFn update = nullptr;
    PocketOSAppExitFn exit = nullptr;
    PocketOSAppEventFn event = nullptr;
    PocketOSQuickAction* quick_actions = nullptr;
    uint8_t quick_action_count = 0;
    PocketOSSetting* settings = nullptr;
    uint8_t setting_count = 0;
    uint16_t accent = 0;
    bool favourite = false;
    // Full-screen frames opt out of every Silk chrome element while keeping
    // input routing, notifications and transitions available.
    bool fullscreen = false;
    uint16_t permissions = 0;
    PocketOSAppManifest manifest = {};
};

enum class PocketOSCoreMode : uint8_t { OneTick, SleepyCore, NoBrakes };

enum PocketOSPermission : uint16_t {
    PocketOSPermissionNone = 0,
    PocketOSPermissionNetwork = 1u << 0,
    PocketOSPermissionStorageRead = 1u << 1,
    PocketOSPermissionStorageWrite = 1u << 2,
    PocketOSPermissionSharedMemory = 1u << 3,
    PocketOSPermissionPeripherals = 1u << 4
};

struct PocketOSIPCMessage {
    uint32_t sequence = 0;
    char sender[12] = {};
    char target[12] = {};
    char topic[20] = {};
    char payload[POCKETOS_IPC_PAYLOAD_BYTES] = {};
};

// Applications see services + PocketGUI/graphics. They never see drivers or
// the platform ABI directly.
// Scoped, exclusive render work reported by app-owned engine boundaries.
// The core ignores notes outside the measured app-update interval.
enum class PocketOSRenderStage : uint8_t { Rasta, Kehmra, Fenix, ClearCopy };

class PocketOSAppContext {
public:
    PocketOSAppContext( PocketOS* os, const char* app_id );

    bool service_bool( const char* service, const char* key, bool fallback = false ) const;
    int service_int( const char* service, const char* key, int fallback = 0 ) const;
    float service_float( const char* service, const char* key, float fallback = 0.0f ) const;
    // Borrowed per-instance scratch slot; valid until four further successful
    // string reads on the same OS, or OS destruction. Copy for longer use.
    const char* service_string( const char* service, const char* key, const char* fallback = "" ) const;
    void service_set_bool( const char* service, const char* key, bool value );
    void service_set_int( const char* service, const char* key, int value );
    void service_set_float( const char* service, const char* key, float value );
    void service_set_string( const char* service, const char* key, const char* value );

    size_t registry_count() const;
    bool registry_read( size_t index, PocketOSRegistryRow& out ) const;
    bool registry_write( const PocketOSRegistryRow& row, const PocketOSValue& value );
    bool service_read( const char* service, const char* key, PocketOSValue& out ) const;

    uint32_t millis() const;
    uint32_t micros() const;
    // Exact Timer contract values; false when no 64-bit provider is available.
    bool millis64( uint64_t& value ) const;
    bool micros64( uint64_t& value ) const;
    void profile_render( PocketOSRenderStage stage, uint32_t elapsed_us );
    void profile_reset_present_cadence();
    uint16_t width() const;
    uint16_t height() const;
    int text_width( const char* value, PocketOSTextSize size ) const;
    int text_height( PocketOSTextSize size = PocketOSTextSize::Normal ) const;

    // PocketGUI
    void gui_page( const char* title, const char* subtitle = nullptr );
    // Draw the standard page header without clearing the body.
    void gui_page_header( const char* title, const char* subtitle = nullptr );
    // Optional opaque-region retention; providers without a cache return false.
    // Keys are exact byte sequences (up to 128 bytes), including all visual inputs.
    // Call before drawing other content; after a hit draw only outside the region.
    bool reuse_opaque_region( int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes );
    bool reuse_opaque_region_prefix( int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes,
        size_t prefix, void* previous );
    void remember_opaque_region( int x, int y, int w, int h, const void* key, size_t bytes );
    void gui_panel( int x, int y, int w, int h, int radius = 22, bool elevated = false );
    void gui_button(
        int x, int y, int w, int h, const char* label, bool pressed = false, bool selected = false );
    void gui_toggle( int x, int y, int w, bool on );
    void gui_progress( int x, int y, int w, float value, uint16_t accent = 0, bool knob = false );
    void gui_metric( int x, int y, int w, int h, const char* label, const char* value, int style = 0 );
    void gui_list_row(
        int x, int y, int w, const char* left, const char* right = nullptr, bool selected = false );
    void gui_status_chip( int x, int y, const char* text, bool good = true );
    void gui_sparkline( int x, int y, int w, int h, const float* values, int count, uint16_t accent = 0 );
    void gui_line_graph( int x, int y, int w, int h, const float* values, int count, uint16_t accent = 0 );
    // Before drawing the rest of an opaque page, try to retain and patch
    // this graph. Success clears the surrounding page to BG0. On a miss,
    // use gui_page/line_graph normally, then remember the finished graph.
    bool gui_retain_line_graph(
        int x, int y, int w, int h, const float* values, int count, uint16_t accent = 0 );
    void gui_remember_line_graph(
        int x, int y, int w, int h, const float* values, int count, uint16_t accent = 0 );
    void gui_gauge( int cx, int cy, int radius, float value, uint16_t accent = 0 );
    PocketOSListViewLayout gui_list_begin( PocketOSListViewState& state, const char* title,
        const char* subtitle, int item_count, int row_height = 56 );
    void gui_list_item( const PocketOSListViewLayout& layout, int index, const char* primary,
        const char* secondary = nullptr, const char* badge = nullptr, bool warning = false );
    void gui_list_end( const PocketOSListViewLayout& layout, const PocketOSListViewState& state );
    bool gui_list_event( PocketOSListViewState& state, const PocketOSEvent& event, int item_count );

    // Graphics engine. These all render into the Core-owned RGB565 framebuffer.
    void clear( uint16_t color );
    void pixel( int x, int y, uint16_t color );
    void line( int x0, int y0, int x1, int y1, uint16_t color );
    void rect( int x, int y, int w, int h, uint16_t color );
    void fill_rect( int x, int y, int w, int h, int radius, uint16_t color );
    void circle( int x, int y, int radius, uint16_t color );
    void fill_circle( int x, int y, int radius, uint16_t color );
    // Quality rendering for UI geometry; legacy pixel primitives stay unchanged.
    void ui_round_rect( int x, int y, int w, int h, int radius, uint16_t color );
    void ui_fill_circle( int x, int y, int radius, uint16_t color );
    void ui_line( int x0, int y0, int x1, int y1, uint16_t color );
    void triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color );
    void fill_triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color );
    void text( int x, int y, PocketOSTextSize size, uint16_t color, const char* value );
    void text_at_height( int x, int y, PocketOSTextSize size, int height, uint16_t color, const char* value );
    int text_width_at_height( const char* value, PocketOSTextSize size, int height ) const;
    void center_text( const char* value, int y, PocketOSTextSize size, uint16_t color );
    void draw_icon_chip( const PocketOSImage& image, int cx, int cy, int radius, uint16_t circle_color,
        uint16_t icon_color, int icon_size = 32 );
    void draw_image( const PocketOSImage& image, int x, int y, int scale = 1, uint16_t mono_color = 0xFFFF );
    void draw_image_scaled(
        const PocketOSImage& image, int x, int y, int width, int height, uint16_t mono_color = 0xFFFF );
    // True while PULSE hides this app completely. Drawing calls then do
    // nothing by themselves; an app that rasterizes on its own can skip that
    // work. Its time, input, sensors and other state must go on as usual.
    bool hidden() const;
    // Snapshot the complete logical RGB565 layer into caller-owned storage.
    // Exact dimensions and sufficient capacity are required; no pointer escapes.
    bool copy_rgb565_frame( uint16_t w, uint16_t h, uint16_t* out, size_t pixels ) const;
    // Synchronous RGB565 compositor, exact dimensions, no retained pointer.
    // The existing overload clears to black before rendering (letterbox).
    bool draw_rgb565_frame( uint16_t w, uint16_t h, bool ( *render )( void*, uint16_t* ), void* user );
    // Complete-frame renderers can opt out of the redundant clear. They
    // must write every visible pixel on success. A failure clears to black.
    bool draw_rgb565_frame(
        uint16_t w, uint16_t h, bool ( *render )( void*, uint16_t* ), void* user, bool writes_all_pixels );
    void draw_sprite( const PocketOSImage& image, int x, int y, int width, int height,
        uint16_t alpha_key = 0xF81F, bool flip_x = false, bool flip_y = false, int rotation_degrees = 0 );

    uint16_t theme_color( PocketOSThemeColor slot ) const;
    uint16_t rgb565( uint8_t r, uint8_t g, uint8_t b ) const;
    void beep( int hz = -1, int duration_ms = 24 );
    // Nonblocking PCM audition. Caller keeps samples immutable and alive during playback.
    bool play_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels );
    bool loop_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels );
    bool stop_pcm_loop();
    bool queue_pcm_loop( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels );
    // Native built-in app extension; not an external app binary ABI change.
    bool supports_stream_pcm() const;
    bool supports_capture_pcm() const;
    bool capture_pcm( void ( *receive )( void*, const int16_t*, size_t, uint32_t ), void* receive_user );
    bool stream_pcm( void ( *render )( void*, int16_t*, size_t ), void* render_user );
    void alert( const char* title, const char* message, uint32_t duration_ms = 3000, uint16_t accent = 0 );
    void animate( float& property, float target, uint32_t duration_ms, uint32_t delay_ms = 0 );
    // Native launcher transition; SILK owns clock/easing, caller owns page content.
    void begin_page_slide( int from, int to, int source_focus, int direction, int total );
    PocketOSPageSlide page_slide( int destination, int total );
    void cancel_page_slide();
    // HOME/launch icon flight, eased Q10 progress: 0 = empty, 1024 = steady.
    uint32_t home_icon_progress() const;
    bool launch_app( const char* app_id );
    void restart();
    int target_fps() const;
    void set_target_fps( int fps );
    PocketOSCoreMode core_mode() const;
    void set_core_mode( PocketOSCoreMode mode );
    bool animations_enabled() const;
    void set_animations_enabled( bool enabled );
    void invalidate();
    int http_request( const char* method, const char* url, const char* body, char* output, size_t capacity );
    int http_get( const char* url, char* output, size_t capacity );
    // Shared system resources; descriptor/payload remain valid for provider lifetime.
    const Resource* retrieve_resource( uint32_t id ) const;
    // Low-level bridge for pocketos/app_file.h; use the typed helper there.
    uint8_t open_file_handle( const char* path, uint8_t mode, void*& handle );
    pocketos_peripheral::Result peripheral( const pocketos_peripheral::Request& request );
    bool read_file( const char* path, void* output, size_t capacity, size_t& size );
    PocketOSStorageReadResult read_file_checked(
        const char* path, void* output, size_t capacity, size_t& size );
    bool write_file( const char* path, const void* data, size_t size );
    bool publish( const char* target, const char* topic, const char* payload );
    bool read_message( uint32_t after_sequence, PocketOSIPCMessage& message );
    void* private_memory( size_t requested_size = POCKETOS_PRIVATE_MEMORY_BYTES );

    static constexpr size_t private_memory_capacity() { return POCKETOS_PRIVATE_MEMORY_BYTES; }

    // Shared kernel CONSOLE state. The hosted auxiliary window and CONSOLE app use
    // this same bounded history; applications do not parse commands locally.
    bool serial_logging_available() const;
    bool serial_logging_enabled() const;
    bool console_execute( const char* line );
    bool console_execute_script( const char* script );
    bool run_package( const char* package, size_t size );
    void console_write( const char* line );
    size_t console_output_count() const;
    const char* console_output_line( size_t index ) const;
    // Start a system-owned single-line edit. Bounds describe the hardware-keyboard field.
    // TextSubmit/TextCancel arrive via the app event callback; read the draft during TextSubmit.
    bool begin_text_edit(
        int x, int y, int w, int h, const char* initial, const char* placeholder, size_t capacity );
    const char* text_edit_value() const;
    const char* console_input() const;
    void console_clear();

private:
    PocketOS* os_ = nullptr;
    const char* app_id_ = nullptr;
};

PocketOSApp* pocket_os_default_apps( size_t& count );
