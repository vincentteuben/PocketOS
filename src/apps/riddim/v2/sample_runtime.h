//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - sample runtime
//

#pragma once
// Includes
#include "validation.h"
#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#endif

namespace riddim::v2 {
struct PcmAsset {
    const int16_t* samples = nullptr;
    uint32_t frames = 0, rate = 0;
    uint8_t channels = 0;
};

// Calculate peak on the *exclusive* marker interval across all channels.
// Widen before abs so the valid PCM16 value -32768 cannot overflow.
inline uint32_t samplePeak( const PcmAsset& a, uint32_t start, uint32_t end ) {
    if ( !a.samples || !a.channels || a.channels > 2 || start >= end || end > a.frames ) return 0;

    uint32_t peak = 0;

    for ( size_t i = size_t( start ) * a.channels; i < size_t( end ) * a.channels; ++i ) {
        const int32_t v = a.samples[i];
        const uint32_t magnitude = uint32_t( v < 0 ? -v : v );
        if ( magnitude > peak ) peak = magnitude;
    }

    return peak;
}

inline int16_t sampleGainForPeak( uint32_t peak, uint32_t target ) {
    if ( !peak || !target ) return 0; // silence stays silent

    // Floor instead of rounding up: normalized PCM does not exceed target.
    const float db = floorf( 2000.f * log10f( float( target ) / float( peak ) ) );
    return db < sample_gain_min ? sample_gain_min : db > sample_gain_max ? sample_gain_max : int16_t( db );
}

inline float sampleAmplitude( int16_t gain ) {
    return powf( 10.f, gain / 2000.f );
}

inline int16_t scaleSample( int16_t sample, float gain ) {
    const float value = sample * gain;
    return value >= 32767.f ? 32767 : value <= -32768.f ? -32768 : int16_t( value );
}

struct WavInfo {
    uint32_t frames = 0, rate = 0;
    uint8_t channels = 0;
    size_t data_offset = 0;
};

inline uint16_t wav16( const uint8_t* p ) {
    return uint16_t( p[0] ) | ( uint16_t( p[1] ) << 8 );
}

inline uint32_t wav32( const uint8_t* p ) {
    return uint32_t( wav16( p ) ) | ( uint32_t( wav16( p + 2 ) ) << 16 );
}

inline bool wavTag( const uint8_t* p, const char* s ) {
    return p[0] == uint8_t( s[0] ) && p[1] == uint8_t( s[1] ) && p[2] == uint8_t( s[2] ) &&
        p[3] == uint8_t( s[3] );
}

// Bounded PCM16 RIFF/WAVE parser; unknown chunks and odd-byte padding are
// handled, duplicate fmt/data and truncated/inconsistent streams rejected.
inline Result inspectWav( const uint8_t* data, size_t size, WavInfo& out ) {
    if ( !data || size < 12 || !wavTag( data, "RIFF" ) || !wavTag( data + 8, "WAVE" ) )
        return Result::Invalid;

    const uint64_t end64 = uint64_t( wav32( data + 4 ) ) + 8;
    if ( end64 > size || end64 < 12 ) return Result::Invalid;

    const size_t end = size_t( end64 );
    size_t pos = 12, offset = 0;
    uint32_t bytes = 0, rate = 0;
    uint16_t channels = 0, align = 0;
    bool format = false, found = false;

    while ( pos < end ) {
        if ( end - pos < 8 ) return Result::Invalid;

        const uint32_t n = wav32( data + pos + 4 );
        const uint64_t next64 = uint64_t( pos ) + 8 + n + ( n & 1u );

        if ( next64 > end ) return Result::Invalid;

        const uint8_t* chunk = data + pos + 8;

        if ( wavTag( data + pos, "fmt " ) ) {
            if ( format || n < 16 ) return Result::Invalid;
            if ( wav16( chunk ) != 1 || wav16( chunk + 14 ) != 16 ) return Result::Unsupported;
            channels = wav16( chunk + 2 );
            rate = wav32( chunk + 4 );
            align = wav16( chunk + 12 );
            if ( ( channels != 1 && channels != 2 ) || !validRate( rate ) ) return Result::Unsupported;
            if ( align != channels * 2 || wav32( chunk + 8 ) != rate * align ) return Result::Invalid;
            format = true;
        } else if ( wavTag( data + pos, "data" ) ) {
            if ( found ) return Result::Invalid;
            found = true;
            offset = pos + 8;
            bytes = n;
        }

        pos = size_t( next64 );
    }

    if ( !format || !found || !bytes || bytes % align ) return Result::Invalid;
    out = { bytes / align, rate, uint8_t( channels ), offset };
    return Result::Ok;
}

inline Result decodeWav( const uint8_t* data, size_t size, int16_t* output, size_t capacity, WavInfo& info ) {
    WavInfo w{};
    const auto r = inspectWav( data, size, w );

    if ( r != Result::Ok ) return r;

    const uint64_t count = uint64_t( w.frames ) * w.channels;
    if ( !output || count > capacity ) return Result::Capacity;

    for ( size_t n = 0; n < size_t( count ); ++n ) {
        const uint16_t value = wav16( data + w.data_offset + n * 2 );
        output[n] = int16_t( value < 0x8000 ? int32_t( value ) : int32_t( value ) - 65536 );
    }

    info = w;
    return Result::Ok;
}

class SampleRuntime final : public InstrumentRuntime {
public:

