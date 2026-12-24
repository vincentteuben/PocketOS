//
//  #####  ###  ####  #####
//    #   #   # #   # #
//    #   ##### ####  ####
//    #   #   # #   #     #
//    #   #   # ####  ####
//
//  PocketOS - tab5 - sd resources
//

#pragma once
// Includes
#include "pocketos/resource.h"
const Resource* tab5_sd_resource( void*, uint32_t id );
uint8_t tab5_sd_open( void*, const char* path, uint8_t mode, void*& handle );
