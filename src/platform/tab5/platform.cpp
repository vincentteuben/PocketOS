//
//  #####  ###  ####  #####
//    #   #   # #   # #
//    #   ##### ####  ####
//    #   #   # #   #     #
//    #   #   # ####  ####
//
//  PocketOS - tab5 - platform
//

// M5Stack Tab5 native first light. Core owns rendering; RAITH owns DSI scanout.
// No claim of an ATUM P4 loader: Arduino starts this candidate directly.
// Includes
#include <Arduino.h>
#include <M5Unified.h>
#include <esp_heap_caps.h>
#include <new>
#include <algorithm>
#include <cstring>
#include "tab5_framebuffer.h"
#include "copy_benchmark.h"
#include "pocketos/pocket_os.h"
#ifdef POCKETOS_TAB5_SD_RESOURCES
#include <SPI.h>
#include <SD.h>
#include "sd_resources.h"
#endif

namespace {
constexpr int W = 1280, H = 720;
constexpr size_t PIXELS = size_t( W ) * H;
uint16_t* fb = nullptr;
uint16_t* rotated = nullptr;
Tab5Framebuffer* scanout = nullptr;
PocketOS* os = nullptr;
bool display_ready = false;
#ifdef POCKETOS_TAB5_SD_RESOURCES
bool sd_ready = false;
uint32_t sd_capacity_mb = 0;
#endif
int rotation = 90;
unsigned frames = 0;
uint32_t last_report = 0;
unsigned reported_frames = 0;
uint64_t interval_scanout_us = 0, interval_scanout_bytes = 0;
uint32_t interval_peak_scanout_us = 0;
unsigned interval_dma_frames = 0;
uint64_t interval_stage_us = 0, interval_copy_us = 0;
Tab5CopyBenchmark copy_benchmark, rotation_benchmark;

// USB CDC must never hold the render loop hostage when the host disconnects.
void serial_log( const char* message ) {
    if ( !message || !Serial ) return;

    // Never block the video loop on USB CDC: drop the entire line when the
    // host is absent or its transmit queue cannot accept it immediately.
    const size_t length = std::strlen( message );
    if ( length > 256 || Serial.availableForWrite() < static_cast<int>( length + 2 ) ) return;
    Serial.write( reinterpret_cast<const uint8_t*>( message ), length );
    Serial.write( reinterpret_cast<const uint8_t*>( "\r\n" ), 2 );
}

bool direct_failed = false;
unsigned interval_direct_frames = 0;
uint64_t interval_direct_us = 0;

void update( void*, PocketOSPlatformState* s ) {
    M5.update();
    s->video_ready = display_ready;
    s->touch_ready = true;
    s->serial_ready = bool( Serial );
#ifdef POCKETOS_TAB5_SD_RESOURCES
    s->storage_ready = sd_ready;
    s->storage_mb = sd_capacity_mb;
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

        const uint64_t total = SD.totalBytes(), used = SD.usedBytes();
        s->storage_total_mb = total ? pocket_os_storage_mib( total ) : -1;
        s->storage_free_mb = total && used <= total ? pocket_os_storage_mib( total - used ) : -1;
    }
#endif
    s->touching = false;

