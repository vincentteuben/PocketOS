//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim v2 player
//

// Includes
#include "../src/apps/riddim/v2/player.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <thread>
#include <atomic>
using namespace riddim::v2;

struct Fixture {
    SongStore song;
    ChannelId ch{}, other{};
    PatternId p{}, q{};

    Fixture() {
        Instrument i{};
        i.name.assign( "Sine" );
        i.synth = { Waveform::Sine, 4200, 100, { 0, 20, 800, 20 } };

        InstrumentId id{};
        assert( song.addInstrument( i, id ) == Result::Ok );

        Channel c{};
        c.name.assign( "One" );
        c.instrument = id;
        assert( song.addChannel( c, ch ) == Result::Ok );
        c.name.assign( "Two" );
        assert( song.addChannel( c, other ) == Result::Ok );

        Pattern pat{};
        pat.name.assign( "A" );
        pat.steps = 16;
        assert( song.addPattern( pat, p ) == Result::Ok );
        pat.name.assign( "B" );
        assert( song.addPattern( pat, q ) == Result::Ok );
        assert( song.putEvent( p, { ch, 0, EventType::Note, 60, 100, 384 } ) == Result::Ok );
        assert( song.putEvent( q, { other, 0, EventType::Note, 64, 100, 384 } ) == Result::Ok );
        assert( song.insertOrder( 0, { p, 3 } ) == Result::Ok );
        assert( song.insertOrder( 1, { q, 2 } ) == Result::Ok );
    }
};

static std::vector<int16_t> render( ContinuousPlayer& p, unsigned frames, unsigned chunk = 137 ) {
    std::vector<int16_t> out( size_t( frames ) * 2 );
    unsigned offset = 0;

    while ( offset < frames ) {
        unsigned n = frames - offset < chunk ? frames - offset : chunk;
        p.render( out.data() + offset * 2, n );
        offset += n;
    }

    return out;
}

static bool audible( const std::vector<int16_t>& pcm ) {
    for ( auto x : pcm )
        if ( x ) return true;
    return false;
}

static void prep( ContinuousPlayer& p, Fixture& f, uint32_t rate = 44100, EngineLimits e = {} ) {
    assert( p.prepare( { rate }, f.song.limits(), e ) == Result::Ok );
    assert( p.publish( f.song, 1 ) == Result::Ok );
}

