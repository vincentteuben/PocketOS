//
//   ###  ####  ####   ####
//  #   # #   # #   # #
//  ##### ####  ####   ###
//  #   # #     #         #
//  #   # #     #     ####
//
//  PocketOS - apps - ipc state
//

#pragma once
// Includes
#include "apps/app_state.h"

namespace pocketos_app {
struct EventRxState {
    uint32_t sequence = 0;
    char message[48] = "Waiting for HelloEvent";
};

struct EventTxState {
    uint32_t count = 0;
};

using ScopedEventRxState = ScopedAppState<EventRxState>;
using ScopedEventTxState = ScopedAppState<EventTxState>;
} // namespace pocketos_app
