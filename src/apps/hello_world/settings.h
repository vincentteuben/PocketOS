//
//  #   # ##### #     #      ###
//  #   # #     #     #     #   #
//  ##### ####  #     #     #   #
//  #   # #     #     #     #   #
//  #   # ##### ##### #####  ###
//
//  PocketOS - hello world - settings
//

#pragma once

// Everything the shared catalogue needs to know about this app lives beside
// the implementation. Targets only decide whether POCKET_OS_APP_HELLO is 0/1.
#define POCKET_OS_HELLO_WORLD_CATALOGUE_ENTRY                                \
    pocketos_app::make_descriptor("HELLO", "Hello World", pocket_os_app_icon("HELLO"), hello_init,       \
     hello_update, nullptr, hello_event, nullptr, 0, nullptr, 0,             \
     HELLO_ACCENT, false)
