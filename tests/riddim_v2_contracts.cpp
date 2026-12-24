//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim v2 contracts
//

// Includes
#include "../src/apps/riddim/v2/validation.h"
#include "../src/apps/riddim/song.h" // both versions must coexist
#include <cassert>
#include <cstdio>
#include <type_traits>
#include <initializer_list>

using namespace riddim::v2;

static_assert( std::is_abstract<Song>::value, "Song is a contract" );
static_assert( !std::is_convertible<SampleId, InstrumentId>::value, "typed IDs" );
static_assert( ticks_per_step * 16 == ticks_per_quarter * 4, "4/4 bar" );

namespace {
// A static, SDK-independent fixture exercising the public SongView interface.
// Deliberately mutable test data lets us inject malformed snapshots.
class Fixture final : public SongView {
public:
    Limits profile{};
    Name title{};
    uint16_t tempo = 150;
    Master mix{};
    Channel channels[3]{};
    Instrument instruments[3]{};
    Sample samples[1]{};
    Pattern patterns[2]{};
    Event events[3]{};
    OrderEntry order[3]{};
    size_t n_channels = 3, n_instruments = 3, n_samples = 1, n_patterns = 2, n_events = 3, n_order = 3;

    Fixture() {
        assert( title.assign( "My Beat" ) );
        samples[0].id = { 7 };
        assert( samples[0].name.assign( "Kick" ) );
        assert( samples[0].asset.assign( "kick.wav" ) );
        samples[0].frames = 24000;

        for ( size_t i = 0; i < 3; ++i ) {
            instruments[i].id = { uint32_t( 10 + i ) };
            assert( instruments[i].name.assign( "Instrument" ) );
            channels[i].id = { uint32_t( 20 + i ) };
            assert( channels[i].name.assign( "Channel" ) );
            channels[i].instrument = instruments[i].id;
        }

        instruments[1].type = InstrumentType::Bank;
        assert( instruments[1].bank.bank.assign( "GM" ) );
        instruments[2].type = InstrumentType::Sample;
        instruments[2].sample.sample = samples[0].id;
        instruments[2].sample.end_frame = samples[0].frames;
        patterns[0].id = { 100 };
        assert( patterns[0].name.assign( "Intro" ) );
        patterns[1].id = { 200 };
        assert( patterns[1].name.assign( "Drop" ) );
        events[0].channel = channels[0].id;
        events[0].pitch = 0; // legal MIDI note
        events[1].channel = channels[1].id;
        events[1].pitch = 127;
        events[2] = { channels[0].id, 24, EventType::Release, 0, 0, 0 };
        order[0] = { patterns[0].id, 2 };
        order[1] = { patterns[1].id, 4 };
        order[2] = { patterns[0].id, 2 }; // shared pattern reference
    }

    Limits limits() const override { return profile; }

    Name name() const override { return title; }

    uint16_t bpm() const override { return tempo; }

    Master master() const override { return mix; }

    size_t channelCount() const override { return n_channels; }

    size_t instrumentCount() const override { return n_instruments; }

    size_t sampleCount() const override { return n_samples; }

    size_t patternCount() const override { return n_patterns; }

    size_t orderCount() const override { return n_order; }

    template <class T, size_t N> Result get( const T ( &a )[N], size_t n, size_t i, T& out ) const {
        if ( i >= n || i >= N ) return Result::NotFound;
        out = a[i];
        return Result::Ok;
    }

    Result channelAt( size_t i, Channel& out ) const override { return get( channels, n_channels, i, out ); }

    Result instrumentAt( size_t i, Instrument& out ) const override {
        return get( instruments, n_instruments, i, out );
    }

    Result sampleAt( size_t i, Sample& out ) const override { return get( samples, n_samples, i, out ); }

    Result patternAt( size_t i, Pattern& out ) const override { return get( patterns, n_patterns, i, out ); }

    Result orderAt( size_t i, OrderEntry& out ) const override { return get( order, n_order, i, out ); }

