//
//   ####  ###  ####  ####  ####  #   # ##### ##### ####
//  #     #   # #   # #   # #   # #   #   #   #     #   #
//  #     ##### ####  #   # ####  #   #   #   ####  ####
//  #     #   # #  #  #   # #     #   #   #   #     #  #
//   #### #   # #   # ####  #      ###    #   ##### #   #
//
//  PocketOS - cardputer adv - peripherals
//

#pragma once
// Includes
#include "pocketos/platform.h"
namespace cardputer_adv {
bool init_imu();
void poll_imu( PocketOSPlatformState& state );
bool init_audio();
bool audio_available();
void pump_audio();
bool play_pcm( void*, const int16_t*, size_t, uint32_t, uint8_t );
void tone( void*, int, int );
void volume( void*, int );
}