    Result prepare( AudioFormat format, const SamplePatch& patch, const Sample& meta, const PcmAsset& asset,
        unsigned voices ) {
        if ( active() ) return Result::Busy;
        if ( !validRate( format.sample_rate ) || !validSamplePatch( patch, meta ) || !asset.samples ||
            asset.frames != meta.frames || asset.rate != meta.sample_rate ||
            asset.channels != meta.channels || !voices || voices > 8 )
            return Result::Invalid;

        patch_ = patch;
        asset_ = asset;
        rate_ = format.sample_rate;
        count_ = voices;
        gain_ = sampleAmplitude( patch.gain_centidb );
        release_ = uint32_t( ( uint64_t( patch.release_ms ) * rate_ + 999 ) / 1000 );
        panic( 0 );
        return Result::Ok;
    }

    RenderMode mode() const override { return RenderMode::LocalPCM; }

    Result noteOn( VoiceId id, uint8_t pitch, uint8_t velocity, Frame ) override {
        if ( !id || pitch > 127 || !velocity || velocity > 127 ) return Result::Invalid;
        if ( !count_ ) return Result::Unavailable;

        Voice* slot = nullptr;

        for ( unsigned n = 0; n < count_; ++n ) {
            auto& v = voices_[n];
            if ( v.id == id ) return Result::InUse;
            if ( !slot && !v.id ) slot = &v;
        }

        if ( !slot ) {
            slot = &voices_[0];
            for ( unsigned n = 1; n < count_; ++n )
                if ( voices_[n].age < slot->age ) slot = &voices_[n];
        }

        *slot = {};
        slot->id = id;
        slot->age = ++serial_;
        slot->position = patch_.start_frame;
        slot->step = double( asset_.rate ) / rate_ *
            powf( 2.0f, ( int( pitch ) - patch_.root_note + patch_.pitch_semitones ) / 12.0f );
        slot->volume = gain_ * velocity / 127.0f;
        return Result::Ok;
    }

    void noteOff( VoiceId id, Frame ) override {
        if ( patch_.mode == SampleMode::OneShot ) return;
        for ( auto& v : voices_ )
            if ( v.id == id && !v.releasing ) {
                if ( !release_ )
                    v = {};
                else {
                    v.releasing = true;
                    v.remaining = release_;
                }
            }
    }

    void releaseAll( Frame when ) override {
        for ( auto& v : voices_ )
            if ( v.id ) noteOff( v.id, when );
    }

    void panic( Frame ) override {
        for ( auto& v : voices_ )
            v = {};
        serial_ = 0;
    }

    bool active() const override {
        for ( const auto& v : voices_ )
            if ( v.id ) return true;
        return false;
    }

    void render( StereoFrame* out, size_t n ) override {
        if ( !out ) return;
        for ( size_t i = 0; i < n; ++i ) {
            double l = 0, r = 0;

            for ( unsigned j = 0; j < count_; ++j ) {
                auto& v = voices_[j];
                if ( !v.id ) continue;

                const uint32_t frame = uint32_t( v.position );
                const uint32_t next = frame + 1 < patch_.end_frame ? frame + 1
                    : patch_.mode == SampleMode::Loop              ? patch_.start_frame
                                                                   : frame;
                const double frac = v.position - frame;
                const double amp =
                    v.volume * ( v.releasing ? double( v.remaining ) / release_ : 1.0 ) * 32768.0;
                const size_t a = size_t( frame ) * asset_.channels, b = size_t( next ) * asset_.channels;
                const unsigned right = asset_.channels - 1;

                l += ( asset_.samples[a] + ( asset_.samples[b] - asset_.samples[a] ) * frac ) * amp;
                r += ( asset_.samples[a + right] +
                         ( asset_.samples[b + right] - asset_.samples[a + right] ) * frac ) *
                    amp;
                v.position += v.step;

                if ( v.releasing && !--v.remaining ) {
                    v = {};
                    continue;
                }

                if ( v.position >= patch_.end_frame ) {
                    if ( patch_.mode == SampleMode::Loop )
                        v.position = patch_.start_frame +
                            fmod( v.position - patch_.start_frame,
                                double( patch_.end_frame - patch_.start_frame ) );
                    else
                        v = {};
                }
            }

            out[i] = { clamp( l ), clamp( r ) };
        }
    }

private:

    struct Voice {
        VoiceId id{};
        uint64_t age = 0;
        double position = 0, step = 0;
        float volume = 0;
        uint32_t remaining = 0;
        bool releasing = false;
    };

    static int32_t clamp( double x ) {
        return x >= 1073741823.0 ? 1073741823 : x <= -1073741824.0 ? -1073741824 : int32_t( x );
    }

    SamplePatch patch_{};
    PcmAsset asset_{};
    unsigned count_ = 0;
    uint32_t rate_ = 0, release_ = 0;
    float gain_ = 1;
    uint64_t serial_ = 0;
    Voice voices_[8]{};
};
} // namespace riddim::v2
