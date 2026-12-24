//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - synth runtime
//

#pragma once
// Includes
#include "validation.h"
#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#endif

// DSP adapted from Team Dushi (Michel / mvdlinde74), SYNTH V1,
// PocketOS PR #23, 2751b42837f8a23e652af2b822481953a48949a6, MIT.
// PolyBLEP oscillators, trapezoidal state-variable lowpass and soft saturation
// retain the Dushi design; V2 changes voice identity, units and sample rate.
namespace riddim::v2 {
class SynthRuntime final : public InstrumentRuntime {
public:
    static constexpr unsigned max_voices = 8;

    Result prepare( AudioFormat format, const SynthPatch& patch, unsigned voices ) {
        if ( !validRate( format.sample_rate ) || !validSynth( patch ) || !voices || voices > max_voices )
            return Result::Invalid;
        if ( active() ) return Result::Busy;
        rate_ = format.sample_rate;
        patch_ = patch;
        count_ = voices;

        const float fc = fminf( float( patch.cutoff_hz ), 0.45f * rate_ );
        const float g = tanf( pi * fc / rate_ );
        const float k = damping( patch.resonance_permille );

        a1_ = 1.0f / ( 1.0f + g * ( g + k ) );
        a2_ = g * a1_;
        a3_ = g * a2_;
        attack_ = frames( patch.envelope.attack_ms );
        decay_ = frames( patch.envelope.decay_ms );
        release_ = frames( patch.envelope.release_ms );
        sustain_ = patch.envelope.sustain_permille / 1000.0f;
        panic( 0 );
        return Result::Ok;
    }

    static float damping( uint16_t resonance ) { return 2.0f - 1.9f * resonance / 1000.0f; }

    static float response( const SynthPatch& p, float hz, uint32_t rate ) {
        const float x = hz / fminf( float( p.cutoff_hz ), 0.45f * rate );
        const float a = 1.0f - x * x, b = damping( p.resonance_permille ) * x;
        return 1.0f / sqrtf( a * a + b * b );
    }

    RenderMode mode() const override { return RenderMode::LocalPCM; }

    Result noteOn( VoiceId id, uint8_t pitch, uint8_t velocity, Frame ) override {
        if ( !id || pitch > 127 || !velocity || velocity > 127 ) return Result::Invalid;
        if ( !count_ ) return Result::Unavailable;

        const float dt = 440.0f * powf( 2.0f, ( int( pitch ) - 69 ) / 12.0f ) / rate_;
        if ( dt >= 0.5f && patch_.waveform != Waveform::Noise ) return Result::Unsupported;

        Voice* slot = nullptr;

        for ( unsigned i = 0; i < count_; ++i ) {
            auto& v = voice_[i];
            if ( v.stage != Idle && v.id == id ) return Result::InUse;
            if ( !slot && v.stage == Idle ) slot = &v;
        }

        if ( !slot ) {
            slot = &voice_[0];
            for ( unsigned i = 1; i < count_; ++i ) {
                auto& v = voice_[i];
                if ( v.age < slot->age || ( v.age == slot->age && v.id.value < slot->id.value ) ) slot = &v;
            }
        }

        *slot = Voice{};
        slot->id = id;
        slot->age = ++serial_;
        slot->noise = 0x9E3779B9u ^ ( uint32_t( pitch ) << 8 ) ^ id.value;
        if ( !slot->noise ) slot->noise = 1;
        slot->dt = fminf( dt, 0.499f );
        slot->velocity = velocity / 127.0f;
        segment( *slot, Attack, 1.0f, attack_ );
        return Result::Ok;
    }

    void noteOff( VoiceId id, Frame ) override {
        for ( auto& v : voice_ )
            if ( v.id == id && v.stage != Idle && v.stage != Release ) segment( v, Release, 0, release_ );
    }

    void releaseAll( Frame when ) override {
        for ( auto& v : voice_ )
            if ( v.stage != Idle ) noteOff( v.id, when );
    }

    void panic( Frame ) override {
        for ( auto& v : voice_ )
            v = Voice{};
        serial_ = 0;
    }

    bool active() const override { return activeVoices() != 0; }

    unsigned activeVoices() const {
        unsigned n = 0;

        for ( const auto& v : voice_ )
            n += v.stage != Idle;

        return n;
    }

