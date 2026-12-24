//
//   ###  #      ###  ####  #   #
//  #   # #     #   # #   # ## ##
//  ##### #     ##### ####  # # #
//  #   # #     #   # #  #  #   #
//  #   # ##### #   # #   # #   #
//
//  PocketOS - alarm - runtime
//

#pragma once
class PocketOSAppContext;
void pocket_os_alarm_reset();
void pocket_os_alarm_tick(
    PocketOSAppContext& context, bool ready, int year, int month, int day, int hour, int minute, int second );

struct PocketOSApp;
PocketOSApp pocket_os_alarm_app();
