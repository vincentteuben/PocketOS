//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - tab5 present profile
//

#pragma once
// Includes
#include "tab5_logic.h"
#include "pocketos/platform.h"

namespace tab5 {
// Single producer and single consumer on CPU0. A rejected or failed blit
// cannot leak a successful earlier frame; take() consumes the sample.
class PresentTelemetry {
    PocketOSPresentProfile latest_{};
    bool ready_ = false;

public:

    void begin() {
        ready_ = false;
        latest_ = {};
    }

    void finish( bool panel_owned, int rotation, PresentPath route, uint32_t rotate_us, uint32_t submit_us,
        uint32_t fence_us ) {
        if ( !rotation_ok( rotation ) || route == PresentPath::Rejected ) {
            begin();
            return;
        }

        using P = PocketOSPresentProfile;
        latest_ = {};
        latest_.valid_mask = P::Rotate | P::Submit;
        latest_.rotate_us = rotation ? rotate_us : 0;
        latest_.rotate_path = !rotation ? 0 : route == PresentPath::Accelerated ? 2 : 1;

        // esp_lcd_panel_draw_bitmap includes cache maintenance. With the
        // fallback provider it may also do a CPU copy. Neither can be
        // separately timed from this synchronous API: leave those bits out.
        latest_.submit_us = submit_us;

        if ( panel_owned ) {
            // Rotation already includes its own output writes; no additional
            // framebuffer copy into the driver's panel-owned page occurs.
            latest_.valid_mask |= P::Copy | P::Fence;
            latest_.copy_us = 0;
            latest_.fence_us = fence_us;
        }

        ready_ = true;
    }

    void work( uint32_t diff_us, uint32_t shadow_us, int32_t changed_pixels, size_t rotated_pixels ) {
        if ( !ready_ ) return;

        using P = PocketOSPresentProfile;
        latest_.valid_mask |= P::Diff | P::Shadow;
        latest_.diff_us = diff_us;
        latest_.shadow_us = shadow_us;
        latest_.changed_permille =
            changed_pixels < 0 ? -1 : int32_t( ( uint64_t( changed_pixels ) * 1000 + Pixels / 2 ) / Pixels );
        latest_.rotated_permille = int32_t( ( uint64_t( rotated_pixels ) * 1000 + Pixels / 2 ) / Pixels );
    }

    void skip( uint32_t diff_us ) {
        finish( true, 0, PresentPath::Software, 0, 0, 0 );
        work( diff_us, 0, 0, 0 );
        latest_.skipped = true;
    }

    bool take( PocketOSPresentProfile* out ) {
        if ( !ready_ || !out ) return false;
        *out = latest_;
        ready_ = false;
        return true;
    }
};
}
