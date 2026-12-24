//
//   #### ####   ####
//  #     #   # #
//   ###  ####  #
//      # #  #  #
//  ####  #   #  ####
//
//  PocketOS - src - main
//

// Includes
#include "pocketos/pocket_os.h"

// ArduinoCore-mbed declares setup()/loop() with C linkage. Include its API
// before defining the shared entry points so the linker sees those symbols.
#if defined( ARDUINO_ARCH_MBED )
#include <Arduino.h>
#endif

// ============================================================================
// PocketOS application entry point
// ============================================================================
// Exactly one include and one OS instance.  Embedded targets expose Arduino's
// setup()/loop(); hosted targets expose a conventional main().
// ============================================================================

static PocketOSPlatform platform = pocket_os_platform_default();
#if defined( ARDUINO ) && defined( POCKETOS_DYNAMIC_INSTANCE ) && POCKETOS_DYNAMIC_INSTANCE
static PocketOS* pocket_os = nullptr;
#else
static PocketOS pocket_os( platform );
#endif

#if defined( ARDUINO )

#if defined( POCKETOS_DYNAMIC_INSTANCE ) && POCKETOS_DYNAMIC_INSTANCE
void setup() {
    if ( platform.reserve_memory && !platform.reserve_memory( platform.user ) ) {
        return;
    }

    pocket_os = new PocketOS( platform );
    if ( pocket_os ) pocket_os->init();
}

void loop() {
    if ( pocket_os )
        pocket_os->loop();
    else if ( platform.delay_ms )
        platform.delay_ms( platform.user, 1000 );
}
#else
void setup() {
    pocket_os.init();
}

void loop() {
    pocket_os.loop();
}
#endif

#else

int main() {
    if ( !pocket_os.init() ) {
        if ( platform.shutdown ) platform.shutdown( platform.user );
        return 1;
    }

    while ( !platform.should_quit || !platform.should_quit( platform.user ) ) {
        pocket_os.loop();
        if ( platform.delay_ms ) platform.delay_ms( platform.user, 1 );
    }

    if ( platform.shutdown ) platform.shutdown( platform.user );
    return 0;
}

#endif
