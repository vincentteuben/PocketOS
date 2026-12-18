#include "../src/apps/riddim/synth_v1.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace riddim;
using Buffer=std::array<int16_t,SynthV1::rate>;   // one second
static long energy(const int16_t* p,size_t n){long e=0;for(size_t i=0;i<n;++i)e+=std::labs(p[i]);return e;}
// Sum of absolute first differences: a cheap proxy for high-frequency content.
static long roughness(const int16_t* p,size_t n){long e=0;for(size_t i=1;i<n;++i)e+=std::labs(long(p[i])-p[i-1]);return e;}
static void play(SynthV1& s,Buffer& out,uint8_t note=48){s.reset();s.noteOn(note,100);s.render(out.data(),out.size());}
int main(){
    SynthV1 s;Buffer a{},b{};
    // The contract is usable through the base class.
    Instrument& instrument=s;
    // Idle synth renders exact silence.
    a.fill(7);s.render(a.data(),a.size());
    for(auto v:a)assert(v==0);
    assert(!s.active());
    // Note on sounds, deterministic across instances and repeated renders.
    instrument.noteOn(60,127);assert(s.active_voices()==1);
    s.render(a.data(),a.size());
    assert(energy(a.data(),a.size())>0);
    SynthV1 t;t.noteOn(60,127);t.render(b.data(),b.size());assert(a==b);
    play(s,a);play(s,b);assert(a==b);
    // Note off releases to exact silence after the release time.
    s.reset();s.params.release=0;s.noteOn(60,100);s.render(a.data(),800);
    instrument.noteOff(60);s.render(a.data(),a.size());
    assert(!s.active());
    for(size_t i=200;i<a.size();++i)assert(a[i]==0);
    // A long release still sounds after note off.
    s.reset();s.params.release=100;s.noteOn(60,100);s.render(a.data(),800);
    s.noteOff(60);s.render(a.data(),a.size());
    assert(s.active()&&energy(a.data()+8000,8000)>0);
    // allNotesOff releases every voice; reset silences immediately.
    s.reset();s.params=SynthV1Params{};s.params.release=0;
    for(uint8_t n:{48,52,55})s.noteOn(n,90);
    assert(s.active_voices()==3);
    instrument.allNotesOff();s.render(a.data(),a.size());assert(!s.active());
    s.noteOn(60,90);s.reset();assert(!s.active());
    s.render(a.data(),a.size());for(auto v:a)assert(v==0);
    // Polyphony is bounded; a fifth note steals a voice. Repeats reuse a voice.
    for(uint8_t n:{48,52,55,59,62})s.noteOn(n,100);
    assert(s.active_voices()==SynthV1::voices);
    s.reset();s.noteOn(60,100);s.noteOn(60,100);assert(s.active_voices()==1);
    // Velocity zero means note off; invalid notes are ignored.
    s.params.release=0;s.noteOn(60,0);s.render(a.data(),400);assert(!s.active());
    s.noteOn(128,100);assert(!s.active());
    // Velocity scales loudness.
    s.params=SynthV1Params{};
    s.reset();s.noteOn(48,127);s.render(a.data(),a.size());
    s.reset();s.noteOn(48,32);s.render(b.data(),b.size());
    assert(energy(a.data(),a.size())>2*energy(b.data(),b.size()));
    // Every oscillator differs, stays in range and is deterministic.
    Buffer wave[SynthV1Params::WaveCount];
    for(uint8_t w=0;w<SynthV1Params::WaveCount;++w){
        s.params.wave=w;play(s,wave[w]);play(s,b);
        assert(wave[w]==b&&energy(wave[w].data(),wave[w].size())>0);
        for(uint8_t o=0;o<w;++o)assert(wave[o]!=wave[w]);
    }
    s.params.wave=200;s.render(a.data(),10);assert(s.params.wave==SynthV1Params::Saw);
    // Lower cutoff removes high-frequency content from a saw.
    s.params=SynthV1Params{};s.params.resonance=0;s.params.cutoff=100;play(s,a);
    s.params.cutoff=20;play(s,b);
    assert(roughness(a.data(),a.size())>3*roughness(b.data(),b.size()));
    // Resonance changes the sound and stays bounded at its maximum.
    s.params.cutoff=40;s.params.resonance=0;play(s,a);
    s.params.resonance=100;play(s,b);
    assert(a!=b&&energy(b.data(),b.size())>energy(a.data(),a.size()));
    // Out-of-range parameters are clamped, not undefined.
    s.params.cutoff=255;s.params.attack=255;s.params.sustain=255;play(s,a);
    assert(s.params.cutoff==100&&s.params.sustain==100);
    // A slow attack starts quieter than a fast one.
    s.params=SynthV1Params{};s.params.attack=0;play(s,a);
    s.params.attack=100;play(s,b);
    assert(energy(a.data(),800)>4*energy(b.data(),800));
    // Sustain level controls the held level after decay.
    s.params=SynthV1Params{};s.params.decay=0;s.params.sustain=100;play(s,a);
    s.params.sustain=20;play(s,b);
    assert(energy(a.data()+8000,8000)>2*energy(b.data()+8000,8000));
    // Sustain zero ends the voice after attack and decay, even while held.
    s.params.sustain=0;s.params.attack=0;s.params.decay=0;play(s,a);
    assert(!s.active());
    // Hot chords saturate smoothly instead of wrapping.
    s.params=SynthV1Params{};s.params.resonance=100;s.reset();
    for(uint8_t n:{36,40,43,47})s.noteOn(n,127);
    s.render(a.data(),a.size());
    for(auto v:a)assert(v>-31000&&v<31000);
    // The response helper peaks near cutoff only with resonance.
    const float fc=SynthV1Params::cutoff_hz(50);
    assert(SynthV1Params::lowpass_gain(50,100,fc)>5&&SynthV1Params::lowpass_gain(50,0,fc)<0.6f);
    assert(SynthV1Params::cutoff_hz(0)>39&&SynthV1Params::cutoff_hz(100)<SynthV1::rate/2);
    std::puts("RIDDIM SYNTH V1 PASS");
}
