//
//  ####   ###  ##### ##### #   # #   # #   # #     #
//  #   # #   #   #     #   #   # ##  # #   # #     #
//  ####  #####   #     #   ##### # # # #   # #     #
//  #  #  #   #   #     #   #   # #  ## #   # #     #
//  #   # #   # #####   #   #   # #   #  ###  ##### #####
//
//  PocketOS - raith null - main
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/contract_backends.h"
#ifndef POCKETOS_RAITH_LINUX
#include "runtime/vm_instance.h"
#include "abi/contract_operations.h"
#include "../../../tests/pvm_contract_example_data.h"
#endif
#include "pocketos/managed_resources.h"
#include "pocketos/app_file.h"
#include "audio_fill.h"
#if POCKET_OS_APP_ALARM
#include "apps/alarm/model.h"
#include "pocketos/toggle_model.h"
#include "pocketos/display_profile.h"
#endif
#ifdef POCKETOS_RAITH_LINUX
#include "raith_linux.h"
#include <filesystem>
#include <ctime>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <unistd.h>
#include <zlib.h>
#endif
#include "host_png.h"
#else
#include "raith_null.h"
#endif
#ifdef _WIN32
#include "target/windows/adapter.h"
#else
#include "target/posix/bootloader.h"
#endif
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <exception>
#include <new>
#include <memory>
#include <vector>

#ifdef POCKETOS_RAITH_LINUX
using raith::linux_target::Computer;
#else
using raith::null_target::Computer;
#endif
namespace {
#ifdef POCKETOS_RAITH_LINUX
constexpr int W = RAITH_HOST_WIDTH, H = RAITH_HOST_HEIGHT;
#else
constexpr int W = 800, H = 480;
#endif
constexpr int32_t MAGIC = 0x1337;
using FileResult = Filesystem::Result;

constexpr pocketos::ManagedResources::Entry external_resources[] = {
    { static_cast<uint32_t>( PocketOSResourceId::ExternalTexture ), Resource::Type::Texture, nullptr,
        "resources/texture.p565" },
    { static_cast<uint32_t>( PocketOSResourceId::ExternalBinary ), Resource::Type::Binary, nullptr,
        "resources/data.bin" } };

#ifdef POCKETOS_RAITH_LINUX
// Offline maintenance uses the real RAITH image implementation, not a second
// disk codec. Never start the VM or touch ATUM boot storage in this path.
int resource_command( bool importing, const char* kind, const char* input ) {
    constexpr uint32_t limit = 64u * 1024u;
    const bool texture = std::strcmp( kind, "texture" ) == 0;

    if ( !texture && std::strcmp( kind, "binary" ) != 0 ) {
        std::fputs( "Resource kind must be texture or binary\n", stderr );
        return 2;
    }

    const auto& entry = external_resources[texture ? 0 : 1];
    const auto& other = external_resources[texture ? 1 : 0];

    try {
        if ( !importing ) {
            raith::linux_target::ImageFilesystem disk( "pocketos-files.rfs" );
            pocketos::ManagedResources manager( disk, external_resources, 2, limit );
            const auto* asset = manager.retrieve( entry.id );

            if ( !asset ) return 3;

            if ( texture ) {
                const auto* image = static_cast<const PocketOSImage*>( asset->data );
                std::printf( "RESOURCE texture %u x %u | %zu bytes\n", unsigned( image->surface->width ),
                    unsigned( image->surface->height ), image->surface->data_size );
            } else
                std::printf( "RESOURCE binary | %u bytes\n", unsigned( asset->size ) );

            return 0;
        }

        // Read a bounded host file, validate with the same production loader,
        // and only then open the persistent guest disk for modification.
        std::ifstream source( input, std::ios::binary | std::ios::ate );
        const auto length = source.tellg();
        const auto maximum = static_cast<std::streamoff>( limit + ( texture ? 8u : 0u ) );

        if ( !source || length < 0 || length > maximum ) return 3;

        const auto bytes = static_cast<uint32_t>( length );
        std::vector<uint8_t> data( bytes );

        if ( !source.seekg( 0 ) ||
            ( bytes && !source.read( reinterpret_cast<char*>( data.data() ), bytes ) ) ||
            source.peek() != std::char_traits<char>::eof() || source.bad() )
            return 3;

        raith::null_target::NullFilesystem staging;
        if ( staging.create( entry.path, data.data(), bytes ) != FileResult::Ok ) return 3;

        pocketos::ManagedResources validator( staging, &entry, 1, limit );
        if ( !validator.retrieve( entry.id ) ) return 3;

        raith::linux_target::ImageFilesystem disk( "pocketos-files.rfs" );
        uint32_t other_size = 0;
        const auto existing = disk.get_size( other.path, other_size );

        if ( existing != FileResult::Ok && existing != FileResult::NotFound ) return 4;

        // A P565 header is not part of the decoded pixel budget.
        const auto charge = texture ? bytes - 8u : bytes;
        const auto other_charge = ( !texture && other_size >= 8u ) ? other_size - 8u : other_size;

        if ( other_charge > limit || charge > limit - other_charge ) return 3;

        auto result = disk.update( entry.path, data.data(), bytes );
        if ( result == FileResult::NotFound ) result = disk.create( entry.path, data.data(), bytes );
        if ( result != FileResult::Ok ) return 4;
        std::printf( "RESOURCE imported %s | %u bytes\n", kind, unsigned( bytes ) );
        return 0;
    } catch ( const std::exception& e ) {
        std::fprintf( stderr, "Resource maintenance failed: %s\n", e.what() );
        return 4;
    }
}
#endif

struct Adapter {
    Computer& vm;
#ifndef POCKETOS_RAITH_LINUX
    PocketOSContractBackends contracts{};
    // Independent VM byte stream and input queues; never feed kernel commands.
    raith::null_target::NullConsole contract_console;
    raith::null_target::NullKeyboard contract_keyboard;
    raith::null_target::NullMicrophone contract_microphone;
#endif
    pocketos::ManagedResources resources;
    std::array<uint16_t, W * H> native{};
    unsigned presents = 0;
    int orientation = 90;
#ifdef POCKETOS_RAITH_LINUX
    SDL_AudioStream* microphone_capture = nullptr;
    void ( *capture_receive )( void*, const int16_t*, size_t, uint32_t ) = nullptr;
    void* capture_user = nullptr;
    bool escape_pending = false;
    bool defer_frame_sleep = false;
    uint64_t frame_sleep_until = 0;
    uint16_t function_pending = 0;
    int console_return = 0;
    int requested_volume = 70;
    bool host_muted = false;
    uint64_t perf_sample_us = 0;
    uint64_t perf_sample_cpu = 0;
    unsigned screenshot_seq = 0;
#endif
    uint64_t audio_frames = 0, audio_anchor = 0;
    pocketos::PcmEdgeRamp pcm_edge;
    int16_t last_pcm_left = 0, last_pcm_right = 0;
    const int16_t* pcm = nullptr;
    uint64_t pcm_count = 0, pcm_cursor = 0;
    uint32_t pcm_rate = 0;
    uint8_t pcm_channels = 0;
    bool pcm_loop = false;
    // Bounded, adapter-owned replacement clips; no allocation in audio pump.
    static constexpr size_t queue_capacity = 128000;
    std::array<int16_t, queue_capacity> loop_clips[2]{};
    unsigned loop_clip_index = 0;
    size_t pending_frames = 0;
    void ( *stream_render )( void*, int16_t*, size_t ) = nullptr;
    void* stream_user = nullptr;
    std::array<int16_t, 512> stream_block{};
    size_t stream_offset = 0, stream_count = 0;
    uint64_t stream_frames = 0;
    unsigned tone_hz = 0;
    uint64_t tone_left = 0, tone_phase = 0;

