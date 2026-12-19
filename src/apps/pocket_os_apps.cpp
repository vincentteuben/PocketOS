#include "pocketos/gui.h"
#include "pocketos/display_profile.h"
#include "pocketos/performance.h"
#include "pocketos/game.h"

#if POCKET_OS_APP_LAUNCHER
#include "apps/launcher/vector_icons.h"
#include "apps/launcher/layout.h"
#endif

#if defined(POCKET_OS_FREESTANDING)
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#include <stdio.h>
#include <string.h>
#endif

#if POCKET_OS_APP_TIME
#include "apps/time/display.h"
#endif

#if POCKET_OS_APP_ALARM
#include "apps/alarm/model.h"
#include "apps/alarm/switch_geometry.h"
#include "apps/alarm/runtime.h"
#endif

#if POCKET_OS_APP_RIDDIM
#include "apps/riddim/song.h"
#include "apps/riddim/v2/player.h"
#include "apps/riddim/v2/project_codec.h"
#ifdef SPECTACLE_TAB5
#include <esp_heap_caps.h>
#endif
#include <new>
#endif

#if POCKET_OS_APP_SPECTACLE
#include <new>
#ifdef SPECTACLE_TAB5
#include <cstdlib>
#include <esp_heap_caps.h>
#endif
#include <demo/src/spectacle.h>
#include <demo/web/show.h>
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
    else if (app_id_is(app.id, "TODO")) display_name = "TODO";
    else if (app_id_is(app.id, "POCKETCUBE")) display_name = "PocketCube";
    else if (app_id_is(app.id, "GROVEGUARD")) display_name = "Groveguard";
    else if (app_id_is(app.id, "CONSOLE")) display_name = "Console";
    else if (app_id_is(app.id, "SPECTACLE")) display_name = "Spectacle";

    uint32_t required = PocketOSCapabilityVideo;
    uint32_t optional = PocketOSCapabilityTouch | PocketOSCapabilityButtons;
    if (app_id_is(app.id, "AUDIO") || app_id_is(app.id, "RIDDIM")) required |= PocketOSCapabilityAudioOut;
    if (app_id_is(app.id, "STORAGE")) required |= PocketOSCapabilityStorage;
    if (app_id_is(app.id, "ALARM")) { display_name = "Alarm"; required |= PocketOSCapabilityRTC | PocketOSCapabilityAudioOut | PocketOSCapabilityStorage; }
    if (app_id_is(app.id, "TIME")) { display_name = "Time"; required |= PocketOSCapabilityRTC; }
    if (app_id_is(app.id, "LEVEL") || app_id_is(app.id, "GYROACCEL") ||
        app_id_is(app.id, "ORIENTATION")) required |= PocketOSCapabilityOrientation;
    if (app_id_is(app.id, "POWER")) required |= PocketOSCapabilityPower;
    if (app_id_is(app.id, "AIR") || app_id_is(app.id, "DOMOTICA"))
        required |= PocketOSCapabilityNetwork;
    if (app_id_is(app.id, "APPSTORE"))
        required |= PocketOSCapabilityNetwork | PocketOSCapabilityStorage;
    if (app_id_is(app.id, "TODO") || app_id_is(app.id, "RIDDIM")) required |= PocketOSCapabilityStorage;
    if (app_id_is(app.id, "POCKETCUBE")) optional |= PocketOSCapabilityStorage;
    if (app_id_is(app.id, "CONSOLE")) optional |= PocketOSCapabilitySerial;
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
#include "apps/riddim/riddim.cpp"
#include "apps/storage/storage.cpp"
#include "apps/time/time.cpp"
#include "apps/alarm/alarm.cpp"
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
#include "apps/console/console.cpp"
#include "apps/animation/animation.cpp"
#include "apps/fountain/fountain.cpp"
#include "apps/hello_world/hello_world.cpp"
#include "apps/ram/ram.cpp"
#include "apps/fullscreen/fullscreen.cpp"
#include "apps/domotica/domotica.cpp"
#include "apps/app_store/app_store.cpp"
#include "apps/flappy/flappy.cpp"
#include "apps/groveguard/groveguard.cpp"
#include "apps/pocket_cube/pocket_cube.cpp"
#include "apps/event_tx/event_tx.cpp"
#include "apps/event_rx/event_rx.cpp"
#include "apps/todo/todo.cpp"
#include "apps/spectacle/spectacle.cpp"
#include "apps/catalogue.cpp"

} // namespace

#if POCKET_OS_HAS_APPS
PocketOSApp* pocket_os_default_apps(size_t& count) {
    count = sizeof(APPS) / sizeof(APPS[0]);
    // Stable app identity, independent of catalogue order and theme.
    static constexpr struct {const char* id;uint16_t color;} palette[]={
        {"SPECTACLE",0x7a98},
        {"GROVEGUARD",0x342a},
        {"CORE",0x532f},
        {"VIDEO",0x23d9},
        {"INPUT",0x0473},
        {"AUDIO",0xdbc6},
        {"RIDDIM",0xba32},
        {"STORAGE",0x5336},
        {"ALARM",0xda8a},
        {"TIME",0x3bf7},
        {"LEVEL",0x53e8},
        {"GYROACCEL",0x7395},
        {"ORIENTATION",0x3bf2},
        {"POWER",0xa3c4},
        {"AIR",0x33f5},
        {"PERF",0x2470},
        {"REGISTRY",0x7329},
        {"LOG",0x82ee},
        {"APPMGR",0x4b75},
        {"THEME",0x9ab3},
        {"ANIMATION",0xbaee},
        {"FOUNTAIN",0x3455},
        {"CONSOLE",0x31c8},
        {"HELLO",0x53f3},
        {"RAM",0x6352},
        {"FULLSCREEN",0x42ee},
        {"DOMOTICA",0xa366},
        {"APPSTORE",0x33ee},
        {"FLAPPY",0x6c47},
        {"POCKETCUBE",0xc327},
        {"TODO",0x35DF},
        {"EVENTTX",0x8ab0},
        {"EVENTRX",0x5b74},
    };
    for (size_t i = 0; i < count; ++i) {
        apply_manifest(APPS[i]);
        for(const auto& entry:palette) if(strcmp(APPS[i].id,entry.id)==0){
            APPS[i].accent=entry.color;break;
        }
    }
    return APPS;
}
#else
PocketOSApp* pocket_os_default_apps(size_t& count) {
    count = 0;
    return nullptr;
}
#endif

#if POCKET_OS_APP_RIDDIM && defined(POCKETOS_NATIVE_TOUCH_UI)
void pocket_os_riddim_reset_transport() { riddim_reset_transport(); }
#endif

#if POCKET_OS_APP_ALARM
void pocket_os_alarm_reset() { alarm_reset(); }
void pocket_os_alarm_tick(PocketOSAppContext& c, bool ready, int year, int month, int day, int hour, int minute, int second) {
    alarm_tick(c,ready,year,month,day,hour,minute,second);
}
#endif



