//
//  ##### ##### #   # ##### #   #
//  #     #     ##  #   #    # #
//  ####  ####  # # #   #     #
//  #     #     #  ##   #    # #
//  #     ##### #   # ##### #   #
//
//  PocketOS - fenix - render probe
//

#pragma once
// Includes
#include <stdint.h>

namespace pocketos_fenix {
enum class RenderStage : uint8_t { Rasta, Kehmra, Fenix, ClearCopy };

// Coarse, optional caller-owned timing. Standalone RGB565 fixtures do not
// need PocketOS or a clock, and no timing call is added to the pixel loops.
struct RenderProbe {
    void* user = nullptr;
    uint32_t ( *clock )( void* ) = nullptr;
    void ( *record )( void*, RenderStage, uint32_t ) = nullptr;
};

class RenderScope {
    RenderProbe probe_;
    RenderStage stage_;
    uint32_t start_ = 0;

public:

    RenderScope( RenderProbe probe, RenderStage stage ) : probe_( probe ), stage_( stage ) {
        if ( probe_.clock && probe_.record ) start_ = probe_.clock( probe_.user );
    }

    ~RenderScope() {
        if ( probe_.clock && probe_.record )
            probe_.record( probe_.user, stage_, probe_.clock( probe_.user ) - start_ );
    }

    RenderScope( const RenderScope& ) = delete;

    RenderScope& operator=( const RenderScope& ) = delete;
};
}
