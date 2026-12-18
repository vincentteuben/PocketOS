#pragma once
#include "instrument.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>

namespace riddim {
// SYNTH V1 parameters. All values are percent (0..100) except the wave.
struct SynthV1Params {
    enum Wave : uint8_t { Sine, Triangle, Saw, Square, Noise, WaveCount };
    uint8_t wave = Saw;
    uint8_t cutoff = 65;     // 40 Hz .. 7 kHz, exponential
    uint8_t resonance = 30;  // 0 = flat, 100 = strong peak (bounded Q)
    uint8_t attack = 5;      // 2 ms .. 2 s, quadratic
    uint8_t decay = 35;      // time from peak towards sustain
    uint8_t sustain = 60;    // level while held, percent of peak
    uint8_t release = 30;    // time from full level to silence after note off
    void sanitize() {
        if (wave >= WaveCount) wave = Saw;
        uint8_t* v[] = {&cutoff, &resonance, &attack, &decay, &sustain, &release};
        for (auto* p : v) if (*p > 100) *p = 100;
    }
    static float seconds(uint8_t percent) {
        const float p = (percent > 100 ? 100 : percent) / 100.0f;
        return 0.002f + 2.0f * p * p;
    }
    static float cutoff_hz(uint8_t percent) {
        return 40.0f * powf(175.0f, (percent > 100 ? 100 : percent) / 100.0f);
    }
    // Damping of the two-pole filter: 2 (no peak) down to 0.1 (Q = 10).
    static float damping(uint8_t percent) {
        return 2.0f - 1.9f * (percent > 100 ? 100 : percent) / 100.0f;
    }
    // Analog prototype magnitude, for drawing the response curve only.
    static float lowpass_gain(uint8_t cutoff_percent, uint8_t resonance_percent, float hz) {
        const float x = hz / cutoff_hz(cutoff_percent), k = damping(resonance_percent);
        const float a = 1.0f - x * x, b = k * x;
        return 1.0f / sqrtf(a * a + b * b);
    }
};

// SYNTH V1: polyphonic subtractive synth implementing the Instrument contract.
// Per voice: oscillator (band-limited saw/square) -> resonant 12 dB low-pass
// (zero-delay state-variable filter) -> ADSR amplifier. Mono S16 output.
// Deterministic for a given event order and render sizes; no heap, platform
// or GUI clock. Call events and render from the same thread.
class SynthV1 final : public Instrument {
public:
    static constexpr uint32_t rate = 16000;
    static constexpr unsigned voices = 4;
    SynthV1Params params;

    void noteOn(uint8_t note, uint8_t velocity) override {
        if (note > 127) return;
        if (!velocity) { noteOff(note); return; }
        Voice* v = nullptr;
        for (auto& x : voice_) if (x.stage != Idle && x.note == note) v = &x;
        if (!v) for (auto& x : voice_) if (x.stage == Idle) { v = &x; break; }
        if (!v) {
            // Steal the quietest releasing voice, otherwise the oldest one.
            for (auto& x : voice_)
                if (x.stage == Release && (!v || x.level < v->level)) v = &x;
            if (!v) for (auto& x : voice_) if (!v || x.age < v->age) v = &x;
        }
        if (v->stage == Idle || v->note != note) {
            *v = Voice{};
            v->noise = 0x9E3779B9u ^ (uint32_t(note) << 8) ^ ++serial_;
        }
        v->note = note;
        v->velocity = velocity > 127 ? 1.0f : velocity / 127.0f;
        v->dt = 440.0f * powf(2.0f, (int(note) - 69) / 12.0f) / rate;
        v->stage = Attack;
        v->age = ++serial_;
    }
    void noteOff(uint8_t note) override {
        for (auto& v : voice_)
            if (v.note == note && v.stage != Idle && v.stage != Release) v.stage = Release;
    }
    void allNotesOff() override {
        for (auto& v : voice_) if (v.stage != Idle) v.stage = Release;
    }
    // Immediate silence without release tails.
    void reset() { for (auto& v : voice_) v = Voice{}; serial_ = 0; }
    unsigned active_voices() const {
        unsigned n = 0;
        for (const auto& v : voice_) n += v.stage != Idle;
        return n;
    }
    bool active() const { return active_voices() != 0; }

