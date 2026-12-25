//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - pocket os
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

#include "pocketos/platform.h"
#include "pocketos/app.h"
#include "pocketos/console.h"

class PocketOS {
public:
    explicit PocketOS( PocketOSPlatform platform );
    PocketOS( PocketOSPlatform platform, pocketos_peripheral::Provider peripherals );
    ~PocketOS();

    PocketOS( const PocketOS& ) = delete;

    PocketOS& operator=( const PocketOS& ) = delete;

    bool init();
    void loop();
    // Optional outer platform-loop pacing time measured around its own
    // synchronous delay, attributed to the next render interval.
    void note_idle_us( uint32_t elapsed_us );
    void invalidate();
    void log_info( const char* source, const char* message );

    // The fixed-storage implementation ABI is visible only when internal.h
    // includes this file. Public consumers get an opaque private layout and
    // cannot couple themselves to registries, drivers or shell state.
#if defined( POCKETOS_INTERNAL_ABI )
public:
#else
private:
#endif
    struct State;
#ifndef POCKETOS_STATE_STORAGE_BYTES
#if POCKET_OS_SERVICE_VIDEO
#define POCKETOS_STATE_STORAGE_BYTES 104448
#else
#define POCKETOS_STATE_STORAGE_BYTES 90112
#endif
#endif
    static constexpr size_t STATE_STORAGE_BYTES = POCKETOS_STATE_STORAGE_BYTES;
    alignas( max_align_t ) uint8_t state_storage_[STATE_STORAGE_BYTES] = {};
    State* state_ = nullptr;
    PocketOSPlatform platform_;

#if defined( POCKETOS_INTERNAL_ABI )
public:
#else
private:
#endif
    bool app_service_get( const char* service, const char* key, PocketOSValue& out ) const;
    void app_service_set( const char* service, const char* key, const PocketOSValue& value );
    bool app_service_set_checked( const char* service, const char* key, const PocketOSValue& value );
    uint32_t clock_millis() const;
    uint32_t clock_micros() const;

    uint16_t theme_color( int slot ) const;
    uint16_t rgb565( uint8_t r, uint8_t g, uint8_t b ) const;
    void app_beep( int hz, int duration_ms );
    bool app_play_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels );
    bool app_loop_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels );
    bool app_stop_pcm_loop();
    bool app_queue_pcm_loop( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels );
    bool app_supports_stream_pcm() const;
    bool app_supports_capture_pcm() const;
    bool app_capture_pcm( void ( *receive )( void*, const int16_t*, size_t, uint32_t ), void* receive_user );
    bool app_stream_pcm( void ( *render )( void*, int16_t*, size_t ), void* render_user );
    void app_alert(
        const char* source, const char* title, const char* message, uint32_t duration_ms, uint16_t accent );
    void app_animate( float* property, float target, uint32_t duration_ms, uint32_t delay_ms = 0 );
    bool app_launch( const char* app_id );
    void app_restart();

public:
    void set_target_fps( int fps );
    PocketOSCoreMode core_mode() const;
    void set_core_mode( PocketOSCoreMode mode );
    void set_animations_enabled( bool enabled );
    int target_fps() const;
    bool animations_enabled() const;

#if defined( POCKETOS_INTERNAL_ABI )
public:
#else
private:
#endif
    pocketos_peripheral::Result app_peripheral(
        const char* app_id, const pocketos_peripheral::Request& request );
    int app_http_request( const char* app_id, const char* method, const char* url, const char* body,
        char* output, size_t capacity );
    bool app_storage_resolve( const char* app_id, const char* path, char ( &out )[256] );
    uint8_t app_storage_open( const char* app_id, const char* path, uint8_t mode, void*& handle );
    uint8_t app_storage_replace( const char* app_id, const char* path, const void* data, uint32_t size );
    bool app_storage_read(
        const char* app_id, const char* path, void* output, size_t capacity, size_t* size );
    PocketOSStorageReadResult app_storage_read_checked(
        const char* app_id, const char* path, void* output, size_t capacity, size_t* size );
    bool app_storage_write( const char* app_id, const char* path, const void* data, size_t size );
    PocketOSStorageResult app_storage_write_checked(
        const char* app_id, const char* path, const void* data, size_t size );
    bool app_ipc_publish( const char* app_id, const char* target, const char* topic, const char* payload );
    bool app_ipc_read( const char* app_id, uint32_t after_sequence, PocketOSIPCMessage& message ) const;
    void* app_private_memory( const char* app_id, size_t requested_size );
};
