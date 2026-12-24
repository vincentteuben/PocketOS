//
//  ####   ###  ##### ##### #   # #   # #   # #     #
//  #   # #   #   #     #   #   # ##  # #   # #     #
//  ####  #####   #     #   ##### # # # #   # #     #
//  #  #  #   #   #     #   #   # #  ## #   # #     #
//  #   # #   # #####   #   #   # #   #  ###  ##### #####
//
//  PocketOS - raith null - audio fill
//

#pragma once
// Includes
#include <stdint.h>
namespace pocketos {
// RAITH's desktop audio provider exposes free frames in its 4096-frame
// SDL queue. Refill to that watermark rather than producing only the most
// recent elapsed-frame count: the latter cannot prime an empty device and
// silently loses elapsed fractions, causing an underrun on scheduler jitter.
constexpr uint32_t desktop_audio_capacity = 4096;

constexpr uint32_t desktop_audio_fill( uint32_t available ) {
    return available < desktop_audio_capacity ? available : desktop_audio_capacity;
}

// Immediate source changes can happen between arbitrary sample positions.
// Blend from the last submitted stereo sample into the new clip for 128
// frames (~2.9 ms at 44.1 kHz). Never borrow the replaced clip.
class PcmEdgeRamp {
public:
    static constexpr int frames = 128;

    void begin( int16_t left, int16_t right ) {
        left_ = left;
        right_ = right;
        remaining_ = frames;
    }

    void apply( int16_t& left, int16_t& right ) {
        if ( !remaining_ ) return;
        --remaining_;

        const int weight = frames - remaining_;
        left = int16_t( ( int32_t( left_ ) * remaining_ + int32_t( left ) * weight ) / frames );
        right = int16_t( ( int32_t( right_ ) * remaining_ + int32_t( right ) * weight ) / frames );
    }

private:
    int16_t left_ = 0, right_ = 0;
    int remaining_ = 0;
};
}