    // Overwrite out[0..frames) with the mixed voices.
    void render(int16_t* out, size_t frames) {
        if (!out) return;
        params.sanitize();
        const float attack = 1.0f / (SynthV1Params::seconds(params.attack) * rate);
        const float sustain = params.sustain / 100.0f;
        const float decay = (1.0f - sustain) / (SynthV1Params::seconds(params.decay) * rate);
        const float release = 1.0f / (SynthV1Params::seconds(params.release) * rate);
        const float g = tanf(3.14159265f * SynthV1Params::cutoff_hz(params.cutoff) / rate);
        const float k = SynthV1Params::damping(params.resonance);
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        for (size_t i = 0; i < frames; ++i) {
            float mix = 0;
            for (auto& v : voice_) {
                if (v.stage == Idle) continue;
                const float env = envelope(v, attack, decay, sustain, release);
                const float x = oscillator(v);
                // Zero-delay-feedback state-variable low-pass (trapezoidal).
                const float v3 = x - v.ic2;
                const float v1 = a1 * v.ic1 + a2 * v3;
                const float v2 = v.ic2 + a2 * v.ic1 + a3 * v3;
                v.ic1 = 2 * v1 - v.ic1;
                v.ic2 = 2 * v2 - v.ic2;
                mix += v2 * env * v.velocity;
            }
            out[i] = to_s16(mix * 0.35f);
        }
    }

private:
    enum Stage : uint8_t { Idle, Attack, Decay, Sustain, Release };
    struct Voice {
        Stage stage = Idle;
        uint8_t note = 0;
        float velocity = 0, level = 0, phase = 0, dt = 0, ic1 = 0, ic2 = 0;
        uint32_t noise = 1, age = 0;
    };
    static float envelope(Voice& v, float attack, float decay, float sustain, float release) {
        switch (v.stage) {
        case Attack:
            v.level += attack;
            if (v.level >= 1) { v.level = 1; v.stage = Decay; }
            break;
        case Decay:
            v.level -= decay;
            if (v.level <= sustain) { v.level = sustain; v.stage = sustain > 0 ? Sustain : Idle; }
            break;
        case Sustain:
            v.level = sustain;
            break;
        case Release:
            v.level -= release;
            if (v.level <= 0) { v.level = 0; v.stage = Idle; }
            break;
        case Idle:
            break;
        }
        return v.level;
    }
    // Polynomial band-limited step correction for saw and square edges.
    static float blep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1; }
        if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
        return 0;
    }
    float oscillator(Voice& v) const {
        const float p = v.phase, dt = v.dt;
        v.phase += dt;
        if (v.phase >= 1) v.phase -= 1;
        switch (params.wave) {
        case SynthV1Params::Sine: return sinf(6.28318531f * p);
        case SynthV1Params::Triangle: return 4 * fabsf(p - 0.5f) - 1;
        case SynthV1Params::Square: {
            float q = p + 0.5f;
            if (q >= 1) q -= 1;
            return (p < 0.5f ? 1.0f : -1.0f) + blep(p, dt) - blep(q, dt);
        }
        case SynthV1Params::Noise:
            v.noise ^= v.noise << 13; v.noise ^= v.noise >> 17; v.noise ^= v.noise << 5;
            return int32_t(v.noise >> 8) / 8388608.0f - 1.0f;
        default: return 2 * p - 1 - blep(p, dt);
        }
    }
    // Smooth saturation keeps chords and resonance peaks inside S16.
    static int16_t to_s16(float x) {
        if (!(x == x)) return 0;
        if (x > 3) x = 3;
        if (x < -3) x = -3;
        const float y = x * (27 + x * x) / (27 + 9 * x * x);
        return int16_t(lrintf(y * 30000.0f));
    }
    Voice voice_[voices]{};
    uint32_t serial_ = 0;
};
}
