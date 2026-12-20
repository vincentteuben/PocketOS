#include "pocketos/gui.h"
#include "pocketos/performance.h"
#include "pocketos/game.h"

#if defined(POCKET_OS_FREESTANDING)
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#include <stdio.h>
#include <string.h>
#endif

// ============================================================================
// PocketOS default applications
// ============================================================================
//
// Each application owns a direct child directory and an ordinary C++ source.
// The catalogue composes them into one relocatable target library; target
// settings still remove disabled applications at compile time.
// ============================================================================

namespace {

[[maybe_unused]] bool app_id_is(const char* left, const char* right) {
    if (!left || !right) return false;
    while (*left && *right && *left == *right) { ++left; ++right; }
    return *left == *right;
}

[[maybe_unused]] void apply_manifest(PocketOSApp& app) {
    const char* display_name = app.id;
    if (app_id_is(app.id, "APPSTORE")) display_name = "App Store";
    else if (app_id_is(app.id, "FULLSCREEN")) display_name = "Full Screen";
    else if (app_id_is(app.id, "GYROACCEL")) display_name = "Gyro + Accel";
    else if (app_id_is(app.id, "EVENTTX")) display_name = "Event Sender";
    else if (app_id_is(app.id, "EVENTRX")) display_name = "Event Receiver";

    uint32_t required = PocketOSCapabilityVideo;
    uint32_t optional = PocketOSCapabilityTouch | PocketOSCapabilityButtons;
    if (app_id_is(app.id, "AUDIO")) required |= PocketOSCapabilityAudioOut;
    if (app_id_is(app.id, "STORAGE")) required |= PocketOSCapabilityStorage;
    if (app_id_is(app.id, "TIME")) required |= PocketOSCapabilityRTC;
    if (app_id_is(app.id, "LEVEL") || app_id_is(app.id, "GYROACCEL") ||
        app_id_is(app.id, "ORIENTATION")) required |= PocketOSCapabilityOrientation;
    if (app_id_is(app.id, "POWER")) required |= PocketOSCapabilityPower;
    if (app_id_is(app.id, "AIR") || app_id_is(app.id, "DOMOTICA"))
        required |= PocketOSCapabilityNetwork;
    if (app_id_is(app.id, "APPSTORE"))
        required |= PocketOSCapabilityNetwork | PocketOSCapabilityStorage;
    if (app_id_is(app.id, "REPL")) optional |= PocketOSCapabilitySerial;
    app.manifest = {display_name, POCKETOS_VERSION, POCKETOS_VERSION,
                    required, optional};
}

[[maybe_unused]] constexpr PocketOSThemeColor BG0  = PocketOSThemeColor::Background;
[[maybe_unused]] constexpr PocketOSThemeColor BG1  = PocketOSThemeColor::Surface;
[[maybe_unused]] constexpr PocketOSThemeColor STD0 = PocketOSThemeColor::TextMuted;
[[maybe_unused]] constexpr PocketOSThemeColor STD1 = PocketOSThemeColor::Text;
[[maybe_unused]] constexpr PocketOSThemeColor ACC0 = PocketOSThemeColor::Accent;
[[maybe_unused]] constexpr PocketOSThemeColor ACC1 = PocketOSThemeColor::AccentBright;

[[maybe_unused]] static float clamp_unit(float value) {
    return fmaxf(0.0f, fminf(1.0f, value));
}

#include "apps/launcher/launcher.cpp"
#include "apps/core/core.cpp"
#include "apps/video/video.cpp"
#include "apps/input/input.cpp"
#include "apps/audio/audio.cpp"
#include "apps/storage/storage.cpp"
#include "apps/time/time.cpp"
#include "apps/level/level.cpp"
#include "apps/gyroaccel/gyroaccel.cpp"
#include "apps/orientation/orientation.cpp"
#include "apps/power/power.cpp"
#include "apps/air/air.cpp"
#include "apps/performance/performance.cpp"
#include "apps/registry/registry.cpp"
#include "apps/log/log.cpp"
#include "apps/app_manager/app_manager.cpp"
#include "apps/theme/theme.cpp"
#include "apps/repl/repl.cpp"
#include "apps/animation/animation.cpp"
#include "apps/fountain/fountain.cpp"
#include "apps/hello_world/hello_world.cpp"
#include "apps/ram/ram.cpp"
#include "apps/fullscreen/fullscreen.cpp"
#include "apps/domotica/domotica.cpp"
#include "apps/app_store/app_store.cpp"
#include "apps/flappy/flappy.cpp"
#include "apps/event_tx/event_tx.cpp"
#include "apps/event_rx/event_rx.cpp"
#include "apps/hardware/hardware.cpp"
#include "apps/catalogue.cpp"

} // namespace

#if POCKET_OS_HAS_APPS
PocketOSApp* pocket_os_default_apps(size_t& count) {
    count = sizeof(APPS) / sizeof(APPS[0]);
    for (size_t i = 0; i < count; ++i) apply_manifest(APPS[i]);
    return APPS;
}
#else
PocketOSApp* pocket_os_default_apps(size_t& count) {
    count = 0;
    return nullptr;
}
#endif
