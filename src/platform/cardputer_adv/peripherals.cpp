//
//   ####  ###  ####  ####  ####  #   # ##### ##### ####
//  #     #   # #   # #   # #   # #   #   #   #     #   #
//  #     ##### ####  #   # ####  #   #   #   ####  ####
//  #     #   # #  #  #   # #     #   #   #   #     #  #
//   #### #   # #   # ####  #      ###    #   ##### #   #
//
//  PocketOS - cardputer adv - peripherals
//

// ADV peripherals share the keyboard's existing Wire bus. No extra tasks,
// framebuffer or audio clip allocations; I2S DMA runs independently of Core.
// Includes
#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>
#include "peripherals.h"
#include "media.h"

namespace cardputer_adv {
namespace {
#include "bmi270_config.inc"
static_assert( sizeof( bmi270_config_file ) == 8192, "BMI270 standard config" );
constexpr uint8_t CODEC = 0x18;
uint8_t imu_addr = 0;
bool imu_initialized = false, audio_ready = false;
uint32_t last_imu = 0;

bool write_bytes( uint8_t addr, uint8_t reg, const uint8_t* bytes, size_t size ) {
    Wire.beginTransmission( addr );
    Wire.write( reg );

    const bool complete = Wire.write( bytes, size ) == size;
    return Wire.endTransmission() == 0 && complete;
}

bool write_reg( uint8_t addr, uint8_t reg, uint8_t value ) {
    return write_bytes( addr, reg, &value, 1 );
}

bool read_bytes( uint8_t addr, uint8_t reg, uint8_t* bytes, uint8_t size ) {
    Wire.beginTransmission( addr );
    Wire.write( reg );
    if ( Wire.endTransmission( false ) != 0 || Wire.requestFrom( addr, size ) != size ) return false;

    for ( unsigned i = 0; i < size; ++i )
        bytes[i] = Wire.read();

    return true;
}

constexpr i2s_port_t PORT = I2S_NUM_1;
constexpr uint32_t RATE = 16000;
constexpr size_t CHUNK = 256;
const int16_t* clip = nullptr;
size_t frames = 0, position = 0;
uint8_t channels = 1;
int pitch = 0, level = 70;
int16_t stereo[CHUNK * 2];
}


bool init_imu() {
    // Official schematic uses 0x69; permit the alternate BMI270 strap.
    uint8_t id = 0;
    const uint8_t addresses[] = { 0x69, 0x68 };

    for ( uint8_t addr : addresses ) {
        if ( read_bytes( addr, 0, &id, 1 ) && id == 0x24 ) {
            imu_addr = addr;
            break;
        }
    }

    if ( !imu_addr ) return false;

    const auto wr = []( uint8_t r, uint8_t v ) { return write_reg( imu_addr, r, v ); };
    if ( !wr( 0x7e, 0xb6 ) ) return false;
    delay( 3 );
    if ( !wr( 0x7c, 0 ) || !wr( 0x59, 0 ) ) return false;
    delay( 2 );

    // Word-addressed uploads in even 16-byte chunks fit even the small
    // Arduino Wire buffer; no extra SPI/I2C driver or feature blob in RAM.
    for ( size_t i = 0; i < sizeof( bmi270_config_file ); i += 16 ) {
        const uint8_t address[2] = { uint8_t( ( i / 2 ) & 15 ), uint8_t( i / 32 ) };
        if ( !write_bytes( imu_addr, 0x5b, address, 2 ) ||
            !write_bytes( imu_addr, 0x5e, bmi270_config_file + i, 16 ) )
            return false;
    }

    if ( !wr( 0x59, 1 ) ) return false;
    delay( 150 );

    uint8_t status = 0;
    if ( !read_bytes( imu_addr, 0x21, &status, 1 ) || ( status & 15 ) != 1 ) return false;

    // 100Hz normal accelerometer/gyro, +/-2g and +/-500 dps.
    if ( !wr( 0x40, 0xa8 ) || !wr( 0x41, 0 ) || !wr( 0x42, 0xa8 ) || !wr( 0x43, 2 ) || !wr( 0x7d, 0x06 ) )
        return false;

    delay( 50 );
    imu_initialized = true;
    return true;
}

void poll_imu( PocketOSPlatformState& s ) {
    if ( !imu_initialized ) {
        s.imu_ready = false;
        return;
    }

    const uint32_t now = millis();
    if ( now - last_imu < 20 ) return;
    last_imu = now;

    uint8_t raw[12];
    s.imu_ready = read_bytes( imu_addr, 0x0c, raw, sizeof( raw ) );
    if ( !s.imu_ready ) return;
    s.accel_x = acceleration( raw );
    s.accel_y = acceleration( raw + 2 );
    s.accel_z = acceleration( raw + 4 );
    s.gyro_x = angular_velocity( raw + 6 );
    s.gyro_y = angular_velocity( raw + 8 );
    s.gyro_z = angular_velocity( raw + 10 );
}

bool init_audio() {
    // M5Unified Cardputer ADV ES8311 speaker bring-up (MIT, upstream
    // 9aac9ffe76ad186583d9a155dc45bb98e551976c; see THIRD_PARTY.md).
    // MCLK comes from BCLK on this board, not a separate GPIO.
    i2s_config_t cfg{};
    cfg.mode = i2s_mode_t( I2S_MODE_MASTER | I2S_MODE_TX );
    cfg.sample_rate = RATE;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.dma_buf_count = 6;
    cfg.dma_buf_len = CHUNK;
    cfg.tx_desc_auto_clear = true;
    cfg.intr_alloc_flags = 0;
    if ( i2s_driver_install( PORT, &cfg, 0, nullptr ) != ESP_OK ) return false;

    i2s_pin_config_t pins{};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = 41;
    pins.ws_io_num = 43;
    pins.data_out_num = 42;
    pins.data_in_num = I2S_PIN_NO_CHANGE;

    const uint8_t registers[][2] = { { 0x00, 0x80 }, { 0x01, 0xb5 }, { 0x02, 0x18 }, { 0x0d, 0x01 },
        { 0x12, 0x00 }, { 0x13, 0x10 }, { 0x32, 0xbf }, { 0x37, 0x08 } };
    bool ready = i2s_set_pin( PORT, &pins ) == ESP_OK;

    if ( ready )
        for ( const auto& r : registers )
            if ( !write_reg( CODEC, r[0], r[1] ) ) {
                ready = false;
                break;
            }

    if ( !ready ) {
        i2s_driver_uninstall( PORT );
        return false;
    }

    i2s_zero_dma_buffer( PORT );
    audio_ready = true;
    return true;
}

bool audio_available() {
    return audio_ready;
}

void volume( void*, int percent ) {
    level = percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

bool play_pcm( void*, const int16_t* samples, size_t count, uint32_t rate, uint8_t ch ) {
    if ( !audio_ready || !samples || !count || rate != RATE || ( ch != 1 && ch != 2 ) ) return false;
    clip = samples;
    frames = count;
    position = 0;
    channels = ch;
    pitch = 0;
    return true;
}

void tone( void*, int hz, int ms ) {
    if ( !audio_ready || hz < 1 || hz >= int( RATE / 2 ) || ms <= 0 ) return;
    clip = nullptr;
    pitch = hz;
    position = 0;
    frames = size_t( ms > 2000 ? 2000 : ms ) * RATE / 1000;
}

void pump_audio() {
    if ( !audio_ready ) return;
    // At most six DMA blocks per Core tick. Zero timeout: never wait for
    // playback or advance the source past partially accepted frames.
    for ( unsigned block = 0; block < 6 && position < frames; ++block ) {
        const size_t count = frames - position < CHUNK ? frames - position : CHUNK;

        for ( size_t i = 0; i < count; ++i ) {
            const size_t at = position + i;
            const int16_t sample = clip
                ? mono( clip, at, channels )
                : int16_t( ( ( uint32_t( at ) * uint32_t( pitch ) * 2 / RATE ) & 1 ) ? -2400 : 2400 );

            stereo[i * 2] = stereo[i * 2 + 1] = gain( sample, level );
        }

        size_t written = 0;
        const auto result = i2s_write( PORT, stereo, count * 4, &written, 0 );

        position += written / 4;
        if ( result != ESP_OK || written < count * 4 ) break;
    }
}
}
