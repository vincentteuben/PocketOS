//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - hosted pcm
//

// Standalone SDL PCM regression: no PocketOS or ATUM dependencies.
// Includes
#include <SDL3/SDL.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <ctime>

static bool conversion() {
    const SDL_AudioSpec src{ SDL_AUDIO_S16, 2, 48000 };
    const SDL_AudioSpec dst{ SDL_AUDIO_F32, 1, 48000 };
    SDL_AudioStream* stream = SDL_CreateAudioStream( &src, &dst );

    if ( !stream ) return false;

    std::array<Sint16, 2048> input{};
    input.fill( 8192 );

    std::array<float, 1024> output{};
    const bool ok = SDL_SetAudioStreamGain( stream, 0.5f ) &&
        SDL_PutAudioStreamData( stream, input.data(), static_cast<int>( sizeof input ) ) &&
        SDL_FlushAudioStream( stream ) &&
        SDL_GetAudioStreamData( stream, output.data(), static_cast<int>( sizeof output ) ) ==
            static_cast<int>( sizeof output );
    bool valid = ok;

    for ( float sample : output )
        valid = valid && std::isfinite( sample ) && std::abs( sample - 0.125f ) < 0.002f;

    SDL_DestroyAudioStream( stream );
    return valid;
}

static bool playback() {
    const SDL_AudioSpec spec{ SDL_AUDIO_S16, 2, 48000 };
    SDL_AudioStream* stream =
        SDL_OpenAudioDeviceStream( SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr );

    if ( !stream ) return false;

    bool ok = SDL_ResumeAudioStreamDevice( stream );
    std::array<Sint16, 2048> input{};

    input.fill( 8192 );

    unsigned written = 0;

    for ( unsigned i = 0; ok && i < 120; ++i ) {
        const auto now = std::time( nullptr );
        std::tm utc{};

        ok = gmtime_r( &now, &utc ) != nullptr;
        ok = ok && SDL_SetAudioStreamGain( stream, float( i % 11 ) / 10.0f );

        const int queued = SDL_GetAudioStreamQueued( stream );

        if ( queued < 0 ) {
            ok = false;
            break;
        }

        if ( queued < 8192 ) {
            const unsigned frames = 1 + ( i * 137 ) % 1024;
            ok = ok && SDL_PutAudioStreamData( stream, input.data(), int( frames * 4 ) );
            written += frames;
        }

        SDL_Delay( 5 );
    }

    ok = ok && written > 4096 && SDL_FlushAudioStream( stream );

    for ( unsigned i = 0; ok && i < 200 && SDL_GetAudioStreamQueued( stream ) > 0; ++i )
        SDL_Delay( 5 );

    ok = ok && SDL_GetAudioStreamQueued( stream ) == 0;
    SDL_DestroyAudioStream( stream );
    return ok;
}

int main() {
    if ( !SDL_Init( SDL_INIT_AUDIO ) ) {
        std::fprintf( stderr, "SDL init: %s\n", SDL_GetError() );
        return 1;
    }

    const bool converted = conversion();
    const bool played = playback();

    SDL_Quit();
    std::printf( "PCM conversion: %s | dummy playback and drain: %s\n", converted ? "PASS" : "FAIL",
        played ? "PASS" : "FAIL" );
    return converted && played ? 0 : 1;
}
