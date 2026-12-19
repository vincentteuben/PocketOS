// ----------------------------------------------------------------------------
// Target-selected application catalogue
// ----------------------------------------------------------------------------
#if POCKET_OS_HAS_APPS
static PocketOSApp APPS[] = {
#if POCKET_OS_APP_LAUNCHER
    {"LAUNCHER", "Application launcher", pocket_os_app_icon("LAUNCHER"), launcher_init,
     launcher_update, nullptr, launcher_event, nullptr, 0, nullptr, 0,
     LAUNCHER_ACCENT, true},
#endif
#if POCKET_OS_APP_SPECTACLE
    {"SPECTACLE", "Ten-chapter RAITH demoscene", pocket_os_app_icon("SPECTACLE"),
     spectacle_init, spectacle_update, spectacle_exit, spectacle_event,
     nullptr, 0, nullptr, 0, 0xFFE0, true, true},
#endif
#if POCKET_OS_APP_GROVEGUARD
    {"GROVEGUARD", "Touch-first botanical tower defense", GG_ICON,
     gg_init, gg_update, gg_exit, gg_event, nullptr, 0, nullptr, 0,
     GROVEGUARD_ACCENT, true, true},
#endif
#if POCKET_OS_APP_CORE
    {"CORE", "Kernel monitor and controls", pocket_os_app_icon("CORE"), nullptr,
     core_update, nullptr, nullptr, CORE_Q, 3, nullptr, 0, CORE_ACCENT, true},
#endif
#if POCKET_OS_APP_VIDEO
    {"VIDEO", "Video driver telemetry", pocket_os_app_icon("VIDEO"), video_init, video_update,
     nullptr, nullptr, VIDEO_Q, 2, nullptr, 0, VIDEO_ACCENT, true},
#endif
#if POCKET_OS_APP_INPUT
    {"INPUT", "Touch and button monitor", pocket_os_app_icon("INPUT"), nullptr,
     input_update, nullptr, nullptr, nullptr, 0, nullptr, 0,
     INPUT_ACCENT, true},
#endif
#if POCKET_OS_APP_AUDIO
    {"AUDIO", "Audio input and output", pocket_os_app_icon("AUDIO"), nullptr,
     audio_update, nullptr, audio_event, AUDIO_Q, 3, nullptr, 0,
     AUDIO_ACCENT, true},
#endif
#if POCKET_OS_APP_RIDDIM
    {"RIDDIM", "Eight-track groovebox preview", pocket_os_app_icon("AUDIO"), nullptr,
     riddim_update, riddim_exit, riddim_event, nullptr, 0, nullptr, 0, 0xFFE0, true, true,
     PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite},
#endif
#if POCKET_OS_APP_STORAGE
    {"STORAGE", "Storage state", pocket_os_app_icon("STORAGE"), storage_init,
     storage_update, storage_exit, nullptr, nullptr, 0, nullptr, 0,
     STORAGE_ACCENT, true},
#endif
#if POCKET_OS_APP_ALARM
    {"ALARM", "Alarm, clock, stopwatch and timer", pocket_os_app_icon("ALARM"), nullptr,
     alarm_update, nullptr, alarm_event, nullptr, 0, nullptr, 0, 0x1B3F, true, false,
     PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite},
#endif
#if POCKET_OS_APP_TIME
    {"TIME", "Fullscreen time", pocket_os_app_icon("TIME"), nullptr, time_update, nullptr,
     nullptr, nullptr, 0, nullptr, 0, TIME_ACCENT, true, true},
#endif
#if POCKET_OS_APP_LEVEL
    {"LEVEL", "Orientation level", pocket_os_app_icon("LEVEL"), nullptr, level_update, nullptr,
     nullptr, LEVEL_Q, 1, nullptr, 0, LEVEL_ACCENT, true},
#endif
#if POCKET_OS_APP_GYROACCEL
    {"GYROACCEL", "Raw gyroscope and accelerometer", pocket_os_app_icon("GYROACCEL"),
     nullptr, gyroaccel_update, nullptr, nullptr, nullptr, 0, nullptr, 0,
     GYROACCEL_ACCENT, true},
#endif
#if POCKET_OS_APP_ORIENTATION
    {"ORIENTATION", "Portrait and landscape state", pocket_os_app_icon("ORIENTATION"),
     nullptr, orientation_update, nullptr, nullptr, ORIENTATION_Q, 1,
     nullptr, 0, ORIENTATION_ACCENT, true},
#endif
#if POCKET_OS_APP_POWER
    {"POWER", "Battery status", pocket_os_app_icon("POWER"), nullptr, power_update, nullptr,
     nullptr, nullptr, 0, nullptr, 0, POWER_ACCENT, true},
#endif
#if POCKET_OS_APP_AIR
    {"AIR", "Wireless scanner", pocket_os_app_icon("AIR"), nullptr, air_update, nullptr,
     air_event, AIR_Q, 1, nullptr, 0, AIR_ACCENT, true},
#endif
#if POCKET_OS_APP_PERF
    {"PERF", "On-target benchmark suite", pocket_os_app_icon("PERF"), perf_init,
     perf_update, nullptr, perf_event, PERF_Q, 2, nullptr, 0,
     PERF_ACCENT, false},
#endif
#if POCKET_OS_APP_REGISTRY
    {"REGISTRY", "Registry inspector", pocket_os_app_icon("REGISTRY"), nullptr, registry_update,
     nullptr, registry_event, nullptr, 0, nullptr, 0, REGISTRY_ACCENT, false},
#endif
#if POCKET_OS_APP_LOG
    {"LOG", "Logging monitor", pocket_os_app_icon("LOG"), nullptr, log_update, nullptr,
     log_event, nullptr, 0, nullptr, 0, LOG_ACCENT, false},
#endif
#if POCKET_OS_APP_APPMGR
    {"APPMGR", "Application manager", pocket_os_app_icon("APPMGR"), nullptr, apps_update,
     nullptr, apps_event, nullptr, 0, nullptr, 0, APPMGR_ACCENT, false},
#endif
#if POCKET_OS_APP_THEME
    {"THEME", "Theme", pocket_os_app_icon("THEME"), nullptr, theme_update, nullptr,
     theme_event, nullptr, 0, nullptr, 0, THEME_ACCENT, false},
#endif
#if POCKET_OS_APP_ANIMATION
    {"ANIMATION", "Animation modes", pocket_os_app_icon("ANIMATION"), animation_init,
     animation_update, nullptr, animation_event, nullptr, 0,
     ANIMATION_SETTINGS, 1,
     ANIMATION_ACCENT, false},
#endif
#if POCKET_OS_APP_FOUNTAIN
    {"FOUNTAIN", "Icon fountain performance demo", pocket_os_app_icon("FOUNTAIN"),
     fountain_init, fountain_update, nullptr, nullptr, nullptr, 0,
     nullptr, 0, 0x3DD7, false},
#endif
#if POCKET_OS_APP_CONSOLE
    {"CONSOLE", "Kernel command interface", pocket_os_app_icon("CONSOLE"), nullptr,
     console_update, nullptr, console_event, CONSOLE_Q, 2, CONSOLE_SETTINGS, 1,
     CONSOLE_ACCENT, false},
#endif
#if POCKET_OS_APP_HELLO
    POCKET_OS_HELLO_WORLD_CATALOGUE_ENTRY,
#endif
#if POCKET_OS_APP_RAM
    {"RAM", "Live memory chip", pocket_os_app_icon("RAM"), nullptr,
     ram_update, nullptr, nullptr, nullptr, 0, nullptr, 0, RAM_ACCENT, false},
#endif
#if POCKET_OS_APP_FULLSCREEN
    {"FULLSCREEN", "Chrome-free full-screen frame", pocket_os_app_icon("FULLSCREEN"),
     nullptr, fullscreen_update, nullptr, nullptr, nullptr, 0, nullptr, 0,
     FULLSCREEN_ACCENT, false, true},
#endif
#if POCKET_OS_APP_DOMOTICA
    {"DOMOTICA", "Four-scene home lighting", pocket_os_app_icon("DOMOTICA"),
     nullptr, domotica_update, nullptr, domotica_event, nullptr, 0, nullptr, 0,
     DOMOTICA_ACCENT, false, false, PocketOSPermissionNetwork},
#endif
#if POCKET_OS_APP_APPSTORE
    {"APPSTORE", "Fetch bounded .pos script packages", pocket_os_app_icon("APPSTORE"),
     nullptr, appstore_update, nullptr, appstore_event, nullptr, 0, nullptr, 0,
     APPSTORE_ACCENT, false, false, PocketOSPermissionNetwork |
     PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite},
#endif
#if POCKET_OS_APP_FLAPPY
    {"FLAPPY", "PocketOS game-engine showcase", pocket_os_app_icon("FLAPPY"),
     flappy_init, flappy_update, flappy_exit, flappy_event, nullptr, 0, nullptr, 0,
     0xFFE0, false, true},
#endif
#if POCKET_OS_APP_POCKETCUBE
    POCKET_OS_POCKET_CUBE_CATALOGUE_ENTRY,
#endif
#if POCKET_OS_APP_TODO
    POCKET_OS_TODO_CATALOGUE_ENTRY,
#endif
#if POCKET_OS_APP_EVENTTX
    {"EVENTTX", "HelloEvent IPC producer", pocket_os_app_icon("EVENTTX"),
     nullptr, eventtx_update, nullptr, eventtx_event, nullptr, 0, nullptr, 0,
     EVENTTX_ACCENT, false, false, PocketOSPermissionSharedMemory},
#endif
#if POCKET_OS_APP_EVENTRX
    {"EVENTRX", "HelloEvent IPC consumer", pocket_os_app_icon("EVENTRX"),
     nullptr, eventrx_update, nullptr, nullptr, nullptr, 0, nullptr, 0,
     EVENTRX_ACCENT, false, false, PocketOSPermissionSharedMemory},
#endif
};
#endif
