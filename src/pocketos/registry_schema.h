//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - registry schema
//

#pragma once
// Includes
#include "pocketos/app.h"

// Public controls only. Everything else in the four registries is producer-owned
// telemetry, not writable through the application or console service API.
// No heap, callbacks or per-entry metadata are needed on constrained targets.
namespace pocketos_registry {
using Type = PocketOSValueType;

struct Control {
    const char* service;
    const char* key;
    Type type;
    int32_t minimum, maximum, step;
    const char* unit;
    bool enabled, editable;
};
#if POCKET_OS_WEB_NETWORK
inline constexpr bool wifi_scan_supported = false;
#else
inline constexpr bool wifi_scan_supported = POCKET_OS_SERVICE_NETWORK;
#endif
inline constexpr Control controls[] = {
    { "SYSINFO", "target_fps", Type::Int, 10, 60, 5, "FPS", true, true },
    { "SYSINFO", "animations", Type::Bool, 0, 1, 1, "", true, true },
    { "VIDEO", "brightness", Type::Int, 5, 100, 5, "%", POCKET_OS_SERVICE_VIDEO, true },
    { "VIDEO", "orientation", Type::Int, 0, 270, 90, "deg", POCKET_OS_SERVICE_VIDEO, true },
    { "VIDEO", "profile_mode", Type::Int, 0, 2, 1, "", POCKET_OS_SERVICE_VIDEO, false },
    { "AUDIO", "volume", Type::Int, 0, 100, 5, "%", POCKET_OS_SERVICE_AUDIO, true },
    { "AUDIO", "muted", Type::Bool, 0, 1, 1, "", POCKET_OS_SERVICE_AUDIO, true },
    { "AUDIO", "hz", Type::Int, 0, INT32_MAX, 1, "Hz", POCKET_OS_SERVICE_AUDIO, false },
    { "AUDIO", "ms", Type::Int, 0, INT32_MAX, 1, "ms", POCKET_OS_SERVICE_AUDIO, false },
    { "AUDIO", "command", Type::Int, 0, 1, 1, "", POCKET_OS_SERVICE_AUDIO, false },
    { "ORIENT", "locked", Type::Bool, 0, 1, 1, "", POCKET_OS_SERVICE_ORIENTATION, true },
    { "NETWORK", "scan_request", Type::Bool, 0, 1, 1, "", wifi_scan_supported, false },
    { "THEME", "toggle", Type::Bool, 0, 1, 1, "", POCKET_OS_SERVICE_THEME, false },
    { "THEME", "edit_index", Type::Int, -1, 5, 1, "", POCKET_OS_SERVICE_THEME, false },
    { "THEME", "edit_color", Type::Int, 0, 65535, 1, "RGB565", POCKET_OS_SERVICE_THEME, false },
    { "INPUT", "text_focus", Type::Bool, 0, 1, 1, "", POCKET_OS_SERVICE_INPUT, false },
    { "SILK", "titlebar", Type::Bool, 0, 1, 1, "", true, true },
    // Legacy values and unknown integer actions are intentionally forwarded to
    // the app by SILK. Keep that documented API; editor offers 0..2 only.
    { "SILK", "swipe_up", Type::Int, INT32_MIN, INT32_MAX, 1, "action", true, true },
    { "SILK", "swipe_down", Type::Int, INT32_MIN, INT32_MAX, 1, "action", true, true },
    { "SILK", "swipe_left", Type::Int, INT32_MIN, INT32_MAX, 1, "action", true, true },
    { "SILK", "swipe_right", Type::Int, INT32_MIN, INT32_MAX, 1, "action", true, true },
    { "SYSREG", "view_start", Type::Int, INT32_MIN, INT32_MAX, 1, "row", true, false },
    { "LOG", "view_offset", Type::Int, INT32_MIN, INT32_MAX, 1, "row", POCKET_OS_SERVICE_LOGGING, false },
};

inline bool equal( const char* a, const char* b ) {
    if ( !a || !b ) return false;

    while ( *a && *a == *b ) {
        ++a;
        ++b;
    }

    return *a == *b;
}

inline const Control* find( const char* service, const char* key ) {
    for ( const auto& c : controls )
        if ( equal( c.service, service ) && equal( c.key, key ) ) return &c;
    return nullptr;
}

inline bool valid( const Control& c, const PocketOSValue& v ) {
    if ( !c.enabled || v.type != c.type ) return false;
    if ( v.type == Type::Bool ) return true;
    return v.i >= c.minimum && v.i <= c.maximum && ( !equal( c.key, "orientation" ) || v.i % 90 == 0 );
}

inline int number( const PocketOSValue& v ) {
    return v.type == Type::Bool ? int( v.b ) : v.i;
}

inline PocketOSValue value( const Control& c, int n ) {
    return c.type == Type::Bool ? PocketOSValue::boolean( n != 0 ) : PocketOSValue::integer( n );
}

inline int edit_min( const Control& c ) {
    return equal( c.service, "SILK" ) && c.type == Type::Int ? 0 : c.minimum;
}

inline int edit_max( const Control& c ) {
    return equal( c.service, "SILK" ) && c.type == Type::Int ? 2 : c.maximum;
}

inline const char* type_name( Type t ) {
    switch ( t ) {
    case Type::Bool:
        return "BOOL";
    case Type::Int:
        return "INT";
    case Type::Float:
        return "FLOAT";
    case Type::String:
        return "STRING";
    default:
        return "EMPTY";
    }
}
}