    Result eventCount( PatternId id, size_t& out ) const override {
        if ( id == patterns[0].id ) {
            out = n_events;
            return Result::Ok;
        }

        if ( id == patterns[1].id ) {
            out = 0;
            return Result::Ok;
        }

        return Result::NotFound;
    }

    Result eventAt( PatternId id, size_t i, Event& out ) const override {
        return id == patterns[0].id ? get( events, n_events, i, out ) : Result::NotFound;
    }
};
}


int main() {
    EngineLimits engine{};
    assert( validEngineLimits( engine ) );
    engine.voices_per_channel = 0;
    assert( !validEngineLimits( engine ) );

    Fixture f;
    assert( validateSong( f ) == Result::Ok );

    uint64_t ticks = 0;
    assert( orderTicks( f, ticks ) == Result::Ok && ticks == 8 * 384 );

    Pattern pattern{};
    assert( findPattern( f, PatternId{ 100 }, pattern ) == Result::Ok );
    assert( findPattern( f, PatternId{ 101 }, pattern ) == Result::NotFound && pattern.id.value == 100 );
    assert( !validSamplePatch( SamplePatch{}, f.samples[0] ) );
    assert( f.title.assign( f.title.value ) ); // aliasing safe
    assert( !f.title.assign( "" ) && f.title.valid() );

    const char large[] = "012345678901234567890123456789012345678901234567890123";
    assert( !f.title.assign( large ) && f.title.value[0] == 'M' );

    // Explicit failure paths: bad IDs, references, range, ordering, limits.
    f.channels[1].id = f.channels[0].id;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.channels[0].instrument = { 999 };
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.instruments[2].sample.end_frame = 24001;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.instruments[0].synth.resonance_permille = 1001;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.instruments[0].type = static_cast<InstrumentType>( 99 );
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.instruments[1].bank.program = 128;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.events[1] = f.events[0];
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.events[1].tick = 25;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.events[0].tick = 384;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.events[0].velocity = 0;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.events[2].duration = 1;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.events[0].channel = { 999 };
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.order[0].repeats = 0;
    assert( validateSong( f ) == Result::Invalid );

    uint64_t unchanged = 99;
    assert( orderTicks( f, unchanged ) == Result::Invalid && unchanged == 99 );
    f = Fixture{};
    f.order[1].pattern = { 999 };
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.profile.events_per_pattern = 2;
    assert( validateSong( f ) == Result::Capacity );
    f = Fixture{};
    f.profile.channels = 2;
    assert( validateSong( f ) == Result::Capacity );
    f = Fixture{};
    f.channels[1].mix.pan_permille = 1001;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.tempo = 401;
    assert( validateSong( f ) == Result::Invalid );
    f = Fixture{};
    f.n_channels = f.n_instruments = f.n_samples = f.n_patterns = f.n_order = 0;
    assert( validateSong( f ) == Result::Ok ); // new blank project
    assert( orderTicks( f, ticks ) == Result::Ok && ticks == 0 );

    // Noninteger step lengths; absolute positions avoid cumulative drift.
    for ( uint32_t rate : { 8000u, 44100u, 48000u, 192000u } ) {
        for ( uint16_t bpm : { uint16_t( 20 ), uint16_t( 139 ), uint16_t( 150 ), uint16_t( 400 ) } ) {
            Frame previous = 0;
            for ( uint64_t t = 0; t <= 38400; t += 24 ) {
                Frame frame = 0;
                assert( frameAtTick( t, rate, bpm, frame ) );
                assert( frame == t * rate * 60 / ( uint64_t( bpm ) * 96 ) );
                assert( frame >= previous );
                previous = frame;
            }
        }
    }

    Frame out = 123;
    assert( !frameAtTick( 100, 0, 150, out ) && out == 123 );
    assert( !frameAtTick( 100, 44100, 0, out ) && out == 123 );
    assert( !frameAtTick( UINT64_MAX, 192000, 20, out ) && out == 123 );
    assert( frameAtTick( 384, 44100, 150, out ) && out == 70560 );
    assert( frameAtTick( 96, 44100, 400, out ) && out == 6615 );
    std::puts( "RIDDIM V2 contracts PASS" );
}