int main() {
    Fixture f;
    ContinuousPlayer p;

    prep( p, f );
    assert( p.publish( f.song, 1 ) == Result::Invalid );
    assert( p.publish( f.song, 2 ) == Result::Busy );
    assert( p.request( { CommandType::PlaySong, {} } ) == Result::Ok );

    Frame length = 0;
    assert( frameAtTick( 384 * 5, 44100, 150, length ) );
    assert( length > 44100 * 4 );

    auto first = render( p, 44100 * 5 );
    assert( audible( first ) && p.state().mode == TransportMode::Song );
    assert( p.state().order_index == 1 ); // 3 x 1.6s
    assert( audible( render( p, unsigned( length ) - 44100 * 5 ) ) );
    render( p, 44100 / 10 );
    assert( p.state().mode == TransportMode::Stopped );
    assert( !audible( render( p, 256 ) ) );
    assert( p.request( { CommandType::PlayPattern, f.p } ) == Result::Ok );
    assert( audible( render( p, 1000 ) ) );

    auto st = p.state();
    assert( st.generation == 1 );

    // Fader command is immediate; structural snapshot waits for boundary.
    Channel ch{};
    assert( f.song.channelAt( 0, ch ) == Result::Ok );
    ch.mix.pan_permille = -1000;
    assert( f.song.updateChannel( ch ) == Result::Ok );
    assert( p.setChannelMix( ch.id, ch.mix ) == Result::Ok );

    auto pan = render( p, 256 );

    for ( size_t i = 1; i < pan.size(); i += 2 )
        assert( !pan[i] );

    Level level{};
    assert( p.level( ch.id, level ) == Result::Ok && level.available && level.peak_right_centidbfs == -9600 );
    assert( f.song.setBpm( 173 ) == Result::Ok );
    assert( p.publish( f.song, 2 ) == Result::Ok );
    assert( p.publish( f.song, 3 ) == Result::Busy );
    render( p, 1000 );
    assert( p.state().generation == 1 );
    render( p, 44100 * 2 );
    assert( p.state().generation == 2 && p.state().mode == TransportMode::Pattern );
    assert( p.request( { CommandType::Stop, {} } ) == Result::Ok );
    assert( !audible( render( p, 256 ) ) );

    // Two external tokens can overlap at the same pitch; one release does not
    // cut the other. Live audition works while transport stopped.
    assert( p.liveNoteOn( { f.ch, { 100 }, 60, 100 } ) == Result::Ok );
    assert( p.liveNoteOn( { f.ch, { 101 }, 60, 100 } ) == Result::Ok );
    assert( audible( render( p, 1000 ) ) );
    assert( p.liveNoteOff( f.ch, { 100 } ) == Result::Ok );
    assert( audible( render( p, 2000 ) ) );
    assert( p.liveNoteOff( f.ch, { 101 } ) == Result::Ok );
    render( p, 2000 );
    assert( !audible( render( p, 256 ) ) );

    // Record completed note in quantized pattern cell, never mutate Song on RT.
    assert( p.request( { CommandType::PlayPattern, f.p } ) == Result::Ok );
    assert( p.request( { CommandType::RecordOn, {} } ) == Result::Ok );
    render( p, 512 );
    assert( p.liveNoteOn( { f.other, { 55 }, 72, 96 } ) == Result::Ok );
    render( p, 10000 );
    assert( p.liveNoteOff( f.other, { 55 } ) == Result::Ok );
    render( p, 64 );

    RecordedNote rec{};
    assert( p.popRecorded( rec ) == Result::Ok && rec.pattern == f.p && rec.event.channel == f.other &&
        rec.event.pitch == 72 );
    assert( rec.event.tick % 24 == 0 && rec.event.duration >= 24 && rec.event.duration % 24 == 0 );

    Event cell{};
    assert( f.song.cell( f.p, f.other, rec.event.tick, cell ) == Result::NotFound );

    // Panic cannot be blocked by command saturation.
    for ( unsigned i = 0; i < 64; ++i )
        assert( p.request( { CommandType::RecordOn, {} } ) == Result::Ok );

    assert( p.request( { CommandType::Stop, {} } ) == Result::Busy );
    p.panic();
    assert( !audible( render( p, 256 ) ) );
    assert( p.state().mode == TransportMode::Stopped );

    // Identical render across block sizes at awkward tempo; no per-bar drift.
    ContinuousPlayer a, b;
    prep( a, f, 16000 );
    prep( b, f, 16000 );
    assert( a.request( { CommandType::PlayPattern, f.p } ) == Result::Ok );
    assert( b.request( { CommandType::PlayPattern, f.p } ) == Result::Ok );
    assert( render( a, 16000 * 9, 13 ) == render( b, 16000 * 9, 256 ) );

    // A long note crosses a one-step pattern boundary without being cut.
    Fixture cross;
    Pattern shortp{};

    assert( cross.song.patternAt( 0, shortp ) == Result::Ok );
    assert( cross.song.eraseEvent( cross.p, cross.ch, 0 ) == Result::Ok );
    shortp.steps = 1;
    assert( cross.song.updatePattern( shortp ) == Result::Ok );
    assert( cross.song.putEvent( cross.p, { cross.ch, 0, EventType::Note, 60, 100, 48 } ) == Result::Ok );
    assert( cross.song.updateOrder( 0, { cross.p, 1 } ) == Result::Ok );
    assert( cross.song.eraseEvent( cross.q, cross.other, 0 ) == Result::Ok );

    ContinuousPlayer cross_player;
    prep( cross_player, cross, 16000 );
    assert( cross_player.request( { CommandType::PlaySong, {} } ) == Result::Ok );
    assert( audible( render( cross_player, 1600 ) ) );

    // Identical snapshot at boundary must preserve the long note.
    assert( cross_player.publish( cross.song, 2 ) == Result::Ok );
    assert( audible( render( cross_player, 800 ) ) );
    assert( cross_player.state().generation == 2 );

    // Concurrent status reads and command submission against a consumer.
    ContinuousPlayer t;
    prep( t, f );

    std::atomic<bool> done{ false };
    assert( t.request( { CommandType::PlayPattern, f.p } ) == Result::Ok );

    std::thread consumer( [&] {
        int16_t block[256 * 2];

        for ( unsigned i = 0; i < 400; ++i )
            t.render( block, 256 );

        done = true;
    } );
    unsigned n = 0;

    while ( !done ) {
        auto state = t.state();
        assert( state.mode <= TransportMode::Finishing );

        Level l{};
        t.level( f.ch, l );
        t.setMasterMix( { int16_t( -int( n++ % 100 ) ), false } );
    }

    consumer.join();
    assert( t.state().frame == 400 * 256 );
    puts( "RIDDIM V2 CONTINUOUS PLAYER PASS" );
}
