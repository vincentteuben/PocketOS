//
//   ###  ####  ####   ####
//  #   # #   # #   # #
//  ##### ####  ####   ###
//  #   # #     #         #
//  #   # #     #     ####
//
//  PocketOS - apps - list state
//

#pragma once
// Includes
#include "apps/app_state.h"

namespace pocketos_app {
// List GUI callbacks consume state synchronously, without retaining its address.
using ScopedListState = ScopedAppState<PocketOSListViewState>;
} // namespace pocketos_app