    for ( int i = 0; i < M5.Touch.getCount(); ++i ) {
        auto t = M5.Touch.getDetail( i );
        if ( !t.isPressed() ) continue;

        int x = t.x, y = t.y;

        if ( rotation == 0 ) {
            x = t.y;
            y = W - 1 - t.x;
        }

        if ( rotation == 180 ) {
            x = H - 1 - t.y;
            y = t.x;
        }

        if ( rotation == 270 ) {
            x = W - 1 - t.x;
            y = H - 1 - t.y;
        }

        s->touch_x = static_cast<uint16_t>( std::clamp( x, 0, ( rotation % 180 ? W : H ) - 1 ) );
        s->touch_y = static_cast<uint16_t>( std::clamp( y, 0, ( rotation % 180 ? H : W ) - 1 ) );
        s->touching = true;
        break;
    }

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

bool init( void* p, PocketOSPlatformState* s ) {
    update( p, s );
    return display_ready;
}

uint32_t ms( void* ) {
    return ::millis();
}

uint32_t us( void* ) {
    return ::micros();
}

void wait_ms( void*, uint32_t n ) {
    delay( n );
}

uint16_t* framebuffer( void*, size_t* n ) {
    if ( n ) *n = fb ? PIXELS : 0;
    return fb;
}

void orientation( void*, int degrees ) {
    rotation = degrees;
}

void brightness( void*, int percent ) {
    M5.Display.setBrightness( static_cast<uint8_t>( std::clamp( percent, 0, 100 ) * 255 / 100 ) );
}

void blit( void*, int x, int y, int w, int h, const uint16_t* src, int stride ) {
    if ( !display_ready || !scanout || !src || w <= 0 || h <= 0 ) return;

    const int lw = rotation % 180 ? W : H, lh = rotation % 180 ? H : W;

    if ( x < 0 || y < 0 || x + w > lw || y + h > lh || stride != lw || src != fb + y * stride + x ) {
        display_ready = false;
        serial_log( "TAB5 | invalid RGB565 region" );
        return;
    }

    const uint32_t start = ::micros();
    const bool full = ( rotation != 90 ) || ( x == 0 && y == 0 && w == W && h == H );
    const bool compare_rotation = full && rotation == 90 && copy_benchmark.done() && !direct_failed;
    const bool try_direct = compare_rotation && rotation_benchmark.use_dma();

    // Benchmark end-to-end direct rotation against the winning staged route.
    bool direct = false;

    if ( try_direct ) {
        direct = scanout->present_full_direct( src ) == ESP_OK;
        if ( !direct ) {
            direct_failed = true;
            serial_log( "TAB5 | direct rotation rejected; staged fallback" );
        }
    }

    // Compare the same native portrait transfer, not tiled versus DMA.
    scanout->enable_native_dma( full && copy_benchmark.use_dma() );

    uint32_t staged = start;

    if ( !direct ) {
        if ( rotation == 90 ) {
            if ( x == 0 && y == 0 && w == W && h == H ) {
                scanout->blit_rgb565( x, y, w, h, src );
                // Complete native portrait staging now exists. Present as one
                // contiguous transfer; RAITH handles DMA failure with CPU fallback.
                scanout->end_native_frame();
            } else if ( w == W )
                scanout->blit_rgb565( x, y, w, h, src );
            else
                for ( int row = 0; row < h; ++row )
                    scanout->blit_rgb565( x, y + row, w, 1, src + row * stride );
        } else {
            // Core can change its logical framebuffer geometry. Convert the complete
            // frame in PSRAM for rotated modes; the physical RAITH panel stays fixed.
            for ( int py = 0; py < lh; ++py )
                for ( int px = 0; px < lw; ++px ) {
                    int dx = px, dy = py;

                    if ( rotation == 0 ) {
                        dx = W - 1 - py;
                        dy = px;
                    }

                    if ( rotation == 180 ) {
                        dx = py;
                        dy = H - 1 - px;
                    }

                    if ( rotation == 270 ) {
                        dx = W - 1 - px;
                        dy = H - 1 - py;
                    }

                    rotated[dy * W + dx] = fb[py * lw + px];
                }

            scanout->blit_rgb565( 0, 0, W, H, rotated );
            scanout->end_native_frame();
        }

        staged = ::micros();

        if ( scanout->present() != ESP_OK ) {
            display_ready = false;
            serial_log( "TAB5 | RAITH present FAIL" );
            return;
        }
    }

    const uint32_t finished = ::micros();
    const uint32_t elapsed = finished - start;

    if ( direct ) {
        ++interval_direct_frames;
        interval_direct_us += elapsed;
    } else {
        interval_stage_us += staged - start;
        interval_copy_us += finished - staged;
    }

    if ( compare_rotation && !rotation_benchmark.done() ) {
        if ( rotation_benchmark.record( elapsed, direct ) ) {
            if ( Serial && Serial.availableForWrite() >= 160 )
                Serial.printf(
                    "TAB5 | ROTATE BENCH | staged %.2f ms (%u) | direct %.2f ms (%u) | selected %s\n",
                    rotation_benchmark.mean( false ) / 1000.0, rotation_benchmark.samples( false ),
                    rotation_benchmark.mean( true ) / 1000.0, rotation_benchmark.samples( true ),
                    rotation_benchmark.use_dma() && !direct_failed ? "DIRECT" : "STAGED" );
        }
    }

    if ( full && !copy_benchmark.done() ) {
        if ( copy_benchmark.record( finished - staged, scanout->last_present_dma() ) ) {
            if ( Serial && Serial.availableForWrite() >= 128 )
                Serial.printf( "TAB5 | COPY BENCH | CPU %.2f ms (%u) | DMA %.2f ms (%u) | selected %s\n",
                    copy_benchmark.mean( false ) / 1000.0, copy_benchmark.samples( false ),
                    copy_benchmark.mean( true ) / 1000.0, copy_benchmark.samples( true ),
                    copy_benchmark.use_dma() ? "DMA" : "CPU" );
        }
    }

    interval_scanout_us += elapsed;
    interval_scanout_bytes += scanout->presented_bytes();
    if ( scanout->last_present_dma() ) ++interval_dma_frames;
    if ( elapsed > interval_peak_scanout_us ) interval_peak_scanout_us = elapsed;
    if ( ++frames == 1 ) serial_log( "TAB5 | PocketOS first RAITH RGB565 frame PASS" );
}

void print( void*, const char* text ) {
    serial_log( text );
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
    p.delay_ms = wait_ms;
    p.video_framebuffer = framebuffer;
    p.video_blit_rgb565 = blit;
    p.video_orientation = orientation;
    p.video_brightness = brightness;
    p.console_write = print;
    p.serial_write = print;
    p.restart = restart;
#ifdef POCKETOS_TAB5_SD_RESOURCES
    if ( sd_ready ) {
        p.resource_retrieve = tab5_sd_resource;
        p.storage_open = tab5_sd_open;
    }
#endif
    return p;
}

void fail( const char* reason ) {
    Serial.printf( "TAB5 | FAIL | %s\n", reason );
    M5.Display.fillScreen( 0xF800 );
}
}


