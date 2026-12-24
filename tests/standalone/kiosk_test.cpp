//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - standalone - kiosk test
//

// RC1 kiosk smoke, original assertions preserved.
// Includes
#include "pocketos/internal.h"
#include <cstring>
PocketOSPlatform pocket_os_platform_null();

int main() {
    PocketOS os( pocket_os_platform_null() );
    if ( !os.init() ) return 1;
    if ( os.state_->app_count != 1 ) return 2;
    if ( std::strcmp( os.state_->apps[0].id, "HELLO" ) != 0 ) return 3;
    if ( os.state_->silk.view().silk_enabled || os.state_->silk.view().title_bar_on ) return 4;
    os.loop();
    return 0;
}
