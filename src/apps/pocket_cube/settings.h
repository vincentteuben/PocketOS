//
//  ####   ###   #### #   # ##### #####  #### #   # ####  #####
//  #   # #   # #     #  #  #       #   #     #   # #   # #
//  ####  #   # #     ###   ####    #   #     #   # ####  ####
//  #     #   # #     #  #  #       #   #     #   # #   # #
//  #      ###   #### #   # #####   #    ####  ###  ####  #####
//
//  PocketOS - pocket cube - settings
//

#pragma once

#define POCKET_OS_POCKET_CUBE_CATALOGUE_ENTRY                              \
    pocketos_app::make_descriptor("POCKETCUBE", "Fast first-person voxel sandbox", PC_ICON,            \
     pocketcube_init, pocketcube_update, pocketcube_exit, pocketcube_event, \
     nullptr, 0, nullptr, 0, POCKETCUBE_ACCENT, true, true,                 \
     PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite)
