//
//   ###  #   #  ###  #     ##### ####
//  #   # ## ## #   # #     #     #   #
//  ##### # # # #   # #     ####  #   #
//  #   # #   # #   # #     #     #   #
//  #   # #   #  ###  ##### ##### ####
//
//  PocketOS - waveshare amoled 18 - sd resources
//

#pragma once
// Includes
#include "pocketos/resource.h"
const Resource* waveshare_sd_resource( void*, uint32_t id );
uint8_t waveshare_sd_open( void*, const char* path, uint8_t mode, void*& handle );
