//
//   ###  #   #  ###  #     ##### ####
//  #   # ## ## #   # #     #     #   #
//  ##### # # # #   # #     ####  #   #
//  #   # #   # #   # #     #     #   #
//  #   # #   #  ###  ##### ##### ####
//
//  PocketOS - waveshare amoled 18 - platform
//

// Native V1: ATUM loads real RAITH. Core owns all drawing and SILK gestures.
// Includes
#include <Arduino.h>
#include <Wire.h>
#include <SD_MMC.h>
#include <new>
#include <cstring>
#include <cstdio>
#include "waveshare_raith.h"
#include "scanout_delta.h"
#include "rtc.h"
#include "pocketos/pocket_os.h"

// Do not include contract File in the Arduino FS translation unit.
const Resource* waveshare_sd_resource( void*, uint32_t );
uint8_t waveshare_sd_open( void*, const char*, uint8_t, void*& );

using namespace waveshare18;

namespace {
Board panel;
Runtime runtime;
PocketOS* os = nullptr;
bool display_ready = false, sd_ready = false, pending = false, scanout_error = false;
uint32_t sd_mb = 0;
int rotation = 0;
bool force_full = true;
uint32_t core_started = 0, core_finished = 0;

struct Performance {
    uint32_t epoch = 0, frames = 0;
    uint64_t core = 0, wire = 0, copy = 0, spi = 0, total_bytes = 0, stripes = 0;
    uint32_t panel_frames = 0;
} perf;

void print( void*, const char* text ) {
    // Native USB is optional. Never wait for a host or an absent monitor.
    if ( !text || !Serial ) return;

    const auto len = std::strlen( text );
    if ( len > 256 || Serial.availableForWrite() < int( len + 2 ) ) return;
    Serial.write( reinterpret_cast<const uint8_t*>( text ), len );
    Serial.write( reinterpret_cast<const uint8_t*>( "\r\n" ), 2 );
}

// Share the already initialized board I2C bus with the touch controller.
bool rtc_read( uint8_t reg, uint8_t* data, uint8_t count ) {
    return waveshare18::read_register( Wire, waveshare_rtc::address, reg, data, count );
}

bool rtc_write( uint8_t reg, const uint8_t* data, uint8_t count ) {
    Wire.beginTransmission( waveshare_rtc::address );
    Wire.write( reg );

    for ( uint8_t i = 0; i < count; ++i )
        Wire.write( data[i] );

    return Wire.endTransmission() == 0;
}

bool rtc_snapshot( uint8_t& ctrl, uint8_t ( &values )[7] ) {
    return rtc_read( waveshare_rtc::control1, &ctrl, 1 ) && rtc_read( waveshare_rtc::seconds, values, 7 );
}

// A new/lost RTC starts at the build machine's local time. Never overwrite
// a valid running clock; never write if the chip is not responding.
void rtc_init() {
    using namespace waveshare_rtc;
    uint8_t ctrl = 0, values[7] = {};
    Clock clock;

    if ( !rtc_snapshot( ctrl, values ) ) {
        print( nullptr, "RTC unavailable" );
        return;
    }

    if ( decode( ctrl, values, clock ) ) {
        print( nullptr, "RTC valid; preserved" );
        return;
    }

    if ( ( ctrl & 0x80 ) || ( !( ctrl & stop ) && !( values[0] & oscillator_stopped ) ) ) {
        print( nullptr, "RTC invalid; not overwritten" );
        return;
    }

    if ( !build_clock( __DATE__, __TIME__, clock ) ) return;

    const uint8_t running = uint8_t( ctrl & ~( stop | mode12 | 0x10 ) );
    const uint8_t paused = uint8_t( running | stop );

    encode_clock( clock, values );
    if ( !rtc_write( control1, &paused, 1 ) ) return;

    const bool set = rtc_write( seconds, values, 7 );
    const bool resumed = rtc_write( control1, &running, 1 );

    print( nullptr, set && resumed ? "RTC initialized from build time" : "RTC initialization FAIL" );
}

void rtc_update( PocketOSPlatformState& s, uint32_t now ) {
    using namespace waveshare_rtc;
    static uint32_t previous = 0;
    static bool first = true, ready = false;
    static Clock clock;

    if ( first || now - previous >= 500 ) {
        first = false;
        previous = now;

        uint8_t ctrl = 0, values[7] = {};
        ready = rtc_snapshot( ctrl, values ) && decode( ctrl, values, clock );
    }

    s.rtc_ready = ready;
    if ( !ready ) return;
    s.rtc_hour = s.rtc_alarm_hour = clock.hour;
    s.rtc_minute = s.rtc_alarm_minute = clock.minute;
    s.rtc_second = s.rtc_alarm_second = clock.second;
    s.rtc_year = uint16_t( clock.year );
    s.rtc_month = uint8_t( clock.month );
    s.rtc_day = uint8_t( clock.day );
}

void update( void*, PocketOSPlatformState* s ) {
    s->video_ready = display_ready;
    s->touch_ready = panel.touch_ready();
    s->serial_ready = bool( Serial );
    s->storage_ready = sd_ready;
    s->storage_mb = sd_mb;

    // Keep filesystem queries out of the frame-rate path.
    static uint32_t previous_space = 0;
    static bool first_space = true;
    const uint32_t space_now = ::millis();

    if ( !sd_ready ) {
        s->storage_total_mb = s->storage_free_mb = -1;
        first_space = true;
    } else if ( first_space || space_now - previous_space >= 5000 ) {
        first_space = false;
        previous_space = space_now;

        const uint64_t total = SD_MMC.totalBytes(), used = SD_MMC.usedBytes();
        s->storage_total_mb = total ? pocket_os_storage_mib( total ) : -1;
        s->storage_free_mb = total && used <= total ? pocket_os_storage_mib( total - used ) : -1;
    }

    s->audio_ready = false;

    // Throttle controller reads, but preserve last contact between poll ticks.
    static uint32_t previous = 0;
    static Point raw{};
    static bool contact = false;
    const uint32_t now = ::millis();

    rtc_update( *s, now );

    if ( now - previous >= 10 ) {
        previous = now;
        contact = panel.touch( raw );
    }

    const auto p = logical( raw.x, raw.y, rotation );
    s->touching = contact;
    s->touch_x = p.x;
    s->touch_y = p.y;

    while ( Serial.available() && s->console_text_length < sizeof( s->console_text ) - 1 ) {
        const int c = Serial.read();
        if ( c == '\r' ) continue;

        if ( c == '\n' ) {
            ++s->console_submit_count;
            break;
        }

        if ( c == 8 || c == 127 ) {
            ++s->console_backspace_count;
            break;
        }

        if ( c >= 32 && c < 127 ) s->console_text[s->console_text_length++] = char( c );
    }

    s->console_text[s->console_text_length] = 0;
}

bool init( void* user, PocketOSPlatformState* s ) {
    update( user, s );
    return display_ready;
}

uint32_t ms( void* ) {
    return ::millis();
}

uint32_t us( void* ) {
    return ::micros();
}

void sleep_ms( void*, uint32_t n ) {
    delay( n );
}

uint16_t* fb( void*, size_t* n ) {
    if ( n ) *n = runtime.artwork ? pixels : 0;
    return runtime.artwork;
}

void rotate( void*, int r ) {
    if ( valid_rotation( r ) && rotation != r ) {
        rotation = r;
        force_full = true;
    }
}

void brightness( void*, int percent ) {
    panel.brightness( percent < 0 ? 0 : unsigned( percent ) );
}

void blit( void*, int x, int y, int w, int h, const uint16_t* src, int stride ) {
    const int lw = width( rotation ), lh = height( rotation );

    if ( x < 0 || y < 0 || w <= 0 || h <= 0 || x >= lw || y >= lh || w > lw - x || h > lh - y ||
        stride != lw || src != runtime.artwork + size_t( y ) * lw + x ) {
        scanout_error = true;
        return;
    }

    pending = true;
}

void restart( void* ) {
    ESP.restart();
}

PocketOSPlatform platform() {
    PocketOSPlatform p{};
    p.video_width = W;
    p.video_height = H;
    p.video_format = PocketOSPixelFormat::RGB565;
    p.button_count = 0;
    p.init = init;
    p.update = update;
    p.millis = ms;
    p.micros = us;
    p.delay_ms = sleep_ms;
    p.video_framebuffer = fb;
    p.video_blit_rgb565 = blit;
    p.video_orientation = rotate;
    p.video_brightness = brightness;
    p.console_write = print;
    p.serial_write = print;
    p.restart = restart;

    if ( sd_ready ) {
        p.resource_retrieve = waveshare_sd_resource;
        p.storage_open = waveshare_sd_open;
    }

    return p;
}

int32_t render( void*, uint16_t* output, uint32_t w, uint32_t h ) {
    if ( output != runtime.artwork || w != W || h != H ) return -1;
    core_started = ::micros();
    pending = false;

    if ( !os ) {
        void* state = heap_caps_malloc( sizeof( PocketOS ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT );
        if ( !state ) return -2;
        os = new ( state ) PocketOS( platform() );
        if ( !os->init() ) return -3;
        os->set_target_fps( 30 );
        print( nullptr, "ATUM / RAITH / PocketOS | core init PASS" );
    }

    while ( !pending && !scanout_error ) {
        os->loop();
        if ( !pending ) delay( 1 );
    }

    runtime.prepare_frame( rotation, force_full );
    core_finished = ::micros();
    return scanout_error ? -4 : 1;
}

int32_t present( void*, const uint8_t* data, uint32_t w, uint32_t h ) {
    const uint32_t present_started = ::micros();

    if ( data != runtime.wire || w != W || h != H ) {
        display_ready = false;
        return -1;
    }

    Rect dirty{};

    if ( !scanout_rect( runtime.delta(), rotation, force_full, dirty ) ) {
        display_ready = false;
        return -1;
    }

    ScanoutProfile scanout{};

    if ( dirty.w && dirty.h ) {
        if ( !panel.present_region( data, bytes, rotation, dirty ) ) {
            display_ready = false;
            return -1;
        }

        scanout = panel.profile();
        ++perf.panel_frames;
    }

    force_full = false;

    const uint32_t now = ::millis();
    if ( !perf.frames ) perf.epoch = now;
    ++perf.frames;
    perf.core += core_finished - core_started;
    perf.wire += present_started - core_finished;
    perf.copy += scanout.copy_us;
    perf.spi += scanout.spi_us;
    perf.total_bytes += scanout.bytes_sent;
    perf.stripes += scanout.stripes;

    const uint32_t elapsed = now - perf.epoch;

    if ( elapsed >= 2000 && perf.frames > 1 ) {
        // Means in microseconds per frame; core includes pacing/touch/logic.
        // Interval FPS uses completed presents, not just Core's own counter.
        const unsigned fps10 = unsigned( uint64_t( perf.frames - 1 ) * 10000u / elapsed );
        const auto mean = []( uint64_t total ) { return unsigned( total / perf.frames ); };
        char line[120];

        std::snprintf( line, sizeof( line ), "PERF fps=%u.%u core_us=%u wire_delta_us=%u", fps10 / 10,
            fps10 % 10, mean( perf.core ), mean( perf.wire ) );
        print( nullptr, line );
        std::snprintf( line, sizeof( line ), "PERF copy_us=%u spi_us=%u bytes=%u stripes=%u",
            mean( perf.copy ), mean( perf.spi ), mean( perf.total_bytes ), mean( perf.stripes ) );
        print( nullptr, line );
        std::snprintf( line, sizeof( line ), "PERF fused_delta=on panel_frames=%u/%u",
            unsigned( perf.panel_frames ), unsigned( perf.frames ) );
        print( nullptr, line );
        perf = Performance{};
    }

    static bool first = true;

    if ( first ) {
        first = false;
        print( nullptr, "PocketOS | first RAITH RGB565 scanout submitted | inspect AMOLED" );
    }

    delay( 1 );
    return 0;
}

void fail( const char* reason ) {
    print( nullptr, reason );
    if ( panel.ready() ) panel.draw( []( unsigned, unsigned ) { return uint16_t( 0xf800 ); } );
}
}


void setup() {
    Serial.begin( 115200 );
    print( nullptr, "PocketOS | Waveshare AMOLED 1.8 V1 | ATUM boot" );

    if ( !panel.begin() || !runtime.allocate() ) {
        fail( "Panel or PSRAM FAIL" );
        return;
    }

    print( nullptr, "PERF RAITH fused wire delta enabled" );
    display_ready = true;
    rtc_init();
    sd_ready = panel.enable_sd() && SD_MMC.setPins( 2, 1, 3 ) && SD_MMC.begin( "/sdcard", true, false );
    if ( sd_ready ) sd_mb = uint32_t( SD_MMC.cardSize() / 1048576ULL );
    print(
        nullptr, sd_ready ? "SD mounted (PocketOS read-only)" : "SD unavailable; embedded resources active" );
}

void loop() {
    static bool attempted = false;

    if ( !attempted && display_ready ) {
        attempted = true;

        int32_t result = -99;
        runtime.boot( nullptr, render, present, result );
        fail( "ATUM / RAITH returned unexpectedly | boot FAIL" );
    }

    delay( 1000 );
}
