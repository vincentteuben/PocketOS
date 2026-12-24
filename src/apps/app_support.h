//
//   ###  ####  ####   ####
//  #   # #   # #   # #
//  ##### ####  ####   ###
//  #   # #     #         #
//  #   # #     #     ####
//
//  PocketOS - apps - app support
//

#pragma once

// Includes
#include "pocketos/gui.h"
#include "pocketos/display_profile.h"
#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#include <stdio.h>
#include <string.h>
#endif

namespace pocketos_app {
inline constexpr PocketOSThemeColor BG0 = PocketOSThemeColor::Background;
inline constexpr PocketOSThemeColor BG1 = PocketOSThemeColor::Surface;
inline constexpr PocketOSThemeColor STD0 = PocketOSThemeColor::TextMuted;
inline constexpr PocketOSThemeColor STD1 = PocketOSThemeColor::Text;
inline constexpr PocketOSThemeColor ACC0 = PocketOSThemeColor::Accent;
inline constexpr PocketOSThemeColor ACC1 = PocketOSThemeColor::AccentBright;

inline float clamp_unit( float value ) {
    return fmaxf( 0.0f, fminf( 1.0f, value ) );
}

// Construct a descriptor using explicit members. In particular, Xtensa GCC 8
// rejects some brace-initialized returns containing the fixed char ID array.
// Preserve the public aggregate and the same descriptor field ordering.
inline PocketOSApp make_descriptor( const char* id, const char* description, PocketOSImage icon,
    PocketOSAppInitFn init, PocketOSAppUpdateFn update, PocketOSAppExitFn exit, PocketOSAppEventFn event,
    PocketOSQuickAction* quick_actions, uint8_t quick_action_count, PocketOSSetting* settings,
    uint8_t setting_count, uint16_t accent, bool favourite, bool fullscreen = false,
    uint16_t permissions = 0 ) {
    PocketOSApp app{};

    for ( size_t i = 0; id && id[i] && i + 1 < sizeof( app.id ); ++i )
        app.id[i] = id[i];

    app.description = description;
    app.icon = icon;
    app.init = init;
    app.update = update;
    app.exit = exit;
    app.event = event;
    app.quick_actions = quick_actions;
    app.quick_action_count = quick_action_count;
    app.settings = settings;
    app.setting_count = setting_count;
    app.accent = accent;
    app.favourite = favourite;
    app.fullscreen = fullscreen;
    app.permissions = permissions;
    return app;
}
} // namespace pocketos_app
