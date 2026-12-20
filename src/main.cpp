#include "pocketos/pocket_os.h"

// ============================================================================
// PocketOS application entry point
// ============================================================================
// Exactly one include and one OS instance.  Embedded targets expose Arduino's
// setup()/loop(); hosted targets expose a conventional main().
// ============================================================================

static PocketOSPlatform platform = pocket_os_platform_default();
static PocketOS pocket_os(platform);

#if defined(ARDUINO)

void setup() { pocket_os.init(); }
void loop()  { pocket_os.loop(); }

#else

int main() {
    if (!pocket_os.init()) {
        if (platform.shutdown) platform.shutdown(platform.user);
        return 1;
    }

    while (!platform.should_quit || !platform.should_quit(platform.user)) {
        pocket_os.loop();
        if (platform.delay_ms) platform.delay_ms(platform.user, 1);
    }
    if (platform.shutdown) platform.shutdown(platform.user);
    return 0;
}

#endif