void setup() {
    Serial.begin( 115200 );
    M5.begin( M5.config() );
    M5.Display.setRotation( 1 );
    Serial.println( "PocketOS TAB5 | native first-light | direct boot (no ATUM P4)" );

    if ( M5.Display.width() != W || M5.Display.height() != H ) {
        fail( "display geometry" );
        return;
    }

    scanout = new ( std::nothrow ) Tab5Framebuffer();

    if ( !scanout || !scanout->valid() ) {
        fail( "RAITH DSI framebuffer" );
        return;
    }

    scanout->enable_native_dma( false );
    fb = static_cast<uint16_t*>(
        heap_caps_aligned_alloc( 128, PIXELS * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    rotated = static_cast<uint16_t*>(
        heap_caps_aligned_alloc( 128, PIXELS * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );

    void* state = heap_caps_aligned_alloc( 16, sizeof( PocketOS ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT );

    if ( !fb || !rotated || !state ) {
        fail( "PSRAM allocation" );
        return;
    }

    std::memset( fb, 0, PIXELS * 2 );
    display_ready = true;
#ifdef POCKETOS_TAB5_SD_RESOURCES
    // https://docs.m5stack.com/en/arduino/m5tab5/microsd
    // SPI mode; never format on mount failure. Report capacity, not free space.
    constexpr int sd_sck = 43, sd_miso = 39, sd_mosi = 44, sd_cs = 42;
    SPI.begin( sd_sck, sd_miso, sd_mosi, sd_cs );
    sd_ready = SD.begin( sd_cs, SPI, 25000000, "/sd", 5, false );
    if ( sd_ready ) {
        const auto capacity_mb = SD.totalBytes() / ( 1024ull * 1024ull );
        sd_capacity_mb = static_cast<uint32_t>( std::min<uint64_t>( capacity_mb, INT32_MAX ) );
        Serial.printf( "TAB5 | SD mounted | capacity %u MiB | read-only PocketOS resource provider\n",
            unsigned( sd_capacity_mb ) );
    } else {
        Serial.println( "TAB5 | SD unavailable | embedded resources remain available" );
    }
#endif
    os = new ( state ) PocketOS( platform() );

    if ( !os->init() ) {
        os = nullptr;
        display_ready = false;
        fail( "PocketOS init" );
        return;
    }

    os->set_target_fps( 30 );
    Serial.printf( "TAB5 | core init PASS | PSRAM free %u | internal free %u\n",
        unsigned( heap_caps_get_free_size( MALLOC_CAP_SPIRAM ) ),
        unsigned( heap_caps_get_free_size( MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT ) ) );
    last_report = millis();
}

void loop() {
    if ( !os || !display_ready ) {
        delay( 100 );
        return;
    }

    os->loop();

    const uint32_t now = ::millis();
    const uint32_t elapsed = now - last_report;

    if ( elapsed >= 5000 ) {
        const unsigned n = frames - reported_frames, staged_n = n - interval_direct_frames;
        constexpr auto psram = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
        constexpr auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

        if ( Serial && Serial.availableForWrite() >= 384 )
            Serial.printf(
                "TAB5 | frames %u | FPS %.2f | scanout mean %.2f ms peak %.2f ms | stage %.2f ms copy %.2f ms | direct %.2f ms (%u/%u) | bytes/frame %u | DMA %u/%u | PPA rotation %u | PSRAM free %u largest %u | internal free %u largest %u\n",
                frames, n * 1000.0 / elapsed, n ? interval_scanout_us / ( 1000.0 * n ) : 0.0,
                interval_peak_scanout_us / 1000.0, staged_n ? interval_stage_us / ( 1000.0 * staged_n ) : 0.0,
                staged_n ? interval_copy_us / ( 1000.0 * staged_n ) : 0.0,
                interval_direct_frames ? interval_direct_us / ( 1000.0 * interval_direct_frames ) : 0.0,
                interval_direct_frames, n, n ? unsigned( interval_scanout_bytes / n ) : 0u,
                interval_dma_frames, n, unsigned( scanout->rotation_active() ),
                unsigned( heap_caps_get_free_size( psram ) ),
                unsigned( heap_caps_get_largest_free_block( psram ) ),
                unsigned( heap_caps_get_free_size( internal ) ),
                unsigned( heap_caps_get_largest_free_block( internal ) ) );

        reported_frames = frames;
        interval_scanout_us = interval_scanout_bytes = 0;
        interval_stage_us = interval_copy_us = 0;
        interval_peak_scanout_us = 0;
        interval_dma_frames = 0;
        interval_direct_frames = 0;
        interval_direct_us = 0;
        last_report = now;
    }

    delay( 1 );
}
