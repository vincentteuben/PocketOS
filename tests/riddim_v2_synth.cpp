//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim v2 synth
//

// Includes
#include "../src/apps/riddim/v2/synth_runtime.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace riddim::v2;

static bool silent( const StereoFrame* p, size_t n ) {
    for ( size_t i = 0; i < n; ++i )
        if ( p[i].left || p[i].right ) return false;
    return true;
}

static uint64_t energy( const StereoFrame* p, size_t n ) {
    uint64_t e = 0;

    for ( size_t i = 0; i < n; ++i ) {
        assert( p[i].left == p[i].right );
        assert( p[i].left >= -1073741824 && p[i].left < 1073741824 );
        e += p[i].left < 0 ? -int64_t( p[i].left ) : p[i].left;
    }

    return e;
}

int main() {
    SynthRuntime s, t;
    SynthPatch p{};

    p.envelope = { 0, 0, 1000, 10 };

    std::array<StereoFrame, 4096> a{}, b{};
    assert( s.noteOn( { 1 }, 48, 100, 0 ) == Result::Unavailable );

    for ( uint32_t rate : { 8000u, 16000u, 44100u, 48000u, 192000u } ) {
        assert( s.prepare( { rate }, p, 8 ) == Result::Ok );
        assert( t.prepare( { rate }, p, 8 ) == Result::Ok );
        s.render( a.data(), a.size() );
        assert( silent( a.data(), a.size() ) );
        assert( s.noteOn( { 1 }, 48, 100, 0 ) == Result::Ok );
        assert( t.noteOn( { 1 }, 48, 100, 0 ) == Result::Ok );
        assert( s.noteOn( { 1 }, 48, 100, 0 ) == Result::InUse );
        s.render( a.data(), a.size() );
        t.render( b.data(), 123 );
        t.render( b.data() + 123, b.size() - 123 );
        assert( energy( a.data(), a.size() ) > 0 );

        for ( size_t i = 0; i < a.size(); ++i )
            assert( a[i].left == b[i].left );

        assert( s.noteOn( { 2 }, 48, 100, 0 ) == Result::Ok );
        assert( s.activeVoices() == 2 );
        s.noteOff( { 1 }, 0 );
        s.render( a.data(), a.size() );
        assert( s.activeVoices() == 1 && !silent( a.data(), a.size() ) );
        s.releaseAll( 0 );
        s.render( a.data(), a.size() );
        assert( !s.active() );
        s.render( a.data(), a.size() );
        assert( silent( a.data(), a.size() ) );
        t.panic( 0 );
    }

    assert( s.prepare( { 44100 }, p, 2 ) == Result::Ok );

    for ( unsigned i = 1; i <= 3; ++i )
        assert( s.noteOn( { i }, 60, 100, 0 ) == Result::Ok );

    s.noteOff( { 1 }, 0 );
    s.render( a.data(), a.size() );
    assert( s.activeVoices() == 2 );
    s.noteOff( { 2 }, 0 );
    s.render( a.data(), a.size() );
    assert( s.activeVoices() == 1 );
    assert( s.prepare( { 44100 }, p, 2 ) == Result::Busy );
    s.panic( 0 );
    assert( s.prepare( { 0 }, p, 2 ) == Result::Invalid );
    assert( s.prepare( { 44100 }, p, 9 ) == Result::Invalid );
    assert( s.noteOn( {}, 60, 100, 0 ) == Result::Invalid );
    assert( s.noteOn( { 1 }, 60, 0, 0 ) == Result::Invalid );

    for ( auto w :
        { Waveform::Sine, Waveform::Triangle, Waveform::Saw, Waveform::Square, Waveform::Noise } ) {
        p.waveform = w;
        p.cutoff_hz = 20000;
        p.resonance_permille = 1000;
        assert( s.prepare( { 8000 }, p, 4 ) == Result::Ok );
        assert( s.noteOn( { 1 }, 48, 127, 0 ) == Result::Ok );
        s.render( a.data(), a.size() );
        assert( energy( a.data(), a.size() ) > 0 );
        s.panic( 0 );
    }

    p.waveform = Waveform::Saw;
    assert( s.prepare( { 8000 }, p, 4 ) == Result::Ok );
    assert( s.noteOn( { 1 }, 127, 127, 0 ) == Result::Unsupported );
    p.envelope.release_ms = 0;
    assert( s.prepare( { 44100 }, p, 4 ) == Result::Ok );
    assert( s.noteOn( { 1 }, 48, 100, 0 ) == Result::Ok );
    s.noteOff( { 1 }, 0 );
    assert( !s.active() );

    // Distinct filter settings affect the same deterministic oscillator.
    p.envelope = { 0, 0, 1000, 10 };
    p.waveform = Waveform::Saw;
    p.resonance_permille = 0;
    p.cutoff_hz = 200;
    assert( s.prepare( { 44100 }, p, 4 ) == Result::Ok );
    assert( s.noteOn( { 1 }, 72, 127, 0 ) == Result::Ok );
    s.render( a.data(), a.size() );
    s.panic( 0 );
    p.cutoff_hz = 10000;
    assert( s.prepare( { 44100 }, p, 4 ) == Result::Ok );
    assert( s.noteOn( { 1 }, 72, 127, 0 ) == Result::Ok );
    s.render( b.data(), b.size() );
    s.panic( 0 );
    assert( energy( b.data(), b.size() ) > energy( a.data(), a.size() ) * 2 );

    // Exact 10ms release at 48k; the tail has 480 frames, then silence.
    assert( s.prepare( { 48000 }, p, 4 ) == Result::Ok );
    assert( s.noteOn( { 1 }, 48, 100, 0 ) == Result::Ok );
    s.render( a.data(), 128 );
    s.noteOff( { 1 }, 128 );
    s.render( a.data(), 479 );
    assert( s.active() );
    s.render( a.data(), 1 );
    assert( !s.active() );
    s.render( a.data(), a.size() );
    assert( silent( a.data(), a.size() ) );
    std::puts( "RIDDIM V2 DUSHI SYNTH PASS" );
}
