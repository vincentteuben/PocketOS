//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - register
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {

// Services are selected independently from drivers.  A target can therefore
// expose only the semantic layer it needs (for example VIDEO + THEME + one app
// in a screenshot renderer).
void register_services( PocketOS& os ) {
    auto* s = S( &os );
    size_t n = 0;

#if POCKET_OS_SERVICE_VIDEO
    s->services[n++] = ServiceDescriptor{ "VIDEO", "Video telemetry", pocket_os_service_icon( "VIDEO" ),
        service_video_init, service_video_update, 20 };
#endif
#if POCKET_OS_SERVICE_DATETIME
    s->services[n++] = ServiceDescriptor{ "DATETIME", "Date and time", pocket_os_service_icon( "DATETIME" ),
        service_datetime_init, service_datetime_update, 200 };
#endif
#if POCKET_OS_SERVICE_ORIENTATION
    s->services[n++] = ServiceDescriptor{ "ORIENT", "Orientation", pocket_os_service_icon( "ORIENT" ),
        service_orientation_init, service_orientation_update, 20 };
#endif
#if POCKET_OS_SERVICE_POWER
    s->services[n++] = ServiceDescriptor{ "POWER", "Power state", pocket_os_service_icon( "POWER" ),
        service_power_init, service_power_update, 250 };
#endif
#if POCKET_OS_SERVICE_STORAGE
    s->services[n++] = ServiceDescriptor{ "STORAGE", "Storage state", pocket_os_service_icon( "STORAGE" ),
        service_storage_init, service_storage_update, 500 };
#endif
#if POCKET_OS_SERVICE_NETWORK
    s->services[n++] = ServiceDescriptor{ "NETWORK", "Network service", pocket_os_service_icon( "NETWORK" ),
        service_network_init, service_network_update, 50 };
#endif
#if POCKET_OS_SERVICE_AUDIO
    s->services[n++] = ServiceDescriptor{ "AUDIO", "Audio service", pocket_os_service_icon( "AUDIO" ),
        service_audio_init, service_audio_update, 10 };
#endif
#if POCKET_OS_SERVICE_THEME
    s->services[n++] = ServiceDescriptor{ "THEME", "Theme service", pocket_os_service_icon( "THEME" ),
        service_theme_init, service_theme_update, 25 };
#endif
#if POCKET_OS_SERVICE_LOGGING
    s->services[n++] = ServiceDescriptor{ "LOG", "Logging service", pocket_os_service_icon( "LOG" ),
        service_logging_init, service_logging_update, 10 };
#endif
#if POCKET_OS_SERVICE_INPUT
    s->services[n++] = ServiceDescriptor{ "INPUT", "Input state", pocket_os_service_icon( "INPUT" ),
        service_input_init, service_input_update, 20 };
#endif

    s->service_count = n;
}

} // namespace pocketos
