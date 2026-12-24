//
//   #### ##### #     #   #
//  #       #   #     #  #
//   ###    #   #     ###
//      #   #   #     #  #
//  ####  ##### ##### #   #
//
//  PocketOS - silk - home sound
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

namespace pocketos {

// A matched pair of short original Silk chimes. HOME descends, launch rises.
// Both clips share the original timbre, gain, attack and release. Their
// immutable storage outlives asynchronous PCM playback.
inline constexpr uint32_t home_sound_sample_rate = 16000;
inline constexpr size_t home_sound_frames = home_sound_sample_rate * 180 / 1000;

struct HomeSound {
    int16_t samples[home_sound_frames];
};


namespace home_sound_detail {
constexpr int32_t sine_q15( uint32_t phase ) {
    const int32_t half = static_cast<int32_t>( phase & 0x7fffu );

    // Smooth parabolic approximation of one sine half-wave, in Q15.
    const int32_t magnitude = ( 4 * half * ( 32768 - half ) ) / 32768;
    const int32_t correction = ( ( magnitude * magnitude / 32768 ) - magnitude ) * 9 / 40;
    const int32_t shaped = magnitude + correction;

    return ( phase & 0x8000u ) ? -shaped : shaped;
}

constexpr void synthesize( HomeSound& sound, bool opening ) {
    uint32_t phase = 0;
    uint32_t fifth = 0;
    constexpr int32_t frames = static_cast<int32_t>( home_sound_frames );
    constexpr int32_t attack = home_sound_sample_rate * 12 / 1000;

    for ( int32_t i = 0; i < frames; ++i ) {
        // Mirror the original cancel pitch contour for a gentle positive
        // confirmation. The descending contour is bit-for-bit unchanged.
        const int32_t remaining = 1024 * ( frames - 1 - i ) / ( frames - 1 );
        const int32_t curve = remaining * remaining;
        const int32_t pitch = 480 + 360 * ( opening ? 1024 * 1024 - curve : curve ) / ( 1024 * 1024 );
        const int32_t rise = i < attack ? 1024 * i / attack : 1024;
        const int32_t tail = i < attack ? 1024 : 1024 * ( frames - 1 - i ) / ( frames - 1 - attack );
        const int32_t envelope = rise * tail * tail / ( 1024 * 1024 );
        const int32_t voices = ( sine_q15( phase ) * 8200 + sine_q15( fifth ) * 3200 ) / 32768;

        sound.samples[i] = static_cast<int16_t>( voices * envelope / 1024 );
        phase += static_cast<uint32_t>( pitch ) * 65536u / home_sound_sample_rate;
        fifth += static_cast<uint32_t>( pitch ) * 98304u / home_sound_sample_rate;
    }
}

constexpr HomeSound compose( bool opening = false ) {
    HomeSound sound{};
    synthesize( sound, opening );
    return sound;
}
} // namespace home_sound_detail

#if defined( POCKET_OS_FREESTANDING )
// The pinned ATUM BOOT image has a tight byte budget. Synthesize once into
// zero-initialized memory rather than shipping either 5760-byte PCM blob in
// the WASM image. No heap/temporary clip allocation, no per-playback writes.
// Silk dispatches on the single Core thread; audio consumers can retain
// either buffer while the other sound is initialized or replayed.
inline const HomeSound& transition_sound( bool opening ) {
    static HomeSound sounds[2];
    static bool ready[2];
    const unsigned index = opening ? 1u : 0u;

    if ( !ready[index] ) {
        home_sound_detail::synthesize( sounds[index], opening );
        ready[index] = true;
    }

    return sounds[index];
}
#else
// Native targets retain constant-initialized clips in read-only storage, so
// memory-constrained hardware need not reserve an additional PCM RAM buffer.
inline constexpr HomeSound home_sound = home_sound_detail::compose( false );
inline constexpr HomeSound launch_sound = home_sound_detail::compose( true );

inline constexpr const HomeSound& transition_sound( bool opening ) {
    return opening ? launch_sound : home_sound;
}

static_assert( home_sound.samples[0] == 0 && home_sound.samples[home_sound_frames - 1] == 0 &&
        launch_sound.samples[0] == 0 && launch_sound.samples[home_sound_frames - 1] == 0,
    "Silk chimes must begin and end at silence" );
#endif

} // namespace pocketos