    // Player splits at event frames; when is a timestamp, not a local queue.
    void render( StereoFrame* out, size_t n ) override {
        if ( !out ) return;
        for ( size_t i = 0; i < n; ++i ) {
            float mix = 0;

            for ( unsigned j = 0; j < count_; ++j ) {
                auto& v = voice_[j];
                if ( v.stage == Idle ) continue;

                const float env = envelope( v );
                if ( v.stage == Idle ) continue;

                const float x = oscillator( v );
                const float v3 = x - v.ic2, v1 = a1_ * v.ic1 + a2_ * v3, v2 = v.ic2 + a2_ * v.ic1 + a3_ * v3;

                v.ic1 = 2 * v1 - v.ic1;
                v.ic2 = 2 * v2 - v.ic2;
                mix += v2 * env * v.velocity;
            }

            const int32_t pcm = to_q30( mix * 0.35f );
            out[i] = { pcm, pcm };
        }
    }

private:
    static constexpr float pi = 3.14159265358979323846f;

    enum Stage : uint8_t { Idle, Attack, Decay, Sustain, Release };

    struct Voice {
        Stage stage = Idle;
        VoiceId id{};
        uint64_t age = 0;
        uint32_t noise = 1, remaining = 0;
        float velocity = 0, level = 0, target = 0, delta = 0, phase = 0, dt = 0, ic1 = 0, ic2 = 0;
    };

    uint32_t frames( uint16_t ms ) const { return uint32_t( ( uint64_t( ms ) * rate_ + 999 ) / 1000 ); }

    void segment( Voice& v, Stage stage, float target, uint32_t duration ) {
        v.stage = stage;
        v.target = target;
        v.remaining = duration;
        v.delta = duration ? ( target - v.level ) / duration : 0;

        if ( !duration ) {
            v.level = target;
            advance( v );
        }
    }

    void advance( Voice& v ) {
        switch ( v.stage ) {
        case Attack:
            segment( v, Decay, sustain_, decay_ );
            break;
        case Decay:
            v.stage = sustain_ > 0 ? Sustain : Idle;
            break;
        case Release:
            v = Voice{};
            break;
        default:
            break;
        }
    }

    float envelope( Voice& v ) {
        if ( v.remaining ) {
            v.level += v.delta;
            if ( !--v.remaining ) {
                v.level = v.target;
                advance( v );
            }
        }
        return v.level;
    }

    static float blep( float t, float dt ) {
        if ( t < dt ) {
            t /= dt;
            return t + t - t * t - 1;
        }

        if ( t > 1 - dt ) {
            t = ( t - 1 ) / dt;
            return t * t + t + t + 1;
        }

        return 0;
    }

    float oscillator( Voice& v ) const {
        const float p = v.phase, dt = v.dt;
        v.phase += dt;
        if ( v.phase >= 1 ) v.phase -= 1;

        switch ( patch_.waveform ) {
        case Waveform::Sine:
            return sinf( 2 * pi * p );
        case Waveform::Triangle:
            return 4 * fabsf( p - 0.5f ) - 1;
        case Waveform::Square: {
            float q = p + 0.5f;
            if ( q >= 1 ) q -= 1;
            return ( p < 0.5f ? 1.0f : -1.0f ) + blep( p, dt ) - blep( q, dt );
        }
        case Waveform::Noise:
            v.noise ^= v.noise << 13;
            v.noise ^= v.noise >> 17;
            v.noise ^= v.noise << 5;
            return int32_t( v.noise >> 8 ) / 8388608.0f - 1.0f;
        default:
            return 2 * p - 1 - blep( p, dt );
        }
    }

    static int32_t to_q30( float x ) {
        if ( !( x == x ) ) return 0;
        x = fmaxf( -3.0f, fminf( 3.0f, x ) );

        const float y = x * ( 27 + x * x ) / ( 27 + 9 * x * x );
        return int32_t( y * 1073741760.0f );
    }

    SynthPatch patch_{};
    uint32_t rate_ = 0, attack_ = 0, decay_ = 0, release_ = 0;
    unsigned count_ = 0;
    uint64_t serial_ = 0;
    float a1_ = 0, a2_ = 0, a3_ = 0, sustain_ = 0;
    Voice voice_[max_voices]{};
};
}