    explicit Adapter( Computer& machine )
        : vm( machine ), resources( vm.filesystem, external_resources, 2, 64u * 1024u ) {}
};

Adapter& a( void* p ) {
    return *static_cast<Adapter*>( p );
}

void audio_update( Adapter& t ) {
    auto& vm = t.vm;
#ifdef POCKETOS_RAITH_LINUX
    // Prime the device on the first update after Play, then refill only
    // available queue space. A time-only budget starts at zero and loses
    // fractional/late frames; a full bounded queue absorbs host jitter.
    if ( !t.stream_render && !t.tone_left && ( !t.pcm || t.pcm_cursor / Audio::SAMPLE_RATE >= t.pcm_count ) )
        return;
    const uint32_t count = pocketos::desktop_audio_fill( vm.audio.available() );
    if ( !count ) return;
#else
    const uint64_t now = vm.timer.micros();
    const uint64_t due = ( now - t.audio_anchor ) * Audio::SAMPLE_RATE / 1000000;
    if ( !due ) return;
    const uint32_t count = static_cast<uint32_t>( std::min<uint64_t>( due, 4096 ) );
    t.audio_anchor = now;
    // The deterministic NULL sink consumes previous frames.
    vm.audio.clear();
#endif
    if ( t.stream_render ) {
        // Respect partial writes without rendering a replacement for frames
        // the sink has not yet accepted. Never retain whole songs.
        size_t remaining = count;

        while ( remaining ) {
            if ( t.stream_offset == t.stream_count ) {
                t.stream_count = std::min<size_t>( remaining, 256 );
                t.stream_offset = 0;
                t.stream_render( t.stream_user, t.stream_block.data(), t.stream_count );
                t.stream_frames += t.stream_count;
            }

            const size_t want = std::min( remaining, t.stream_count - t.stream_offset );
            const size_t wrote = vm.audio.write( t.stream_block.data() + 2 * t.stream_offset, want );

            t.stream_offset += wrote;
            t.audio_frames += wrote;
            remaining -= wrote;
            if ( wrote < want ) break;
        }

        return;
    }

    std::array<int16_t, 8192> block{};
    uint32_t generated = 0;

    for ( uint32_t i = 0; i < count; ++i ) {
        if ( t.pcm && t.pcm_cursor / Audio::SAMPLE_RATE < t.pcm_count ) {
            const auto idx = ( t.pcm_cursor / Audio::SAMPLE_RATE ) * t.pcm_channels;
            block[2 * i] = t.pcm[idx];
            block[2 * i + 1] = t.pcm[idx + ( t.pcm_channels == 2 )];
            t.pcm_edge.apply( block[2 * i], block[2 * i + 1] );
            t.pcm_cursor += t.pcm_rate;

            if ( t.pcm_loop && t.pcm_cursor >= t.pcm_count * Audio::SAMPLE_RATE ) {
                t.pcm_cursor %= t.pcm_count * Audio::SAMPLE_RATE;
                if ( t.pending_frames ) {
                    t.loop_clip_index = 1 - t.loop_clip_index;
                    t.pcm = t.loop_clips[t.loop_clip_index].data();
                    t.pcm_count = t.pending_frames;
                    t.pending_frames = 0;
                    t.pcm_cursor %= t.pcm_count * Audio::SAMPLE_RATE;
                }
            }

            generated = i + 1;
        } else if ( t.tone_left ) {
            const int16_t sample =
                ( t.tone_phase % Audio::SAMPLE_RATE < Audio::SAMPLE_RATE / 2 ) ? 2000 : -2000;
            block[2 * i] = block[2 * i + 1] = sample;
            t.tone_phase += t.tone_hz;
            --t.tone_left;
            generated = i + 1;
        }
    }

    const uint32_t written = vm.audio.write( block.data(), generated );
    t.audio_frames += written;

    if ( written ) {
        t.last_pcm_left = block[2 * ( written - 1 )];
        t.last_pcm_right = block[2 * ( written - 1 ) + 1];
    }
}

void update( void* p, PocketOSPlatformState* s ) {
    auto& t = a( p );
    auto& vm = t.vm;

    audio_update( t );
    s->video_ready = s->touch_ready = s->buttons_ready = s->audio_ready = s->storage_ready = s->serial_ready =
        true;
#ifdef POCKETOS_RAITH_LINUX
    s->network_ready = false;
    s->audio_ready = vm.audio.ready();
#else
    s->network_ready = true;
#endif
    Touch::Contact contact{};
    s->touching = vm.touch.get( &contact, 1 ) == 1;

    if ( s->touching ) {
        int x = contact.x, y = contact.y;
#ifdef POCKETOS_RAITH_LINUX
        // Inverse of the physical RGB565 rotation performed by blit().
        if ( t.orientation == 0 ) {
            x = contact.y;
            y = W - 1 - contact.x;
        }
        if ( t.orientation == 180 ) {
            x = H - 1 - contact.y;
            y = contact.x;
        }
        if ( t.orientation == 270 ) {
            x = W - 1 - contact.x;
            y = H - 1 - contact.y;
        }
#endif
        s->touch_x = static_cast<uint16_t>( std::clamp( x, 0, ( t.orientation % 180 ? W : H ) - 1 ) );
        s->touch_y = static_cast<uint16_t>( std::clamp( y, 0, ( t.orientation % 180 ? H : W ) - 1 ) );
    }
#ifdef POCKETOS_RAITH_LINUX
    s->hardware_keyboard = SDL_HasKeyboard();
#endif
    Keyboard::Event key{};

    while ( vm.keyboard.read( key ) ) {
        if ( !key.pressed ) continue;

#ifdef POCKETOS_RAITH_LINUX
        // Explicit HOME, PULSE and theme shortcuts must work in Text.
        if ( s->document_text_focus && key.key >= 59 && key.key <= 61 ) {
            t.function_pending |= static_cast<uint16_t>( 1u << ( key.key - 58 ) );
            continue;
        }
#endif
        if ( s->field_text_focus ) {
            const auto code =
                pocket_os_hid_text_key( key.key, vm.keyboard.is_down( 225 ) || vm.keyboard.is_down( 229 ) );
            if ( code ) s->enqueue_text_key( code );
            continue;
        }
#ifdef POCKETOS_RAITH_LINUX
        // USB HID / SDL scancode 41: Escape (host-only).
        if ( key.key == 41 ) {
            t.escape_pending = true;
            continue;
        }
        // USB HID F1..F9 = 58..66. F10 belongs to the RAITH window.
        if ( key.key >= 58 && key.key <= 66 ) {
            t.function_pending |= static_cast<uint16_t>( 1u << ( key.key - 58 ) );
            continue;
        }
#endif
        if ( key.key == 80 ) ++s->button_left_count;
        if ( key.key == 79 ) ++s->button_right_count;
        if ( key.key == 44 ) ++s->jump_count;
        if ( key.key == 40 ) ++s->primary_count;
    }

    s->move_x = float( vm.keyboard.is_down( 79 ) ) - float( vm.keyboard.is_down( 80 ) );
    s->move_y = float( vm.keyboard.is_down( 82 ) ) - float( vm.keyboard.is_down( 81 ) );

    Gamepad::State game{};

    if ( vm.gamepad.get( game ) ) {
        if ( !s->move_x ) s->move_x = game.left_x / 32767.0f;
        if ( !s->move_y ) s->move_y = game.left_y / 32767.0f;
        s->look_x = game.right_x / 32767.0f;
        s->look_y = game.right_y / 32767.0f;
    }

    float ax = 0, ay = 0, az = 0;
    s->imu_ready = vm.accelerometer.get( ax, ay, az ) && vm.gyroscope.get( s->gyro_x, s->gyro_y, s->gyro_z );
    s->accel_x = ax / 9.80665f;
    s->accel_y = ay / 9.80665f;
    s->accel_z = az / 9.80665f;

    Clock::DateTime time{};
    s->rtc_ready = vm.clock.get( time );
    s->rtc_hour = time.time.hour;
    s->rtc_minute = time.time.minute;
    s->rtc_second = time.time.second;
    s->rtc_year = time.date.year;
    s->rtc_month = time.date.month;
    s->rtc_day = time.date.day;
    s->rtc_alarm_hour = time.time.hour;
    s->rtc_alarm_minute = time.time.minute;
    s->rtc_alarm_second = time.time.second;
#ifdef POCKETOS_RAITH_LINUX
    // RAITH Clock remains UTC. Alarm uses the host's local civil timezone
    // including DST, without changing the existing system-clock contract.
    if ( s->rtc_ready ) {
        const auto utc = static_cast<std::time_t>( vm.clock.now() );
        const std::tm* local = std::localtime( &utc );

        if ( local ) {
            s->rtc_year = static_cast<uint16_t>( local->tm_year + 1900 );
            s->rtc_month = static_cast<uint8_t>( local->tm_mon + 1 );
            s->rtc_day = static_cast<uint8_t>( local->tm_mday );
            s->rtc_alarm_hour = static_cast<uint8_t>( local->tm_hour );
            s->rtc_alarm_minute = static_cast<uint8_t>( local->tm_min );
            s->rtc_alarm_second = static_cast<uint8_t>( local->tm_sec );
        } else
            s->rtc_year = 0;
    }
#endif
    uint8_t battery = 0;
    s->power_ready = vm.power.get_battery_percent( battery );
    s->battery_percent = battery;
    s->charging = vm.power.is_charging();
    s->usb_power = vm.power.is_external_power();

    const auto storage_free = vm.filesystem.free_bytes();
    s->storage_mb = storage_free / 1048576u;
    s->storage_free_mb = pocket_os_storage_mib( storage_free );

    // The pinned RAITH filesystem exposes free bytes but not total capacity.
    s->storage_total_mb = -1;

    int16_t samples[128];
    const uint32_t count = vm.microphone.read( samples, 128 );
    float peak = 0;

    for ( uint32_t i = 0; i < count; ++i )
        peak = std::max( peak, std::abs( float( samples[i] ) ) / 32768.0f );

    s->microphone_level = peak;
#ifdef POCKETOS_RAITH_LINUX
    if ( t.microphone_capture && t.capture_receive ) {
        int16_t input[512];
        // Drain enough for a slow UI frame, without unbounded work.
        for ( unsigned block = 0; block < 16; ++block ) {
            const int got = SDL_GetAudioStreamData( t.microphone_capture, input, sizeof input );
            if ( got <= 0 ) break;

            const size_t frames = size_t( got ) / sizeof( int16_t );

            for ( size_t j = 0; j < frames; ++j )
                s->microphone_level =
                    std::max( s->microphone_level, std::abs( float( input[j] ) ) / 32768.f );

            t.capture_receive( t.capture_user, input, frames, 16000 );
        }
    }
#endif
    s->wifi_scanning = false;
    s->wifi_count = vm.network.is_connected() ? 1 : 0;
    s->wifi_rssi = vm.network.is_connected() ? -40 : 0;
    std::snprintf( s->wifi_ssid, sizeof s->wifi_ssid, "%s", vm.network.is_connected() ? "RAITH-NULL" : "-" );

    // Feed the original console parser using the virtual byte stream.
    uint8_t ch = 0;

    while ( s->console_text_length < sizeof( s->console_text ) - 1 && vm.console.read( &ch, 1 ) == 1 ) {
        if ( ch == '\n' ) {
            ++s->console_submit_count;
            break;
        }

        if ( ch == '\b' ) {
            ++s->console_backspace_count;
            break;
        }

        if ( ch >= 32 ) s->console_text[s->console_text_length++] = static_cast<char>( ch );
    }

    s->console_text[s->console_text_length] = 0;
}

bool init( void* p, PocketOSPlatformState* s ) {
    if ( !s ) return false;
    update( p, s );
    return true;
}

uint32_t millis( void* p ) {
    return static_cast<uint32_t>( a( p ).vm.timer.millis() );
}

uint64_t micros64( void* p ) {
#if defined( POCKETOS_RAITH_LINUX ) && !defined( _WIN32 )
    // Account for actual CPU/render time before SleepyCore computes its budget.
    a( p ).vm.sync_time();
#endif
    return a( p ).vm.timer.micros();
}

uint32_t micros( void* p ) {
    return static_cast<uint32_t>( micros64( p ) );
}

void delay( void* p, uint32_t ms ) {
#ifdef POCKETOS_RAITH_LINUX
    auto& t = a( p );
#ifndef _WIN32
    if ( t.defer_frame_sleep ) {
        t.vm.sync_time();
        t.frame_sleep_until = t.vm.timer.micros() + uint64_t( ms ) * 1000;
        return;
    }
#endif
    t.vm.delay( ms );
#else
    a( p ).vm.timer.advance( uint64_t( ms ) * 1000 );
#endif
}

uint16_t* framebuffer( void* p, size_t* n ) {
    if ( n ) *n = W * H;
    return a( p ).native.data();
}

void orientation( void* p, int d ) {
    a( p ).orientation = d;
}

void blit( void* p, int x, int y, int w, int h, const uint16_t* src, int stride ) {
    auto& t = a( p );
    if ( !src || w <= 0 || h <= 0 || stride < w ) return;

    auto& d = t.vm.display;

    if ( t.orientation == 90 ) {
        // RAITH accepts a tightly packed rectangle in one call. Retain the
        // row path for damage rectangles referencing a wider framebuffer.
        if ( stride == w )
            d.blit_rgb565( x, y, w, h, src );
        else
            for ( int j = 0; j < h; ++j )
                d.blit_rgb565( x, y + j, w, 1, src + j * stride );
    } else {
        for ( int j = 0; j < h; ++j )
            for ( int i = 0; i < w; ++i ) {
                int px = x + i, py = y + j, dx = px, dy = py;

                if ( t.orientation == 0 ) {
                    dx = W - 1 - py;
                    dy = px;
                }

                if ( t.orientation == 180 ) {
                    dx = py;
                    dy = H - 1 - px;
                }

                if ( t.orientation == 270 ) {
                    dx = W - 1 - px;
                    dy = H - 1 - py;
                }

                d.set_pixel( dx, dy, src[j * stride + i] );
            }
    }

    ++t.presents;
}

void console_write( void* p, const char* text ) {
    if ( !text ) return;

    auto& c = a( p ).vm.console;
    c.write( text, static_cast<uint32_t>( std::strlen( text ) ) );
    c.write( "\n", 1 );
}

bool storage_read( void* p, const char* path, void* out, size_t cap, size_t* n ) {
    uint32_t size = 0;
    if ( n ) *n = 0;
    if ( cap > UINT32_MAX ) return false;

    auto r = a( p ).vm.filesystem.read( path, out, static_cast<uint32_t>( cap ), size );
    if ( n ) *n = size;
    return r == FileResult::Ok;
}

PocketOSStorageReadResult storage_read_checked(
    void* p, const char* path, void* out, size_t cap, size_t* n ) {
    using R = PocketOSStorageReadResult;
    if ( n ) *n = 0;
    if ( !path || !out || !n || !cap || cap > UINT32_MAX ) return R::InvalidArgument;

    uint32_t size = 0;
    const auto result = a( p ).vm.filesystem.read( path, out, static_cast<uint32_t>( cap ), size );

    *n = size;
    if ( result == FileResult::Ok ) return R::Ok;
    if ( result == FileResult::NotFound ) return R::Missing;
    return R::IoError;
}

bool storage_write( void* p, const char* path, const void* data, size_t n ) {
    if ( n > UINT32_MAX ) return false;

    auto& fs = a( p ).vm.filesystem;
    auto r = fs.update( path, data, static_cast<uint32_t>( n ) );

    if ( r == FileResult::NotFound ) r = fs.create( path, data, static_cast<uint32_t>( n ) );
    return r == FileResult::Ok;
}

int http( void* p, const char* method, const char* url, const char*, char* out, size_t cap ) {
    if ( !out || !cap || cap > UINT32_MAX ) return -1;
    out[0] = 0;
    if ( !method || std::strcmp( method, "GET" ) ) return -1;

    uint32_t n = 0;
    uint16_t status = 0;

    if ( !a( p ).vm.http.get( url, out, static_cast<uint32_t>( cap - 1 ), n, status, 1000 ) ) return -1;
    out[n] = 0;
    return status;
}

void scan( void* ) {
} // Network has connection state, not a scan method.

bool play( void* p, const int16_t* data, size_t count, uint32_t rate, uint8_t channels ) {
    if ( !data || !count || !rate || ( channels != 1 && channels != 2 ) ) return false;

    auto& t = a( p );
#ifdef POCKETOS_RAITH_LINUX
    if ( !t.vm.audio.ready() ) return false;
#endif
    if ( t.stream_render ) return false;

    const bool replacing = t.pcm && t.pcm_cursor / Audio::SAMPLE_RATE < t.pcm_count;
    t.pcm_edge.begin( replacing ? t.last_pcm_left : 0, replacing ? t.last_pcm_right : 0 );
    t.pcm = data;
    t.pcm_count = count;
    t.pcm_cursor = 0;
    t.pcm_rate = rate;
    t.pcm_channels = channels;
    t.pcm_loop = false;
    t.pending_frames = 0;
    return true;
}

bool loop_pcm( void* p, const int16_t* data, size_t count, uint32_t rate, uint8_t channels ) {
    auto& t = a( p );

    if ( !data && !count ) {
        if ( t.pcm_loop ) {
            t.pcm = nullptr;
            t.pcm_count = 0;
            t.pcm_cursor = 0;
            t.pcm_loop = false;
            t.pending_frames = 0;
        }
        return true;
    }

    if ( count > UINT32_MAX || rate < 8000 || rate > 192000 || !play( p, data, count, rate, channels ) )
        return false;

    t.pcm_loop = true;
    return true;
}

bool queue_loop_pcm( void* p, const int16_t* data, size_t count, uint32_t rate, uint8_t channels ) {
    auto& t = a( p );

    if ( !t.pcm_loop || !data || !count || rate != t.pcm_rate || channels != t.pcm_channels ||
        ( channels != 1 && channels != 2 ) || count > Adapter::queue_capacity / channels )
        return false;

    std::copy_n( data, count * channels, t.loop_clips[1 - t.loop_clip_index].data() );
    t.pending_frames = count;
    return true;
}

bool stream_pcm( void* p, void ( *render )( void*, int16_t*, size_t ), void* user ) {
    auto& t = a( p );
#ifdef POCKETOS_RAITH_LINUX
    if ( render && !t.vm.audio.ready() ) return false;
#endif
    // This adapter invokes the callback only from its synchronous audio
    // pump; detach is a lifetime fence, not a background-thread join.
    t.stream_render = render;
    t.stream_user = render ? user : nullptr;
    t.stream_offset = t.stream_count = 0;
    if ( !render ) t.tone_left = 0;

    if ( render ) {
        t.pcm = nullptr;
        t.pcm_count = t.pcm_cursor = 0;
        t.pcm_loop = false;
        t.pending_frames = 0;
        t.tone_left = 0;
        t.audio_anchor = t.vm.timer.micros();
    }

    return true;
}
#ifdef POCKETOS_RAITH_LINUX
bool capture_pcm( void* p, void ( *receive )( void*, const int16_t*, size_t, uint32_t ), void* user ) {
    auto& t = a( p );

    if ( t.microphone_capture ) {
        SDL_DestroyAudioStream( t.microphone_capture );
        t.microphone_capture = nullptr;
    }

    t.capture_receive = nullptr;
    t.capture_user = nullptr;
    if ( !receive ) return true;

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16;
    spec.channels = 1;
    spec.freq = 16000;

    auto* stream = SDL_OpenAudioDeviceStream( SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &spec, nullptr, nullptr );
    if ( !stream ) return false;

    if ( !SDL_ResumeAudioStreamDevice( stream ) ) {
        SDL_DestroyAudioStream( stream );
        return false;
    }

    t.microphone_capture = stream;
    t.capture_receive = receive;
    t.capture_user = user;
    return true;
}
#endif
void tone( void* p, int hz, int ms ) {
    auto& t = a( p );
#ifdef POCKETOS_RAITH_LINUX
    if ( !t.vm.audio.ready() ) return;
#endif
    t.tone_hz = static_cast<unsigned>( std::max( 0, hz ) );
    t.tone_left = hz > 0 && ms > 0 ? uint64_t( ms ) * Audio::SAMPLE_RATE / 1000 : 0;
    t.tone_phase = 0;
}

void volume( void* p, int v ) {
    auto& t = a( p );
#ifdef POCKETOS_RAITH_LINUX
    t.requested_volume = std::clamp( v, 0, 100 );
    t.vm.audio.set_volume( static_cast<uint8_t>( t.host_muted ? 0 : t.requested_volume ) );
#else
    t.vm.audio.set_volume( static_cast<uint8_t>( std::clamp( v, 0, 100 ) ) );
#endif
}

void restart( void* p ) {
    a( p ).vm.system.reset();
}

bool quit( void* p ) {
    return a( p ).vm.system.request != raith::null_target::NullSystem::Request::None;
}

PocketOSPlatform platform( Adapter& t ) {
    PocketOSPlatform p;
    p.user = &t;
    p.video_width = W;
    p.video_height = H;
    p.video_format = PocketOSPixelFormat::RGB565;
    p.button_count = 2;
    p.init = init;
    p.update = update;
    p.millis = millis;
    p.micros = micros;
    p.monotonic_micros = micros64;
    p.delay_ms = delay;
    p.video_framebuffer = framebuffer;
    p.video_blit_rgb565 = blit;
    p.video_orientation = orientation;
    p.console_write = console_write;
    p.serial_write = console_write;
    p.storage_read = storage_read;
    p.storage_write = storage_write;
    p.storage_read_checked = storage_read_checked;
    p.audio_play_pcm_s16 = play;
    p.audio_tone = tone;
    p.audio_volume = volume;
    p.network_scan = scan;
    p.network_http = http;
    p.resource_retrieve = []( void* user, uint32_t id ) -> const Resource* {
        return a( user ).resources.retrieve( id );
    };
    p.storage_open = []( void* user, const char* path, uint8_t mode, void*& handle ) -> uint8_t {
        File* file = nullptr;
        const auto result = a( user ).vm.filesystem.open( path, static_cast<File::Mode>( mode ), file );

        handle = file;
        return static_cast<uint8_t>( result );
    };
    p.storage_replace = []( void* user, const char* path, const void* data, uint32_t size ) -> uint8_t {
        // The pinned RAITH image backend stages a new image and publishes via
        // temporary file + rename; RAM backend validates before replacement.
        try {
            return static_cast<uint8_t>( a( user ).vm.filesystem.update( path, data, size ) );
        } catch ( const std::bad_alloc& ) {
            return static_cast<uint8_t>( FileResult::NoSpace );
        } catch ( const std::exception& ) {
            return static_cast<uint8_t>( FileResult::IoError );
        }
    };
#ifndef POCKETOS_RAITH_LINUX
    // NULL is intentionally virtual, not evidence of physical peripherals.
    // The pinned RAITH objects already implement the frozen contracts.
    t.contracts.accelerometer = &t.vm.accelerometer;
    t.contracts.audio = &t.vm.audio;
    t.contracts.camera = &t.vm.camera;
    t.contracts.clock = &t.vm.clock;
    t.contracts.console = &t.contract_console;
    t.contracts.filesystem = &t.vm.filesystem;
    t.contracts.gpio = &t.vm.gpio;
    t.contracts.gamepad = &t.vm.gamepad;
    t.contracts.gyroscope = &t.vm.gyroscope;
    t.contracts.http = &t.vm.http;
    t.contracts.keyboard = &t.contract_keyboard;
    t.contracts.light = &t.vm.light;
    t.contracts.memory = &t.vm.memory;
    t.contracts.microphone = &t.contract_microphone;
    t.contracts.mouse = &t.vm.mouse;
    t.contracts.socket = &t.vm.socket;
    t.contracts.touch = &t.vm.touch;
    t.contracts.vibration = &t.vm.vibration;
    p.contract_backends = &t.contracts;
#endif
    p.restart = restart;
    p.should_quit = quit;
    p.audio_loop_pcm_s16 = loop_pcm;
    p.audio_queue_loop_pcm_s16 = queue_loop_pcm;
    p.audio_stream_pcm_s16 = stream_pcm;
#ifdef POCKETOS_RAITH_LINUX
    p.audio_capture_pcm_s16 = capture_pcm;
#endif
    return p;
}

bool equal_pixels( const Adapter& t ) {
    const auto* bytes = static_cast<const uint8_t*>( t.vm.display.pixels() );
    const int width = t.orientation % 180 ? W : H, height = t.orientation % 180 ? H : W;

    for ( int y = 0; y < height; ++y )
        for ( int x = 0; x < width; ++x ) {
            int dx = x, dy = y;

            if ( t.orientation == 0 ) {
                dx = W - 1 - y;
                dy = x;
            }

            if ( t.orientation == 180 ) {
                dx = y;
                dy = H - 1 - x;
            }

            if ( t.orientation == 270 ) {
                dx = W - 1 - x;
                dy = H - 1 - y;
            }

            const size_t j = static_cast<size_t>( dy * W + dx ) * 2;
            const uint16_t v = t.native[y * width + x];

            if ( bytes[j] != ( v >> 8 ) || bytes[j + 1] != ( v & 255u ) ) return false;
        }

    return true;
}

bool capture( const Adapter& t, const char* path ) {
    std::ofstream out( path, std::ios::binary );
    out << "P6\n" << W << " " << H << "\n255\n";

    const auto* bytes = static_cast<const uint8_t*>( t.vm.display.pixels() );

    for ( size_t i = 0; i < t.native.size(); ++i ) {
        uint16_t v = static_cast<uint16_t>( ( uint16_t( bytes[2 * i] ) << 8 ) | bytes[2 * i + 1] );
        unsigned r = v >> 11, g = ( v >> 5 ) & 63, b = v & 31;
        const unsigned char rgb[] = { static_cast<unsigned char>( ( r << 3 ) | ( r >> 2 ) ),
            static_cast<unsigned char>( ( g << 2 ) | ( g >> 4 ) ),
            static_cast<unsigned char>( ( b << 3 ) | ( b >> 2 ) ) };

        out.write( reinterpret_cast<const char*>( rgb ), sizeof rgb );
    }

    out.close();
    return out.good();
}

bool command( Computer& vm, const std::string& line ) {
    return vm.console.input.push( reinterpret_cast<const uint8_t*>( line.data() ), line.size() ) ==
        line.size();
}

bool active( PocketOS& os, const char* id ) {
    auto* s = pocketos::S( &os );
    return !s->boot_active && s->app_count && s->current_app >= 0 &&
        size_t( s->current_app ) < s->app_count && !std::strcmp( s->apps[s->current_app].id, id ) &&
        !s->silk.transition_active();
}
#ifdef POCKETOS_RAITH_LINUX
void write_be32( std::ostream& out, uint32_t v ) {
    const unsigned char b[] = { static_cast<unsigned char>( v >> 24 ), static_cast<unsigned char>( v >> 16 ),
        static_cast<unsigned char>( v >> 8 ), static_cast<unsigned char>( v ) };
    out.write( reinterpret_cast<const char*>( b ), 4 );
}

void png_chunk( std::ostream& out, const char* type, const std::vector<uint8_t>& data ) {
    write_be32( out, static_cast<uint32_t>( data.size() ) );
    out.write( type, 4 );
    if ( !data.empty() ) out.write( reinterpret_cast<const char*>( data.data() ), data.size() );

    uint32_t crc = host_png::crc_update( 0xffffffffu, reinterpret_cast<const uint8_t*>( type ), 4 );
    crc = host_png::crc_update( crc, data.data(), data.size() );
    write_be32( out, crc ^ 0xffffffffu );
}

bool screenshot_png( Adapter& t ) {
    // Export the presented RGB565 display, not SDL's window or decorations.
    std::error_code ec;
    std::filesystem::create_directories( "screenshots", ec );
    if ( ec ) return false;

    char path[64];

    do {
        if ( t.screenshot_seq >= 999999 ) return false;
        snprintf( path, sizeof( path ), "screenshots/screenshot-%06u.png", ++t.screenshot_seq );
    } while ( std::filesystem::exists( path, ec ) && !ec );

    if ( ec ) return false;

    const auto* bytes = static_cast<const uint8_t*>( t.vm.display.pixels() );
    std::vector<uint8_t> rgb( H * ( W * 3 + 1 ), 0 );

    for ( int y = 0; y < H; ++y )
        for ( int x = 0; x < W; ++x ) {
            const size_t i = static_cast<size_t>( y * W + x ) * 2;
            const uint16_t v = static_cast<uint16_t>( ( uint16_t( bytes[i] ) << 8 ) | bytes[i + 1] );
            const unsigned r = v >> 11, g = ( v >> 5 ) & 63, b = v & 31;
            const size_t j = static_cast<size_t>( y ) * ( W * 3 + 1 ) + 1 + x * 3;

            rgb[j] = static_cast<uint8_t>( ( r << 3 ) | ( r >> 2 ) );
            rgb[j + 1] = static_cast<uint8_t>( ( g << 2 ) | ( g >> 4 ) );
            rgb[j + 2] = static_cast<uint8_t>( ( b << 3 ) | ( b >> 2 ) );
        }
#ifdef _WIN32
    // RFC 1950/1951 stored blocks: valid lossless PNG without an extra DLL.
    auto compressed = host_png::zlib_store( rgb );
#else
    uLongf compressed_size = compressBound( static_cast<uLong>( rgb.size() ) );
    std::vector<uint8_t> compressed( compressed_size );
    if ( compress2( compressed.data(), &compressed_size, rgb.data(), static_cast<uLong>( rgb.size() ),
             Z_BEST_SPEED ) != Z_OK )
        return false;
    compressed.resize( compressed_size );
#endif
    std::ofstream out( path, std::ios::binary | std::ios::trunc );
    const unsigned char signature[] = { 137, 80, 78, 71, 13, 10, 26, 10 };

    out.write( reinterpret_cast<const char*>( signature ), 8 );
    png_chunk( out, "IHDR", host_png::rgb8_ihdr( W, H ) );
    png_chunk( out, "IDAT", compressed );
    png_chunk( out, "IEND", {} );
    out.close();

    if ( !out.good() ) {
        std::filesystem::remove( path, ec );
        return false;
    }

    std::printf( "F7 | %s\n", path );
    return true;
}

uint64_t host_cpu_us() {
#ifdef _WIN32
    FILETIME creation{}, exit{}, kernel{}, user{};
    if ( !GetProcessTimes( GetCurrentProcess(), &creation, &exit, &kernel, &user ) ) return UINT64_MAX;
    auto ticks = []( FILETIME f ) { return ( uint64_t( f.dwHighDateTime ) << 32 ) | f.dwLowDateTime; };
    return ( ticks( kernel ) + ticks( user ) ) / 10u;
#else
    const auto value = std::clock();
    if ( value == static_cast<std::clock_t>( -1 ) ) return UINT64_MAX;
    return static_cast<uint64_t>( double( value ) * 1000000.0 / CLOCKS_PER_SEC );
#endif
}

void sample_host_perf( PocketOS& os, Adapter& t ) {
    auto* s = pocketos::S( &os );
    if ( !s->host_perf_visible ) return;

    const auto now = t.vm.timer.micros();
    const auto cpu = host_cpu_us();

    if ( t.perf_sample_us && now - t.perf_sample_us < 500000 ) return;

    if ( t.perf_sample_us && now > t.perf_sample_us && cpu != UINT64_MAX && t.perf_sample_cpu != UINT64_MAX &&
        cpu >= t.perf_sample_cpu )
        s->host_cpu_percent = static_cast<float>(
            100.0 * double( cpu - t.perf_sample_cpu ) / double( now - t.perf_sample_us ) );

    t.perf_sample_us = now;
    t.perf_sample_cpu = cpu;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    if ( GetProcessMemoryInfo( GetCurrentProcess(), &counters, sizeof counters ) )
        s->host_rss_kib = counters.WorkingSetSize / 1024u;
#else
    std::ifstream statm( "/proc/self/statm" );
    uint64_t total = 0, rss = 0;
    const long page = sysconf( _SC_PAGESIZE );
    if ( statm >> total >> rss && page > 0 ) s->host_rss_kib = rss * static_cast<uint64_t>( page ) / 1024;
#endif
    os.invalidate();
}

void sync_host_mute( PocketOS& os, Adapter& t ) {
    const bool muted = pocketos::S( &os )->service_registry.get_bool( "/AUDIO/muted", false );
    if ( muted != t.host_muted ) {
        t.host_muted = muted;
        volume( &t, t.requested_volume );
    }
}

void host_functions( PocketOS& os, Adapter& t ) {
    auto* s = pocketos::S( &os );
    const uint16_t pending = t.function_pending;

    t.function_pending = 0;

    if ( pending & 1u ) {
        pocketos::shell_host_home( os );
        os.app_restart();
        return;
    }

    if ( !s->boot_active && s->app_count ) {
        if ( pending & ( 1u << 1 ) ) pocketos::shell_host_home( os );
        if ( pending & ( 1u << 2 ) ) pocketos::shell_toggle_pulse( os );
        if ( pending & ( 1u << 3 ) ) os.app_service_set( "THEME", "toggle", PocketOSValue::boolean( true ) );

        if ( pending & ( 1u << 4 ) ) {
            if ( !std::strcmp( s->apps[s->current_app].id, "CONSOLE" ) ) {
                const int i = t.console_return;
                if ( i >= 0 && static_cast<size_t>( i ) < s->app_count &&
                    std::strcmp( s->apps[i].id, "CONSOLE" ) )
                    pocketos::shell_launch_app( os, s->apps[i].id );
                else
                    pocketos::shell_host_home( os );
            } else {
                t.console_return = s->current_app;
                pocketos::shell_launch_app( os, "CONSOLE" );
            }
        }

        if ( pending & ( 1u << 5 ) ) {
            s->host_perf_visible = !s->host_perf_visible;
            t.perf_sample_us = 0;
            s->host_cpu_percent = -1;
            os.invalidate();
        }

        if ( ( pending & ( 1u << 6 ) ) && !screenshot_png( t ) )
            std::fputs( "F7 | screenshot failed\n", stderr );

        if ( pending & ( 1u << 7 ) ) {
            os.app_service_set( "ORIENT", "locked", PocketOSValue::boolean( true ) );
            os.app_service_set(
                "VIDEO", "orientation", PocketOSValue::integer( ( s->display_orientation + 90 ) % 360 ) );
            os.invalidate();
        }

        if ( pending & ( 1u << 8 ) )
            os.app_service_set( "AUDIO", "muted",
                PocketOSValue::boolean( !s->service_registry.get_bool( "/AUDIO/muted", false ) ) );
    }

    sync_host_mute( os, t );
    sample_host_perf( os, t );
}
#endif
#ifdef POCKETOS_RAITH_LINUX
bool host_escape( PocketOS& os, Adapter& t ) {
    if ( !t.escape_pending ) return false;
    t.escape_pending = false;
    return pocketos::shell_escape( os );
}
#endif
bool tick( PocketOS& os, Adapter& t, unsigned count ) {
    for ( unsigned i = 0; i < count; ++i ) {
        const auto before = t.presents;
#ifdef POCKETOS_RAITH_LINUX
        if ( !t.vm.poll() ) return false;
#endif
        os.loop();
#ifdef POCKETOS_RAITH_LINUX
        host_functions( os, t );
        if ( host_escape( os, t ) ) return false;
#endif
        if ( t.presents != before && !equal_pixels( t ) ) return false;
#ifdef POCKETOS_RAITH_LINUX
        if ( t.presents != before && !t.vm.present() ) return false;
        t.vm.delay( 20 );
#else
        uint8_t sink[256];
        while ( t.vm.console.output.pop( sink, sizeof sink ) ) {
        }
        t.vm.timer.advance( 20000 );
#endif
    }
    return true;
}

// Smoke checks need a settled live frame before interacting with an app.
// Keep the original minimum sample window, then follow Silk's transition
// state (bounded so a stuck transition still fails acceptance).
bool tick_app( PocketOS& os, Adapter& t, const char* id ) {
    if ( !tick( os, t, 18 ) ) return false;

    for ( unsigned i = 0; i < 32 && !active( os, id ); ++i ) {
        if ( !tick( os, t, 1 ) ) return false;
    }

    return active( os, id );
}

struct Context {
    int32_t ( *entry )( void* );
    Bootloader* boot = nullptr;
    unsigned calls = 0;
#ifdef POCKETOS_RAITH_LINUX
    bool smoke = false, reset = false, expect_persistence = false;
    bool fullscreen = false;
#endif
};
#ifndef POCKETOS_RAITH_LINUX
// The same generated bytecode through real RAITH NULL providers, not the
// transport-only mock. Run after normal visual acceptance, on guest fixtures.
bool vm_contract_acceptance( PocketOS& os, Adapter& t ) {
    if ( !os.app_launch( "HELLO" ) ) return false;

    auto& app = os.state_->apps[os.state_->current_app];
    const auto old = app.permissions;

    app.permissions = PocketOSPermissionNetwork | PocketOSPermissionPeripherals |
        PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite;

    const auto policy = []( void*, uint16_t ) { return true; };
    const uint8_t input[] = { 1, 2, 3, 4 };
    const int16_t samples[] = { -123, 456 };

    t.contract_console.input.push( input, 4 );
    t.contract_keyboard.inject( 4, true );
    t.contract_microphone.samples.push( samples, 2 );
    t.vm.http.fixture( "http://127.0.0.1/", 404, "NULL" );

    unsigned checked = 0;

    for ( const auto& e : pvm_contract_example_data::examples ) {
        const auto id = e.operation;
        const bool extended = id <= 4 || ( id >= 12 && id <= 24 ) || id == 45 || id == 47 || id == 48 ||
            ( id >= 49 && id <= 63 ) || ( id >= 75 && id <= 79 ) || id >= 85;

        if ( !extended || ( id >= 76 && id <= 79 ) ) continue;

        if ( id == 45 || id == 47 ) {
            if ( t.vm.filesystem.create( "appdata/HELLO/example.bin", input, 4 ) != FileResult::Ok )
                return false;
        }

        // The raw camera contract promises a complete frame. The simulated
        // camera's frame is larger than PVM1's 512-byte bounded transport.
        const auto expected =
            id == POCKETOS_CONTRACT_CAMERA_CAPTURE ? POCKETOS_ABI_BUFFER_TOO_SMALL : POCKETOS_ABI_OK;
        PocketOSVmInstance instance;

        if ( !instance.load( os, "HELLO", e.package, e.package_size, nullptr, nullptr, policy ) ||
            !instance.start() )
            return false;

        const auto* memory = instance.vm().memory;
        const uint32_t status = uint32_t( memory[504] ) | ( uint32_t( memory[505] ) << 8 ) |
            ( uint32_t( memory[506] ) << 16 ) | ( uint32_t( memory[507] ) << 24 );

        if ( status != uint32_t( expected ) ) {
            std::fprintf( stderr, "NULL PVM %u %s: %d\n", unsigned( id ), e.name, int32_t( status ) );
            return false;
        }

        if ( ( id == 45 || id == 47 || id == 48 ) && memory[128] != uint8_t( FileResult::Ok ) ) return false;
        if ( !instance.stop() ) return false;
        ++checked;
    }

    // Real TCP loopback under one VM lease, with a returned token of 1.
    std::vector<uint8_t> code;

    for ( const auto& e : pvm_contract_example_data::examples )
        if ( e.operation >= 75 && e.operation <= 79 )
            code.insert( code.end(), e.package + 16, e.package + e.package_size - 1 );

    code.push_back( 0 );

    std::vector<uint8_t> package = { 'P', 'V', 'M', '1' };
    auto append = [&]( uint16_t n ) {
        package.push_back( uint8_t( n ) );
        package.push_back( uint8_t( n >> 8 ) );
    };
    const auto halt = uint16_t( code.size() - 1 );

    append( 512 );
    append( uint16_t( code.size() ) );
    append( 0 );
    append( halt );
    append( halt );
    append( halt );
    package.insert( package.end(), code.begin(), code.end() );

    PocketOSVmInstance instance;

    if ( !instance.load( os, "HELLO", package.data(), package.size(), nullptr, nullptr, policy ) ||
        !instance.start() )
        return false;

    const auto* memory = instance.vm().memory;

    if ( memory[128] != uint8_t( Socket::Result::Ok ) || memory[129] != 4 ||
        std::memcmp( memory + 133, "test", 4 ) || memory[504] || !instance.stop() )
        return false;

    app.permissions = old;
    std::printf(
        "PVM1 RAITH NULL | %u extended IDs + 4 socket operations | scoped loopback PASS\n", checked );
    return checked == 39;
}
#endif
int32_t run( void* opaque ) {
    auto& c = *static_cast<Context*>( opaque );
    ++c.calls;
    auto vm = std::make_unique<Computer>( *c.boot );
#ifndef POCKETOS_RAITH_LINUX
    vm->network.connect( "RAITH-NULL", "" );
    vm->http.fixture( "http://127.0.0.1:8088/", 200, "RAITH NULL" );
#endif
    auto t = std::make_unique<Adapter>( *vm );
    auto os = std::make_unique<PocketOS>( platform( *t ) );
#ifdef POCKETOS_RAITH_LINUX
    if ( c.expect_persistence ) {
        char persisted[8]{};
        uint32_t size = 0;

        if ( vm->filesystem.read( "apps/probe", persisted, sizeof persisted, size ) != FileResult::Ok ||
            size != 5 || std::strcmp( persisted, "null" ) )
            return -13;
    }
    if ( !c.smoke && c.fullscreen && !vm->fullscreen() && !vm->toggle_fullscreen() ) {
        std::fprintf( stderr, "RAITH fullscreen: %s\n", SDL_GetError() );
        return -21;
    }
    if ( !os->init() ) return -1;
    if ( !c.smoke ) {
        while ( vm->poll() ) {
            const auto before = t->presents;
#ifndef _WIN32
            // Render first. Let VSync consume the remaining SleepyCore budget
            // instead of sleeping before the blocking SDL presentation.
            t->frame_sleep_until = 0;
            t->defer_frame_sleep = true;
#endif
            os->loop();
            t->defer_frame_sleep = false;
            host_functions( *os, *t );
            if ( host_escape( *os, *t ) ) break;

            const bool presented = t->presents != before;
            if ( presented && !vm->present() ) return -12;
#ifndef _WIN32
            vm->sync_time();
            const uint64_t now = vm->timer.micros();
            if ( t->frame_sleep_until > now ) {
                const auto remaining = t->frame_sleep_until - now;
                if ( remaining >= 1000 ) vm->delay( static_cast<uint32_t>( remaining / 1000 ) );
            } else if ( !presented )
                vm->delay( 1 );
#else
            vm->delay( 1 );
#endif
        }

        c.fullscreen = vm->fullscreen();
        c.reset = vm->system.request == raith::null_target::NullSystem::Request::Reset;
        return MAGIC;
    }
    if ( !tick( *os, *t, 240 ) || !active( *os, "LAUNCHER" ) || !capture( *t, "launcher.ppm" ) ) return -1;
    if ( !vm->audio.ready() || !t->audio_frames ) return -1;
#else
    if ( !os->init() || !tick( *os, *t, 240 ) || !active( *os, "LAUNCHER" ) ||
        !capture( *t, "launcher.ppm" ) || !t->audio_frames )
        return -1;
#endif
    auto* s = pocketos::S( os.get() );
    // Keep an exact baseline and account explicitly for opt-in applications.
    constexpr size_t expected_apps = 31 + ( POCKET_OS_APP_SYSTEM ? 1u : 0u ) +
        ( POCKET_OS_APP_RIDDIM ? 1u : 0u ) + ( POCKET_OS_APP_SPECTACLE ? 1u : 0u ) +
        ( POCKET_OS_APP_ALARM ? 1u : 0u ) + ( POCKET_OS_APP_FENIX ? 1u : 0u );
    if ( s->app_count != expected_apps ) {
        std::fprintf( stderr, "App count mismatch: expected %zu, got %zu\n", expected_apps, s->app_count );
        return -2;
    }
    std::vector<std::string> apps;
    for ( size_t i = 0; i < s->app_count; ++i )
        apps.emplace_back( s->apps[i].id );
    for ( const auto& id : apps ) {
        if ( !command( *vm, "app launch " + id + "\n" ) || !tick_app( *os, *t, id.c_str() ) ) {
            std::fprintf( stderr, "App smoke failed: %s\n", id.c_str() );
            return -3;
        }
#if POCKET_OS_APP_ALARM
        if ( id == "ALARM" ) {
            PocketOSAppContext app( os.get(), "ALARM" );
            auto tap = [&]( int x, int y ) {
                PocketOSEvent e{};
                e.type = PocketOSEventType::Tap;
                e.x = static_cast<int16_t>( x );
                e.y = static_cast<int16_t>( y );
                return pocketos::dispatch_shell_event( *os, e ) == pocketos::SilkDispatchResult::Handled;
            };
            const int w = app.width(), h = app.height(), top = pocketos::display_tokens( w, h ).titlebar;
            const int pad = std::max( 8, std::min( w, h ) / 36 ), footer = h - std::max( 36, h / 10 ),
                      body = footer - top;
            const int action_h = std::max( 30, body / 10 ), action_y = footer - pad - action_h;
            const int edit_step = ( body - 2 * pad ) / 5;
            uint8_t bytes[pocketos_alarm::Schedule::bytes];
            size_t n = 0;
            pocketos_alarm::Schedule schedule;
            const int list_x = w >= h ? w * 35 / 100 + pad : pad,
                      list_y = w >= h ? top + pad : top + body / 3;
            const int list_w = w - list_x - pad, row = ( action_y - list_y - pad ) / 4;
#ifdef POCKETOS_RAITH_LINUX
            if ( c.expect_persistence ) {
                if ( !app.read_file( "apps/alarm.dat", bytes, sizeof bytes, n ) ||
                    !schedule.decode( bytes, n ) || schedule.count != 1 || schedule.entries[0].enabled )
                    return -31;
                if ( !tap( list_x + list_w * 9 / 10, list_y + row / 2 ) ) return -31;
                std::puts( "Alarm persistent schedule after fresh guest boot PASS" );
            } else
#endif
            {
                if ( !tap( w - pad * 2, action_y + action_h / 2 ) || !tick( *os, *t, 2 ) ||
                    !tap( 5 * w / 6, top + pad + 4 * edit_step + edit_step / 2 ) )
                    return -31;
            }
            if ( !app.read_file( "apps/alarm.dat", bytes, sizeof bytes, n ) || !schedule.decode( bytes, n ) ||
                schedule.count != 1 || schedule.entries[0].minute != 390 || !schedule.entries[0].enabled )
                return -31;
            if ( !tick( *os, *t, 2 ) || !capture( *t, "alarm.ppm" ) ) return -31;
#ifndef POCKETOS_RAITH_LINUX
            Clock::DateTime previous{};
            if ( !vm->clock.get( previous ) || !vm->clock.set( { { 2026, 12, 16 }, { 6, 29, 55 } } ) )
                return -31;
            if ( !command( *vm, "app launch TIME\n" ) || !tick_app( *os, *t, "TIME" ) ) return -31;
            if ( !vm->clock.set( { { 2026, 12, 16 }, { 6, 30, 0 } } ) || !tick_app( *os, *t, "TIME" ) ||
                std::strcmp( s->silk.view().alert_source, "ALARM" ) )
                return -31;
            if ( !command( *vm, "app launch ALARM\n" ) || !tick_app( *os, *t, "ALARM" ) ) return -31;
            if ( !tap( 3 * w / 4, top + body / 2 + body / 8 ) || !vm->clock.set( previous ) ) return -31;
            std::puts( "Alarm scheduled alert while another app is active PASS" );
#endif
#ifndef POCKETOS_RAITH_LINUX
            // Use the virtual timer to sample the exact visual midpoint, not a
            // wall-clock sleep (which is unreliable on sanitized hosted builds).
            const bool previous_animations = os->animations_enabled();
            os->set_animations_enabled( true );
            const auto shape = pocketos::toggle_geometry(
                list_x + list_w * 8 / 10, list_y, list_w - list_w * 8 / 10, row - pad / 2 );
            if ( shape.h < 7 || shape.w * 4 < shape.h * 7 - 2 || shape.w * 4 > shape.h * 7 + 2 ||
                shape.thumb_radius >= shape.radius )
                return -32;
            const int toggle_x = list_x + list_w * 9 / 10, toggle_y = list_y + row / 2;
            auto pixel_at = [&]( int x, int y ) { return t->native[y * W + x]; };
            const auto ink = app.rgb565( 255, 255, 255 ),
                       off = app.theme_color( PocketOSThemeColor::TextMuted ),
                       on = app.theme_color( PocketOSThemeColor::Accent );
            const uint32_t started = app.millis();
            if ( !tap( toggle_x, toggle_y ) || !app.read_file( "apps/alarm.dat", bytes, sizeof bytes, n ) ||
                !schedule.decode( bytes, n ) || schedule.entries[0].enabled )
                return -32;
            vm->timer.advance( 90000 );
            if ( !tick( *os, *t, 1 ) ) return -32;
            // Rounded card corner is background, and its straight top edge
            // remains surface; the compact pill also has a visible inset.
            if ( pixel_at( list_x, list_y ) != app.theme_color( PocketOSThemeColor::Background ) ||
                pixel_at( list_x + list_w / 2, list_y ) != app.theme_color( PocketOSThemeColor::Surface ) ||
                pixel_at( shape.x, shape.y ) != app.theme_color( PocketOSThemeColor::Surface ) )
                return -32;
            const auto mid_color = pixel_at( shape.center_x(), shape.y + 1 );
            if ( mid_color == off || mid_color == on ||
                pixel_at( shape.center_x(), shape.center_y() ) != ink )
                return -32;
            // Retarget from the current time, including elapsed time since
            // the last rendered frame; logical state persists immediately.
            const float progress = 1.0f - float( app.millis() - started ) / 180.0f;
            const float visual = progress * progress * ( 3.0f - 2.0f * progress );
            const int retarget_x = shape.left() + int( ( shape.right() - shape.left() ) * visual + 0.5f );
            if ( !tap( toggle_x, toggle_y ) || !app.read_file( "apps/alarm.dat", bytes, sizeof bytes, n ) ||
                !schedule.decode( bytes, n ) || !schedule.entries[0].enabled )
                return -32;
            if ( !tick( *os, *t, 1 ) || pixel_at( retarget_x, shape.center_y() ) != ink ||
                pixel_at( shape.center_x(), shape.y + 1 ) == on )
                return -32;
            vm->timer.advance( 180000 );
            if ( !tick( *os, *t, 1 ) || pixel_at( shape.center_x(), shape.y + 1 ) != on ||
                pixel_at( shape.right(), shape.center_y() ) != ink )
                return -32;
            // Disabling global animation mid-transition snaps; toggling
            // again while disabled must also render its final state at once.
            if ( !tap( toggle_x, toggle_y ) ) return -32;
            vm->timer.advance( 50000 );
            if ( !tick( *os, *t, 1 ) ) return -32;
            os->set_animations_enabled( false );
            if ( !tick( *os, *t, 1 ) || pixel_at( shape.center_x(), shape.y + 1 ) != off ||
                pixel_at( shape.left(), shape.center_y() ) != ink )
                return -32;
            if ( !tap( toggle_x, toggle_y ) || !tick( *os, *t, 1 ) ||
                pixel_at( shape.center_x(), shape.y + 1 ) != on ||
                pixel_at( shape.right(), shape.center_y() ) != ink )
                return -32;
            os->set_animations_enabled( previous_animations );
            std::puts(
                "Alarm rounded tile, compact inset pill, smooth RGB565 blend, rapid retarget and disabled-animation snap PASS" );
#endif
            if ( !tap( list_x + list_w * 9 / 10, list_y + row / 2 ) ||
                !app.read_file( "apps/alarm.dat", bytes, sizeof bytes, n ) || !schedule.decode( bytes, n ) ||
                schedule.entries[0].enabled )
                return -31;
            if ( !tap( w * 3 / 8, footer + 2 ) || !tick( *os, *t, 2 ) || !capture( *t, "alarm-clock.ppm" ) )
                return -31;
            if ( !tap( w * 5 / 8, footer + 2 ) || !tick( *os, *t, 2 ) ||
                !capture( *t, "alarm-stopwatch.ppm" ) )
                return -31;
            if ( !tap( w * 7 / 8, footer + 2 ) || !tick( *os, *t, 2 ) || !capture( *t, "alarm-timer.ppm" ) )
                return -31;
            std::puts( "Alarm catalogue, add, persistent schedule and tabs PASS" );
        }
#endif
#if POCKET_OS_APP_RIDDIM
        if ( id == "RIDDIM" ) {
            if ( !capture( *t, "riddim-pattern.ppm" ) ) return -20;

            PocketOSAppContext app( os.get(), "RIDDIM" );
            auto& current = s->apps[s->current_app];

            if ( !current.fullscreen ) return -20;

            if ( app.width() >= 800 && app.height() >= 480 ) {
                // The default large-screen RIDDIM is now the real V2 workspace,
                // with V1-style pads. Send native scaled taps through SILK.
                auto tap = [&]( int x, int y ) {
                    PocketOSEvent e{};
                    e.type = PocketOSEventType::Tap;
                    e.x = static_cast<int16_t>( x * app.width() / 800 );
                    e.y = static_cast<int16_t>( y * app.height() / 480 );
                    return pocketos::dispatch_shell_event( *os, e ) ==
                        pocketos::SilkDispatchResult::Handled &&
                        tick( *os, *t, 2 );
                };
                const auto pad = [&]() {
                    return t
                        ->native[size_t( 160 * app.height() / 480 ) * app.width() + 190 * app.width() / 800];
                };

                if ( t->native[0] != 0xffff || pad() != 0xe75d || !tap( 190, 170 ) || pad() != 0x047f ||
                    !tap( 190, 170 ) || pad() != 0xe75d )
                    return -20;

                const auto before = t->stream_frames;

                if ( !tap( 716, 25 ) || !t->stream_render || t->pcm || !tick( *os, *t, 8 ) ||
                    t->stream_frames <= before )
                    return -33;
                if ( !tap( 386, 420 ) || !capture( *t, "riddim-mixer.ppm" ) || !t->stream_render ) return -14;
                if ( !tap( 48, 25 ) || !tap( 716, 25 ) || t->stream_render || t->pcm ) return -33;
                std::puts( "RIDDIM default V2 pad RGB565, native PCM stream, mixer and stop PASS" );

                // The V2 synth audition is still real stereo PCM with live edits
                // queued at the loop boundary, and stop fences borrowed clips.
                if ( !tap( 216, 83 ) || !tap( 710, 25 ) || !t->pcm_loop || !t->pcm || t->pcm_rate != 16000 ||
                    t->pcm_channels != 2 || t->pcm_count != 16000 )
                    return -18;

                const auto* old_pcm = t->pcm;
                if ( !tap( 210, 190 ) || !t->pcm_loop || t->pcm != old_pcm || !t->pending_frames ) return -18;
                if ( std::equal(
                         old_pcm, old_pcm + 2 * t->pcm_count, t->loop_clips[1 - t->loop_clip_index].data() ) )
                    return -18;
                if ( !tap( 710, 25 ) || t->pcm_loop || t->pcm || t->pending_frames || !tap( 48, 25 ) )
                    return -18;
                if ( !tap( 68, 83 ) || !tap( 160, 300 ) ) return -16;

                std::vector<uint8_t> project( 66560 );
                size_t n = 0;

                if ( !app.read_file( "apps/riddim-v2.project", project.data(), project.size(), n ) || !n ||
                    !tap( 600, 300 ) || !tap( 48, 25 ) )
                    return -16;
                if ( !tap( 716, 25 ) || !t->stream_render || !tap( 48, 25 ) ||
                    !tick_app( *os, *t, "LAUNCHER" ) || t->stream_render || t->pcm_loop )
                    return -20;

                std::puts(
                    "RIDDIM V2 live audition edit, project storage and direct HOME stream cleanup PASS" );
            } else {
                // Legacy compact layouts retain their own original UI regressions.
                if ( t->native[0] != pocketos::rgb565( 18, 23, 29 ) ) return -20;

                PocketOSEvent preview{};
                preview.type = PocketOSEventType::Tap;
                preview.x = 50;
                preview.y = 52;

                if ( pocketos::dispatch_shell_event( *os, preview ) !=
                        pocketos::SilkDispatchResult::Handled ||
                    !t->pcm || t->pcm_count != 25600 || t->pcm_rate != 16000 || t->pcm_channels != 1 ) {
                    std::fprintf( stderr, "RIDDIM preview PCM submission failed\n" );
                    return -13;
                }

                if ( !tick( *os, *t, 8 ) || !t->pcm_cursor ) {
                    std::fprintf( stderr, "RIDDIM preview PCM did not advance\n" );
                    return -13;
                }

                std::puts( "RIDDIM preview PCM submission and consumption PASS" );

                auto tap = [&]( int x, int y ) {
                    PocketOSEvent e{};
                    e.type = PocketOSEventType::Tap;
                    e.x = static_cast<int16_t>( x );
                    e.y = static_cast<int16_t>( y );
                    return pocketos::dispatch_shell_event( *os, e ) == pocketos::SilkDispatchResult::Handled;
                };
                const int row = ( int( app.height() ) - 152 ) / 8;
                const int tab = int( app.width() ) - 98, mute = int( app.width() ) - 114;

                if ( !tap( tab, 52 ) || !tick( *os, *t, 2 ) || !capture( *t, "riddim-mixer.ppm" ) )
                    return -14;

                for ( int track = 0; track < 8; ++track )
                    if ( !tap( mute, 109 + track * row ) ) return -14;

                if ( !tap( 50, 52 ) || !t->pcm ) return -14;

                for ( uint64_t i = 0; i < t->pcm_count; ++i )
                    if ( t->pcm[i] != 0 ) return -14;

                for ( int track = 0; track < 8; ++track )
                    if ( !tap( mute, 109 + track * row ) ) return -14;

                if ( !tap( tab, 52 ) ) return -14;
                std::puts( "RIDDIM mixer mute UI and silent PCM PASS" );
                if ( !tap( 320, 52 ) || !t->pcm_loop || !t->pcm_count ) return -15;

                // Put the source one sample before its boundary and let the normal
                // hosted audio pump cross it, without waiting a whole musical bar.
                const uint64_t end = t->pcm_count * Audio::SAMPLE_RATE;
                t->pcm_cursor = end - t->pcm_rate;
                if ( !tick( *os, *t, 8 ) || !t->pcm_loop || !t->pcm || t->pcm_cursor >= end / 2 ) return -15;
                if ( !tap( 320, 52 ) || t->pcm_loop || t->pcm ) return -15;
                if ( !tap( 320, 52 ) || !t->pcm_loop ) return -15;
                if ( !current.exit ) return -15;
                current.exit( app );
                if ( t->pcm_loop || t->pcm ) return -15;
                std::puts( "RIDDIM loop wrap, stop and exit PASS" );

                // Slot two is independent from slot one; prove save/load restores
                // the selected pattern and its exact rendered audio.
                if ( !tap( 140, 87 ) || !tap( 214, 87 ) || !tap( 50, 52 ) || !t->pcm ) return -16;

                std::vector<int16_t> saved( t->pcm, t->pcm + t->pcm_count );
                if ( !tap( 78, 109 ) || !tap( 50, 52 ) || !t->pcm ) return -16;
                if ( std::equal( saved.begin(), saved.end(), t->pcm ) ) return -16;
                if ( !tap( 298, 87 ) || !tap( 50, 52 ) || !t->pcm ) return -16;
                if ( t->pcm_count != saved.size() || !std::equal( saved.begin(), saved.end(), t->pcm ) )
                    return -16;
                if ( !tap( 30, 87 ) || !tap( 214, 87 ) ) return -16;
                std::puts( "RIDDIM bank UI and storage roundtrip PASS" );
                if ( !tap( 320, 52 ) || !t->pcm_loop ) return -17;

                const auto* old_pcm = t->pcm;
                if ( !tap( 140, 87 ) || !t->pending_frames || t->pcm != old_pcm ) return -17;

                // Last edit wins, and the playing pointer remains unchanged.
                if ( !tap( 78, 109 ) || !t->pending_frames || t->pcm != old_pcm ) return -17;

                const auto expected = t->loop_clips[1 - t->loop_clip_index][1];
                t->pcm_cursor = t->pcm_count * Audio::SAMPLE_RATE - t->pcm_rate;

                if ( !tick( *os, *t, 8 ) || t->pending_frames || t->pcm == old_pcm || t->pcm[1] != expected )
                    return -17;
                if ( !tap( 30, 87 ) || !t->pending_frames || !tap( 320, 52 ) || t->pending_frames ||
                    t->pcm_loop )
                    return -17;

                // Restore the saved bank after editing.
                if ( !tap( 298, 87 ) ) return -17;
                std::puts( "RIDDIM queued pattern/edit boundary and cancel PASS" );
                if ( !tap( 50, 52 ) || !t->pcm ) return -18;

                std::vector<int16_t> before_synth( t->pcm, t->pcm + t->pcm_count );
                if ( !tap( 390, 87 ) || !tap( 100, 109 ) || !tap( 50, 52 ) || !t->pcm ) return -18;
                if ( t->pcm_count != before_synth.size() ||
                    std::equal( before_synth.begin(), before_synth.end(), t->pcm ) )
                    return -18;
                if ( !tap( 298, 87 ) || !tap( 390, 87 ) ) return -18;
                std::puts( "RIDDIM synth editor PCM change PASS" );

                if ( !tap( 510, 87 ) || !tap( 60, 132 ) || !t->pcm_loop || t->pcm_count != 4 * 25600u )
                    return -19;
                if ( !tap( 60, 132 ) || t->pcm_loop ) return -19;
                if ( !tap( 60, 172 ) || !tap( 350, 132 ) || !tap( 60, 172 ) || !tap( 450, 132 ) ) return -19;
                if ( !tap( 60, 132 ) || !t->pcm_loop || t->pcm_count != 4 * 25600u ) return -19;

                // P02 is empty: the first bar must be silent, second must sound.
                for ( size_t i = 0; i < 25600; ++i )
                    if ( t->pcm[i] ) return -19;

                bool nonzero = false;

                for ( size_t i = 25600; i < 51200; ++i )
                    nonzero |= t->pcm[i] != 0;

                if ( !nonzero || !tap( 60, 132 ) || !tap( 510, 87 ) ) return -19;
                std::puts( "RIDDIM song arrangement, playback and storage PASS" );
                if ( !tap( 320, 52 ) || !t->pcm_loop ) return -20;
                if ( !tap( int( app.width() ) - 48, 17 ) || !tick_app( *os, *t, "LAUNCHER" ) || t->pcm_loop )
                    return -20;

                std::puts( "RIDDIM compact fullscreen HOME and loop cleanup PASS" );
            }
        }
#endif
#if POCKET_OS_APP_SPECTACLE
        if ( id == "SPECTACLE" ) {
            // Letterbox the 16:9 native show only on a taller guest.
            if ( !capture( *t, "spectacle.ppm" ) ) return -21;

            if ( H * 16 > W * 9 )
                for ( int x = 0; x < W; ++x )
                    if ( t->native[x] != 0 ) return -21;

            bool colored = false;

            for ( int y = 15; y < H - 15; ++y )
                for ( int x = 0; x < W; ++x )
                    colored |= t->native[y * W + x] != 0;

            if ( !colored ) return -21;
            std::puts( "SPECTACLE desktop letterboxed frame PASS" );
        }
#endif
#if POCKET_OS_APP_APPSTORE
        if ( id == "APPSTORE" && W == 800 && H == 480 ) {
            // Actual renderer/RAITH transport, not a reconstruction of the mockup.
            PocketOSAppContext app( os.get(), "APPSTORE" );
            auto& current = s->apps[s->current_app];
            auto tap = [&]( int x, int y ) {
                PocketOSEvent e{};
                e.type = PocketOSEventType::Tap;
                e.x = static_cast<int16_t>( x );
                e.y = static_cast<int16_t>( y );
                if ( current.event ) current.event( app, e );
                return tick( *os, *t, 20 );
            };
            auto body = [&]() {
                return std::vector<uint16_t>( t->native.begin() + 60 * W, t->native.begin() + 420 * W );
            };
            const bool original_dark = s->theme_dark;

            s->theme_dark = false;
            os->invalidate();
            if ( !tick( *os, *t, 20 ) || !capture( *t, "store-light.ppm" ) ) return -42;

            const auto home = body();
            if ( !tap( 208, 343 ) || body() != home ) return -42;
            if ( !tap( 591, 343 ) || body() == home || !capture( *t, "chronicles-light.ppm" ) ) return -42;

            const auto chapter = body();
            if ( !tap( 685, 430 ) || body() == chapter || !tap( 115, 430 ) || body() != chapter ) return -42;
            if ( !tap( 85, 67 ) || body() != home ) return -42;
            s->theme_dark = true;
            os->invalidate();
            if ( !tick( *os, *t, 20 ) || body() == home || !capture( *t, "store-black.ppm" ) ) return -42;
            if ( !tap( 591, 343 ) || !capture( *t, "chronicles-black.ppm" ) || !tap( 85, 67 ) ) return -42;
            s->theme_dark = original_dark;
            os->invalidate();
            if ( !tick( *os, *t, 20 ) ) return -42;
            std::puts( "Store disabled Create and native Chronicles paging PASS; four framebuffer captures" );
        }
#endif
        if ( id == "FOUNTAIN" && !capture( *t, "fountain.ppm" ) ) return -4;
        std::printf( "APP PASS | %s\n", id.c_str() );
    }
    if ( !command( *vm, "app launch HELLO\n" ) || !tick_app( *os, *t, "HELLO" ) ||
        !capture( *t, "hello.ppm" ) )
        return -5;
    // Storage and HTTP travel through the same platform ABI used by apps.
    const char data[] = "null";
    char out[8] = {};
    size_t n = 0;
    auto p = platform( *t );
    if ( !p.storage_write( p.user, "apps/probe", data, sizeof data ) ||
        !p.storage_read( p.user, "apps/probe", out, sizeof out, &n ) || n != sizeof data ||
        std::strcmp( data, out ) ||
        p.network_http( p.user, "GET", "http://127.0.0.1:8088/", nullptr, out, sizeof out ) != -1 )
        return -6;
    // Verify a real built-in asset through the application context and
    // a bounded lazy binary load through the same RAITH File contract.
    PocketOSAppContext resource_context( os.get(), "HELLO" );
    const auto crown_id = static_cast<uint32_t>( PocketOSResourceId::Crown );
    const auto* crown = resource_context.retrieve_resource( crown_id );
    if ( !crown || crown->data != &pocket_os_crown_image() ||
        resource_context.retrieve_resource( crown_id ) != crown ||
        resource_context.retrieve_resource( UINT32_MAX ) )
        return -31;
    const pocketos::ManagedResources::Entry probe[] = {
        { 100, Resource::Type::Binary, nullptr, "apps/probe" },
        { 101, Resource::Type::Binary, nullptr, "apps/probe" },
        { 102, Resource::Type::Binary, nullptr, "apps/missing-resource" } };
    pocketos::ManagedResources loader( vm->filesystem, probe, 3, sizeof data );
    const auto* loaded = loader.retrieve( 100 );
    if ( !loaded || loaded->size != sizeof data || std::memcmp( loaded->data, data, sizeof data ) ||
        loader.retrieve( 100 ) != loaded || loader.retrieve( 101 ) || loader.retrieve( 102 ) )
        return -32;
    std::puts( "RESOURCE | embedded, lazy binary, stable pointer and budget PASS" );
    // Install controlled fixtures into the acceptance guest disk only.
    const auto texture_id = static_cast<uint32_t>( PocketOSResourceId::ExternalTexture );
    const auto binary_id = static_cast<uint32_t>( PocketOSResourceId::ExternalBinary );
    const uint8_t malformed[] = { 'P', '5', '6', '5', 2, 0, 2, 0, 0 };
    const uint8_t valid_texture[] = {
        'P', '5', '6', '5', 2, 0, 2, 0, 0, 0xf8, 0xe0, 0x07, 0x1f, 0, 0xff, 0xff };
    // A previous app visit may already cache the valid texture on a smoke
    // restart. Use a fresh loader to verify rejection without evicting it.
    pocketos::ManagedResources malformed_loader( vm->filesystem, external_resources, 2, 64u * 1024u );
    if ( !p.storage_write( p.user, "resources/texture.p565", malformed, sizeof malformed ) ||
        malformed_loader.retrieve( texture_id ) ||
        !p.storage_write( p.user, "resources/texture.p565", valid_texture, sizeof valid_texture ) ||
        !p.storage_write( p.user, "resources/data.bin", data, sizeof data ) )
        return -36;
    const auto* texture = resource_context.retrieve_resource( texture_id );
    const auto* binary = resource_context.retrieve_resource( binary_id );
    if ( !texture || texture->type != Resource::Type::Texture || texture->size != sizeof( PocketOSImage ) ||
        !texture->data || !binary || binary->type != Resource::Type::Binary || binary->size != sizeof data ||
        std::memcmp( binary->data, data, sizeof data ) )
        return -37;
    const auto* image = static_cast<const PocketOSImage*>( texture->data );
    if ( image->type != PocketOSImageType::RGB565 || !image->surface || image->surface->width != 2 ||
        image->surface->height != 2 || image->surface->data_size != 8 ||
        image->surface->format != PocketOSSurfaceFormat::RGB565 || !image->surface->data )
        return -38;
    const auto* pixels = static_cast<const uint16_t*>( image->surface->data );
    if ( pixels[0] != 0xf800 || pixels[1] != 0x07e0 || pixels[2] != 0x001f || pixels[3] != 0xffff ||
        !p.storage_write( p.user, "resources/texture.p565", malformed, sizeof malformed ) ||
        resource_context.retrieve_resource( texture_id ) != texture || pixels[0] != 0xf800 )
        return -39;
    if ( !p.storage_write( p.user, "resources/texture.p565", valid_texture, sizeof valid_texture ) )
        return -39;
    std::puts( "RESOURCE | external P565 validation, endian decode, binary and cache lifetime PASS" );
    // Real STORAGE app lifecycle: verify the four decoded colors survive
    // GUI scaling and the platform framebuffer presentation.
    if ( !command( *vm, "app launch STORAGE\n" ) || !tick_app( *os, *t, "STORAGE" ) ) return -40;
    const auto& g = s->graphics;
    if ( g.width() != W || g.height() != H ) return -40;
    const auto* frame = g.pixels();
    const int px = W - 200, py = 145;
    if ( frame[( py + 16 ) * W + px + 16] != 0xf800 || frame[( py + 16 ) * W + px + 112] != 0x07e0 ||
        frame[( py + 112 ) * W + px + 16] != 0x001f || frame[( py + 112 ) * W + px + 112] != 0xffff ||
        !equal_pixels( *t ) || !capture( *t, "resource-preview.ppm" ) )
        return -41;
    std::puts( "RESOURCE | STORAGE preview renders exact RGB565 quadrants PASS" );
    if ( !command( *vm, "app launch HELLO\n" ) || !tick_app( *os, *t, "HELLO" ) ) return -40;
    // Use a real application context, not a bypass around kernel policy.
    PocketOSAppContext store( os.get(), "APPSTORE" );
    File* raw_file = nullptr;
    if ( pocket_os_open_file( resource_context, "stream.bin", File::Mode::Read, raw_file ) !=
            FileResult::AccessDenied ||
        raw_file ||
        pocket_os_open_file( store, "../other", File::Mode::Read, raw_file ) != FileResult::InvalidArgument ||
        raw_file ||
        pocket_os_open_file( store, "stream.bin", File::Mode::Truncate, raw_file ) != FileResult::Ok ||
        !raw_file )
        return -33;
    std::unique_ptr<File> stream( raw_file );
    uint32_t count = 0;
    if ( stream->write( "abc", 3, count ) != FileResult::Ok || count != 3 ||
        stream->seek( 1 ) != FileResult::Ok || stream->write( "Z", 1, count ) != FileResult::Ok ||
        count != 1 || stream->close() != FileResult::Ok )
        return -34;
    stream.reset();
    if ( vm->filesystem.read( "appdata/APPSTORE/stream.bin", out, sizeof out, count ) != FileResult::Ok ||
        count != 3 || std::memcmp( out, "aZc", 3 ) )
        return -35;
    std::puts( "FILES | app-scoped open, permissions, traversal rejection and seek PASS" );
    char response[32];
#ifdef POCKETOS_RAITH_LINUX
    if ( p.network_http( p.user, "GET", "http://127.0.0.1:8088/", nullptr, response, sizeof response ) != -1 )
        return -7;
#else
    if ( p.network_http( p.user, "GET", "http://127.0.0.1:8088/", nullptr, response, sizeof response ) !=
            200 ||
        std::strcmp( response, "RAITH NULL" ) )
        return -7;
#endif
    // Exercise injected touch through the actual HELLO event path.
    vm->touch.update( 1, W / 2, 270, true );
    if ( !tick( *os, *t, 3 ) ) return -8;
    vm->touch.update( 1, W / 2, 270, false );
    if ( !tick( *os, *t, 4 ) || !s->silk.view().alert_active ) return -9;
    if ( !command( *vm, "app launch LAUNCHER\n" ) || !tick_app( *os, *t, "LAUNCHER" ) ) return -10;
#ifdef POCKETOS_RAITH_LINUX
    // Exercise the real host keyboard queue, including the app exit lifecycle.
    if ( !command( *vm, "app launch HELLO\n" ) || !tick_app( *os, *t, "HELLO" ) ) return -22;
    vm->keyboard.inject( 41, true );
    vm->keyboard.inject( 41, false );
    if ( !tick_app( *os, *t, "LAUNCHER" ) || s->silk.view().quick_actions_open ||
        s->silk.view().quick_actions_progress > 0.01f )
        return -22;
    vm->keyboard.inject( 41, true );
    vm->keyboard.inject( 41, false );
    os->loop();
    if ( !host_escape( *os, *t ) ) return -22;
    // An explicitly opened PULSE overlay on HOME is still dismissible.
    PocketOSEvent pulse{};
    pulse.type = PocketOSEventType::SwipeDown;
    pulse.y = 100;
    pulse.dy = 90;
    pocketos::dispatch_shell_event( *os, pulse );
    if ( !s->silk.view().quick_actions_open ) return -22;
    vm->keyboard.inject( 41, true );
    vm->keyboard.inject( 41, false );
    if ( !tick( *os, *t, 18 ) || s->silk.view().quick_actions_open || !active( *os, "LAUNCHER" ) ) return -22;
    std::puts( "Hosted Escape: app to HOME directly, next Escape exits; explicit PULSE dismisses PASS" );
    auto fn = [&]( uint16_t n, unsigned frames = 18 ) {
        std::fprintf( stderr, "F%u | inject | app=%s | registry=%zu/%u\n", unsigned( n ),
            s->apps[s->current_app].id, s->service_registry.size(),
            unsigned( POCKETOS_SERVICE_REGISTRY_CAPACITY ) );
        vm->keyboard.inject( static_cast<uint16_t>( 57 + n ), true );
        vm->keyboard.inject( static_cast<uint16_t>( 57 + n ), false );

        bool ok = tick( *os, *t, frames );

        for ( unsigned i = 0; ok && i < 32 && s->silk.transition_active(); ++i )
            ok = tick( *os, *t, 1 );

        ok = ok && !s->silk.transition_active();
        std::fprintf( stderr, "F%u | tick=%u app=%s pulse=%u dark=%u orient=%d mute=%u perf=%u\n",
            unsigned( n ), unsigned( ok ), s->apps[s->current_app].id,
            unsigned( s->silk.view().quick_actions_open ), unsigned( s->theme_dark ), s->display_orientation,
            unsigned( t->host_muted ), unsigned( s->host_perf_visible ) );
        return ok;
    };
    auto key_fail = []( unsigned n ) {
        std::fprintf( stderr, "F%u | acceptance FAIL\n", n );
        return -23;
    };
    if ( s->service_registry.size() >= POCKETOS_SERVICE_REGISTRY_CAPACITY ) {
        std::fputs( "Hosted service registry exhausted before key acceptance\n", stderr );
        return -23;
    }
    if ( !command( *vm, "app launch HELLO\n" ) || !tick_app( *os, *t, "HELLO" ) || !fn( 2 ) ||
        !active( *os, "LAUNCHER" ) )
        return key_fail( 2 );
    if ( !fn( 3 ) || !s->silk.view().quick_actions_open || !fn( 3 ) || s->silk.view().quick_actions_open )
        return key_fail( 3 );
    const bool dark = s->theme_dark;
    if ( !fn( 4 ) || s->theme_dark == dark || !fn( 4 ) || s->theme_dark != dark ) return key_fail( 4 );
    if ( !fn( 5 ) || !active( *os, "CONSOLE" ) || !fn( 5 ) || !active( *os, "LAUNCHER" ) )
        return key_fail( 5 );
    if ( !fn( 6, 35 ) || !s->host_perf_visible || !s->host_rss_kib || !fn( 6 ) || s->host_perf_visible )
        return key_fail( 6 );
    vm->keyboard.inject( 64, true );
    vm->keyboard.inject( 64, false );
    os->loop();
    host_functions( *os, *t );
    if ( t->screenshot_seq != 1 || !capture( *t, "screenshot-reference.ppm" ) ) return key_fail( 7 );
    const int old_orientation = s->display_orientation;
    for ( int i = 1; i <= 4; ++i )
        if ( !fn( 8 ) || s->display_orientation != ( old_orientation + 90 * i ) % 360 ) return key_fail( 8 );
    const bool muted = t->host_muted;
    if ( !fn( 9 ) || t->host_muted == muted || !fn( 9 ) || t->host_muted != muted ) return key_fail( 9 );
    // SDL dummy may not implement fullscreen; verify the host consumes F10
    // without injecting it into the guest keyboard on either window backend.
    SDL_Event f10{};
    f10.type = SDL_EVENT_KEY_DOWN;
    f10.key.scancode = SDL_SCANCODE_F10;
    if ( !SDL_PushEvent( &f10 ) || !vm->poll() || vm->keyboard.is_down( 67 ) ) return key_fail( 10 );
    if ( !SDL_PushEvent( &f10 ) || !vm->poll() || vm->keyboard.is_down( 67 ) ) return key_fail( 10 );
    std::puts( "Hosted F2-F10: HOME/PULSE/theme/console/performance/PNG/rotation/mute/host key PASS" );
    std::printf(
        "RAITH hosted PocketOS | %zu apps launched | %u presents | RGB565 exact | %llu queued audio frames\n",
#else
    if ( !vm_contract_acceptance( *os, *t ) ) return -43;
    std::printf(
        "RAITH NULL PocketOS | %zu apps launched | %u presents | RGB565 exact | %llu virtual audio frames\n",
#endif
        apps.size(), t->presents, static_cast<unsigned long long>( t->audio_frames ) );
#ifdef POCKETOS_RAITH_LINUX
    vm->keyboard.inject( 58, true );
    vm->keyboard.inject( 58, false );
    os->loop();
    host_functions( *os, *t );
    if ( vm->system.request != raith::null_target::NullSystem::Request::Reset ) return key_fail( 1 );
    std::puts( "Hosted F1: reset request PASS" );
#else
    p.restart( p.user );
#endif
    if ( !p.should_quit( p.user ) ) return -11;
#ifdef POCKETOS_RAITH_LINUX
    // Same reverse construction order as implicit RAII destruction.
    // Log the boundary so an allocator abort cannot hide the failing owner.
    std::fflush( stdout );
    std::fputs( "TEARDOWN | PocketOS\n", stderr );
    os.reset();
    std::fputs( "TEARDOWN | platform adapter\n", stderr );
    t.reset();
    std::fputs( "TEARDOWN | RAITH computer\n", stderr );
    vm.reset();
    std::fputs( "TEARDOWN | complete\n", stderr );
#endif
    return MAGIC;
}
}
#ifdef POCKETOS_RAITH_LINUX
int main( int argc, char** argv ) {
    if ( argc == 4 && !std::strcmp( argv[1], "--import-resource" ) )
        return resource_command( true, argv[2], argv[3] );
    if ( argc == 3 && !std::strcmp( argv[1], "--check-resource" ) )
        return resource_command( false, argv[2], nullptr );

    const bool install = argc == 2 && !std::strcmp( argv[1], "--install" );
    const bool expect_persistence = argc == 2 && !std::strcmp( argv[1], "--smoke-restart" );
    const bool smoke = expect_persistence || ( argc == 2 && !std::strcmp( argv[1], "--smoke" ) );
    const bool fullscreen = argc == 2 && !std::strcmp( argv[1], "--fullscreen" );

    if ( argc != 1 && !install && !smoke && !fullscreen ) {
        std::fputs(
            "Usage: PocketOS-RAITH [--fullscreen | --install | --smoke | --smoke-restart]\n", stderr );
        return 1;
    }

    constexpr char storage[] = "raith-boot.bin";
#ifdef _WIN32
    constexpr uint8_t image[] = { 0x42, 0x4f, 0x4f, 0x54, 0x04, 0x00, 0x03, 0x00, 0x02, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xe4, 0xf2, 0x7d, 0x52, 0xff, 0x21 };
#else
    constexpr uint8_t image[] = {
        0x42, 0x4f, 0x4f, 0x54, 4, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0x4e, 0xc9, 0x25, 0x57, 0xff, 0x27 };
#endif
    if ( !install && !std::filesystem::is_regular_file( storage ) ) {
        std::fputs( "ATUM: no installed image; run --install explicitly\n", stderr );
        return 2;
    }

    Context c{ run };
    c.smoke = smoke;
    c.expect_persistence = expect_persistence;
    c.fullscreen = fullscreen;
#ifdef _WIN32
    WindowsBootloader atum( storage, &c );
#else
    PosixBootloader atum( storage, &c );
#endif
    c.boot = &atum;
    if ( !atum.capacity() ) return 3;

    if ( install ) {
        for ( size_t i = 0; i < sizeof image; ++i )
            if ( !atum.write( i, image[i] ) ) return 4;
    }

    for ( size_t i = 0; i < sizeof image; ++i ) {
        uint8_t value = 0;
        if ( !atum.read( i, &value ) || value != image[i] ) {
            std::fputs( "ATUM: trusted image mismatch; explicit reinstall required\n", stderr );
            return 5;
        }
    }

    if ( install ) return 0;

    do {
        c.calls = 0;
        c.reset = false;

        int32_t result = -1;

        if ( !atum.boot( 0, &result ) || result != MAGIC || c.calls != 1 ) {
            std::fprintf( stderr, "ATUM -> RAITH -> PocketOS failed: %d\n", result );
            return 6;
        }
    } while ( c.reset );
#ifdef _WIN32
    std::puts( "ATUM -> RAITH Windows -> PocketOS PASS | 0x1337" );
#else
    std::puts( "ATUM -> RAITH Linux -> PocketOS PASS | 0x1337" );
#endif
    return 0;
}
#else
int main() {
    // Same trusted v4 context trampoline as native PocketOS BURNER.
    constexpr uint8_t image[] = {
        0x42, 0x4f, 0x4f, 0x54, 4, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0x4e, 0xc9, 0x25, 0x57, 0xff, 0x27 };
    Context c{ run };
    PosixBootloader atum( "storage.bin", &c );

    c.boot = &atum;
    if ( !atum.capacity() ) return 1;

    for ( size_t i = 0; i < sizeof image; ++i )
        if ( !atum.write( i, image[i] ) ) return 2;

    int32_t result = -1;

    if ( !atum.write( 12, 1 ) || atum.boot( 0, &result ) || result != -1 || c.calls || !atum.write( 12, 0 ) )
        return 3;

    if ( !atum.boot( 0, &result ) || result != MAGIC || c.calls != 1 ) {
        std::fprintf( stderr, "NULL boot returned %d\n", result );
        return 4;
    }

    std::puts( "ATUM -> RAITH NULL -> PocketOS PASS | 0x1337" );
}

#endif
