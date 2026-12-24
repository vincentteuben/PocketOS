//
//   ####  ###  ####  ####  ####  #   # ##### ##### ####
//  #     #   # #   # #   # #   # #   #   #   #     #   #
//  #     ##### ####  #   # ####  #   #   #   ####  ####
//  #     #   # #  #  #   # #     #   #   #   #     #  #
//   #### #   # #   # ####  #      ###    #   ##### #   #
//
//  PocketOS - cardputer adv - platform
//

// Cardputer ADV K132-ADV. Core is the renderer; ATUM loads real RAITH scan-out.
// Includes
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_ST7789.h>
#include <esp_heap_caps.h>
#include "pocketos/pocket_os.h"
// Explicit base header: Windows resolves Bootloader.h and bootloader.h case-insensitively.
#include <atum-ports/targets/cardputer-adv/include/Bootloader.h>
#include "target/esp32s3/bootloader.h"
#include "raith_kernel.h"
#include "cardputer_raith_image.h"
#include "media.h"
#include "peripherals.h"

namespace {
constexpr unsigned W = 240, H = 135, COUNT = W * H, BYTES = COUNT * 2, SLOT = 2048, SLOT_SIZE = 1024;
static_assert( sizeof( cardputer_raith_image ) <= SLOT_SIZE, "RAITH slot" );
alignas( 4 ) uint16_t fb[COUNT]{};
Adafruit_ST7789 lcd( &SPI, 37, 34, 33 );
bool frame_pending = false, display_ready = false, keyboard_ready = false, initialized = false;
bool scanout_error = false;
int rotation = 90;

// ADV keyboard: TCA8418, 7 electrical rows x 8 columns, GPIO8/9.
// Last physical column: raw 65=Backspace, 67=Enter, 68=Space.
constexpr uint8_t KEY_ADDR = 0x34;

bool key_write( uint8_t reg, uint8_t value ) {
    Wire.beginTransmission( KEY_ADDR );
    Wire.write( reg );
    Wire.write( value );
    return Wire.endTransmission() == 0;
}

int key_read( uint8_t reg ) {
    Wire.beginTransmission( KEY_ADDR );
    Wire.write( reg );
    if ( Wire.endTransmission( false ) != 0 || Wire.requestFrom( KEY_ADDR, uint8_t( 1 ) ) != 1 ) return -1;
    return Wire.read();
}

bool keyboard_init() {
    if ( !key_write( 0x1D, 0x7f ) || !key_write( 0x1E, 0xff ) || !key_write( 0x1F, 0 ) ) return false;

    for ( unsigned i = 0; i < 10; ++i ) {
        const int n = key_read( 0x03 );
        if ( n < 0 ) return false;
        if ( !( n & 15 ) ) break;
        if ( key_read( 0x04 ) < 0 ) return false;
    }

    return key_write( 0x02, 0xff );
}

void poll_keyboard( PocketOSPlatformState& s ) {
    static bool modifier = false;
    auto emit = [&]( PocketOSEventType type ) {
        if ( s.navigation_count < sizeof( s.navigation_keys ) )
            s.navigation_keys[s.navigation_count++] = static_cast<uint8_t>( type );
    };

    if ( !keyboard_ready ) return;

    const int n = key_read( 0x03 );
    if ( n < 0 ) return;

    for ( int i = 0; i < ( n & 15 ) && i < 10; ++i ) {
        const int raw = key_read( 0x04 );
        if ( raw < 0 ) break;

        const int key = raw & 0x7f;
        const bool pressed = ( raw & 0x80 ) != 0;

        // Fn or Aa (shift/caps key) held with Tab selects previous page.
        static bool fn = false, aa = false;

        if ( key == 3 ) fn = pressed;
        if ( key == 7 ) aa = pressed;
        modifier = fn || aa;
        if ( !pressed ) continue;

        switch ( key ) {
        case 1:
        case 65:
            emit( PocketOSEventType::KeyEscape );
            break;
        case 2:
            emit( modifier ? PocketOSEventType::KeyPreviousPage : PocketOSEventType::KeyNextPage );
            break;
        case 54:
            emit( PocketOSEventType::KeyLeft );
            break;
        case 64:
            emit( PocketOSEventType::KeyRight );
            break;
        case 57:
            emit( PocketOSEventType::KeyUp );
            break;
        case 58:
            emit( PocketOSEventType::KeyDown );
            break;
        case 67:
        case 68:
            emit( PocketOSEventType::KeyActivate );
            break;
        default:
            break;
        }
    }

    if ( n & 15 ) key_write( 0x02, 0xff );
}

void update( void*, PocketOSPlatformState* s ) {
    s->video_ready = display_ready;
    s->buttons_ready = keyboard_ready;
    s->serial_ready = true;
    s->touch_ready = false;
    s->audio_ready = cardputer_adv::audio_available();
    cardputer_adv::poll_imu( *s );
    cardputer_adv::pump_audio();
    poll_keyboard( *s );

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
    const bool bus_ready = Wire.begin( 8, 9, 400000 );
    Wire.setTimeOut( 10 );
    keyboard_ready = bus_ready && keyboard_init();

    const bool imu = bus_ready && cardputer_adv::init_imu();
    const bool audio = bus_ready && cardputer_adv::init_audio();

    Serial.printf( "CARDPUTER | BMI270 %s | ES8311 %s\n", imu ? "ready" : "unavailable",
        audio ? "ready" : "unavailable" );
    Serial.printf( "CARDPUTER | keyboard %s | heap %u | largest %u\n",
        keyboard_ready ? "ready" : "unavailable; use USB CONSOLE", unsigned( ESP.getFreeHeap() ),
        unsigned( heap_caps_get_largest_free_block( MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT ) ) );
    update( p, s );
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

uint16_t* framebuffer( void*, size_t* n ) {
    if ( n ) *n = COUNT;
    return fb;
}

void blit( void*, int x, int y, int w, int h, const uint16_t* src, int stride ) {
    if ( x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > lcd.width() || y + h > lcd.height() ||
        stride != lcd.width() || src != fb + y * stride + x ) {
        scanout_error = true;
        return;
    }
    frame_pending = true;
}

void orient( void*, int degrees ) {
    if ( degrees != 0 && degrees != 90 && degrees != 180 && degrees != 270 ) return;
    if ( rotation != degrees ) {
        rotation = degrees;
        lcd.setRotation( cardputer_adv::lcd_rotation( degrees ) );
    }
}

void print( void*, const char* text ) {
    if ( text ) Serial.println( text );
}

void restart( void* ) {
    ESP.restart();
}

PocketOSPlatform make_platform() {
    PocketOSPlatform p{};
    p.video_width = W;
    p.video_height = H;
    p.button_count = 2;
    p.init = init;
    p.update = update;
    p.millis = ms;
    p.micros = us;
    p.delay_ms = sleep_ms;
    p.video_framebuffer = framebuffer;
    p.video_blit_rgb565 = blit;
    p.video_orientation = orient;
    p.audio_play_pcm_s16 = cardputer_adv::play_pcm;
    p.audio_tone = cardputer_adv::tone;
    p.audio_volume = cardputer_adv::volume;
    p.console_write = print;
    p.serial_write = print;
    p.restart = restart;
    return p;
}

PocketOS os( make_platform() );

// RAITH write_span reads each native word before writing the two wire bytes.
// uint8_t may alias uint16_t; this exact alias path saves 64,800 bytes of RAM.
// No Core code runs while the framebuffer temporarily holds wire-order bytes.
int32_t render( void*, uint16_t* output, uint32_t w, uint32_t h ) {
    if ( output != fb || w != W || h != H ) return -1;

    if ( !initialized ) {
        if ( !os.init() ) return -2;
        initialized = true;
        Serial.println( "ATUM / RAITH / PocketOS | core init PASS" );
    }

    frame_pending = false;

    while ( !frame_pending && !scanout_error ) {
        os.loop();
        if ( !frame_pending ) delay( 1 );
    }

    return scanout_error ? -3 : 1;
}

int32_t present( void*, const uint8_t* src, uint32_t w, uint32_t h ) {
    if ( src != reinterpret_cast<const uint8_t*>( fb ) || w != W || h != H ) return -1;

    for ( unsigned i = 0; i < COUNT; ++i ) {
        const uint16_t word = uint16_t( src[2 * i] ) << 8 | src[2 * i + 1];
        fb[i] = word;
    }

    // RAITH's W*H transport is a linear stream with a constant pixel count.
    // Core's logical stride and panel scan-out follow orientation.
    lcd.drawRGBBitmap( 0, 0, fb, cardputer_adv::width( rotation ), cardputer_adv::height( rotation ) );

    static bool first = true;

    if ( first ) {
        Serial.println( "PocketOS | first RAITH RGB565 frame PASS" );
        first = false;
    }

    delay( 1 );
    return 0;
}

bool boot() {
    RaithKernelContext ctx{
        1, W, H, reinterpret_cast<uint8_t*>( fb ), BYTES, fb, COUNT, nullptr, render, present };
    Esp32S3Bootloader loader( &ctx );

    if ( loader.capacity() < SLOT + SLOT_SIZE ) return false;

    for ( unsigned i = 0; i < sizeof( cardputer_raith_image ); ++i ) {
        uint8_t old = 0;
        if ( !loader.read( SLOT + i, &old ) ) return false;
        if ( old != cardputer_raith_image[i] && !loader.write( SLOT + i, cardputer_raith_image[i] ) )
            return false;
        if ( !loader.read( SLOT + i, &old ) || old != cardputer_raith_image[i] ) return false;
        if ( i % 16 == 15 ) delay( 1 );
    }

    int32_t result = -99;
    const bool ok = loader.boot( SLOT, &result );

    Serial.printf( "ATUM / RAITH returned | ok %u | result %d\n", unsigned( ok ), int( result ) );
    return false; // Live kernel has no normal return.
}
}


void setup() {
    Serial.begin( 115200 );
    pinMode( 38, OUTPUT );
    digitalWrite( 38, LOW );
    SPI.begin( 36, -1, 35, 37 );
    lcd.init( 135, 240 );
    lcd.setRotation( 3 );
    lcd.fillScreen( ST77XX_BLACK );
    digitalWrite( 38, HIGH );
    display_ready = lcd.width() == W && lcd.height() == H;
    Serial.println( "PocketOS Cardputer ADV | ATUM boot" );
}

void loop() {
    static bool attempted = false;

    if ( !attempted ) {
        attempted = true;
        if ( !display_ready || !boot() ) {
            lcd.fillScreen( ST77XX_RED );
            Serial.println( "PocketOS Cardputer ADV | FAIL" );
        }
    }

    delay( 1000 );
}
