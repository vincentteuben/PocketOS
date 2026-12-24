//
//   ####  ###  ####  ####  ####  #   # ##### ##### ####
//  #     #   # #   # #   # #   # #   #   #   #     #   #
//  #     ##### ####  #   # ####  #   #   #   ####  ####
//  #     #   # #  #  #   # #     #   #   #   #     #  #
//   #### #   # #   # ####  #      ###    #   ##### #   #
//
//  PocketOS - cardputer adv - media
//

#pragma once
// Includes
#include <stddef.h>
#include <stdint.h>

namespace cardputer_adv {
constexpr int panel_width = 240, panel_height = 135;

constexpr int lcd_rotation( int degrees ) {
    return ( degrees / 90 + 2 ) % 4;
}

constexpr int width( int degrees ) {
    return degrees == 90 || degrees == 270 ? panel_width : panel_height;
}

constexpr int height( int degrees ) {
    return degrees == 90 || degrees == 270 ? panel_height : panel_width;
}

constexpr int16_t signed_word( const uint8_t* p ) {
    return static_cast<int16_t>( uint16_t( p[0] ) | ( uint16_t( p[1] ) << 8 ) );
}

constexpr float acceleration( const uint8_t* p ) {
    return signed_word( p ) / 16384.0f;
} // +/-2g

constexpr float angular_velocity( const uint8_t* p ) {
    return signed_word( p ) * 500.0f / 32768.0f;
}

constexpr int16_t gain( int16_t sample, int volume ) {
    return int16_t( int32_t( sample ) * volume / 100 );
}

// Core's sounds are immutable 16-kHz clips. Expand mono to two I2S slots;
// stereo is mixed to mono for the ADV's single codec/speaker.
constexpr int16_t mono( const int16_t* samples, size_t frame, unsigned channels ) {
    return channels == 1 ? samples[frame]
                         : int16_t( ( int32_t( samples[frame * 2] ) + samples[frame * 2 + 1] ) / 2 );
}
}
