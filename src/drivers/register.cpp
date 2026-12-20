#include "pocketos/internal.h"

namespace pocketos {

// Driver registration is the compile-time policy point for target features.
// Individual drivers stay platform-neutral; pocket_os_settings.h decides which
// capabilities exist in this target's OS image.
void register_drivers(PocketOS& os) {
    auto* s = S(&os);
    size_t n = 0;

#if POCKET_OS_DRIVER_VIDEO
    s->drivers[n++] = {"VIDEO", "RGB565 video blitter", pocket_os_driver_icon("VIDEO"), driver_video_init, driver_video_update, 100};
#endif
#if POCKET_OS_DRIVER_AUDIO
    s->drivers[n++] = {"AUDIO", "Audio input/output", pocket_os_driver_icon("AUDIO"), driver_audio_init, driver_audio_update, 65};
#endif
#if POCKET_OS_DRIVER_INPUT
    s->drivers[n++] = {"INPUT", "Touch and buttons", pocket_os_driver_icon("INPUT"), driver_input_init, driver_input_update, 20};
#endif
#if POCKET_OS_DRIVER_SENSORS
    s->drivers[n++] = {"SENSORS", "IMU RTC power", pocket_os_driver_icon("SENSORS"), driver_sensors_init, driver_sensors_update, 20};
#endif
#if POCKET_OS_DRIVER_STORAGE
    s->drivers[n++] = {"STORAGE", "Persistent storage", pocket_os_driver_icon("STORAGE"), driver_storage_init, driver_storage_update, 500};
#endif
#if POCKET_OS_DRIVER_NETWORK
    s->drivers[n++] = {"NETWORK", "Network adapter", pocket_os_driver_icon("NETWORK"), driver_network_init, driver_network_update, 50};
#endif
#if POCKET_OS_DRIVER_SERIAL
    s->drivers[n++] = {"SERIAL", "Serial transport", pocket_os_driver_icon("SERIAL"), driver_serial_init, driver_serial_update, 5};
#endif

    s->driver_count = n;
}

} // namespace pocketos
