//
//  #####  ###  ####   ###
//    #   #   # #   # #   #
//    #   #   # #   # #   #
//    #   #   # #   # #   #
//    #    ###  ####   ###
//
//  PocketOS - todo - runtime
//

#pragma once
class PocketOSAppContext;
void pocket_os_todo_reset();
void pocket_os_todo_tick( PocketOSAppContext& );

struct PocketOSApp;
PocketOSApp pocket_os_todo_app();
